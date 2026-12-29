// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "PublicWorks/DAPublicWorksSabotageSubsystem.h"
#include "Economy/DAEconomyJournal.h"
#include "Economy/DAEconomySubsystem.h"
#include "Battles/DABattleSubsystem.h"
#include "DALivelihoodPersistence.h"
#include "DALivelihoodTime.h"
#include "DALivelihoods.h"
#include "DANpcSimulationSubsystem.h"
#include "DAPlayerState.h"
#include "Economy/DAWalletComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Guilds/DAGuildRoster.h"
#include "Guilds/DAGuildSubsystem.h"
#include "Infamy/DAInfamySubsystem.h"
#include "Items/DAEquipmentComponent.h"
#include "Items/DAInventoryComponent.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Items/DAItemDefinition.h"
#include "Items/DAWeaponTypes.h"
#include "Persistence/DAPersistenceSubsystem.h"
#include "PublicWorks/DAPublicWorkSite.h"
#include "PublicWorks/DAPublicWorksPersistence.h"
#include "PublicWorks/DAPublicWorksSabotageComponent.h"
#include "PublicWorks/DAPublicWorksSabotageSettings.h"
#include "PublicWorks/DAPublicWorksSubsystem.h"
#include "SimulationNpc/DASimulationNpc.h"
#include "Skills/DASkillComponent.h"
#include "Territory/DATerritoryMap.h"
#include "TimerManager.h"
#include "World/DAWorldEnvironment.h"
#include "Zones/DAZoneRiskSubsystem.h"

namespace DAPublicWorksSabotageSubsystemPrivate
{
	const FName CoinPile(TEXT("Coin"));

	bool IsValidKind(EDAPublicWorkSabotageKind Kind)
	{
		return static_cast<int32>(Kind) >= 0 && static_cast<int32>(Kind) < DANumPublicWorkSabotageKinds;
	}

	bool HasAnyTool(const ADAPlayerState& Player, const FDAPublicWorkSabotageKindRules& Kind)
	{
		const UDAInventoryComponent* Bag = Player.GetInventoryComponent();
		if (!Bag)
		{
			return false;
		}
		for (const FDAPublicWorkSabotageTool& Tool : Kind.Tools)
		{
			if (!Tool.ItemId.IsNone() && Bag->GetInventory().CountItem(Tool.ItemId) > 0)
			{
				return true;
			}
		}
		return false;
	}
}

UDAPublicWorksSabotageSubsystem* UDAPublicWorksSabotageSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDAPublicWorksSabotageSubsystem>() : nullptr;
}

bool UDAPublicWorksSabotageSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && World->GetNetMode() != NM_Client;
}

void UDAPublicWorksSabotageSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Collection.InitializeDependency<UDAPublicWorksSubsystem>();
	Super::Initialize(Collection);
	Rules = GetDefault<UDAPublicWorksSabotageSettings>()->Rules;
	FString Error;
	if (!Rules.Validate(Error))
	{
		UE_LOG(LogDALivelihoods, Warning, TEXT("Public works sabotage: settings rules are invalid (%s); using the defaults."), *Error);
		Rules = FDAPublicWorkSabotageRules();
	}
}

void UDAPublicWorksSabotageSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	const UDAPublicWorksSabotageSettings* Settings = GetDefault<UDAPublicWorksSabotageSettings>();

	if (UDAPersistenceSubsystem* Persistence = UDAPersistenceSubsystem::GetServer(this))
	{
		TWeakObjectPtr<UDAPublicWorksSabotageSubsystem> WeakThis(this);
		Persistence->RegisterWorldSection(DAPublicWorksSabotagePersistence::SectionId, DAPublicWorksSabotagePersistence::SectionVersion,
			[WeakThis](TArray<uint8>& OutData)
			{
				const UDAPublicWorksSabotageSubsystem* Self = WeakThis.Get();
				if (!Self)
				{
					return false;
				}
				DAPublicWorksSabotagePersistence::Write(Self->Ledger, OutData);
				return true;
			},
			[WeakThis](uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError)
			{
				UDAPublicWorksSabotageSubsystem* Self = WeakThis.Get();
				if (!Self || !DAPublicWorksSabotagePersistence::Read(SavedVersion, Data, Self->Ledger, OutError))
				{
					return false;
				}
				Self->PushAllOverlays();
				return true;
			});
	}

	// The pass runs even with sabotage switched off, so jams and poison already done still wear off.
	InWorld.GetTimerManager().SetTimer(PassTimer, this, &UDAPublicWorksSabotageSubsystem::RunPass, FMath::Max(1.f, Settings->PassRealSeconds), true);
	InWorld.GetTimerManager().SetTimer(AttemptTimer, this, &UDAPublicWorksSabotageSubsystem::CheckAttempts, FMath::Max(0.1f, Settings->AttemptCheckSeconds), true);
	PostLoginHandle = FGameModeEvents::OnGameModePostLoginEvent().AddUObject(this, &UDAPublicWorksSabotageSubsystem::HandlePostLogin);
	if (const AGameStateBase* GameState = InWorld.GetGameState())
	{
		for (APlayerState* PlayerState : GameState->PlayerArray)
		{
			EnsureComponent(PlayerState);
		}
	}
}

void UDAPublicWorksSabotageSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PassTimer);
		World->GetTimerManager().ClearTimer(AttemptTimer);
	}
	FGameModeEvents::OnGameModePostLoginEvent().Remove(PostLoginHandle);
	Attempts.Reset();
	Super::Deinitialize();
}

// ---- Players ----

UDAPublicWorksSabotageComponent* UDAPublicWorksSabotageSubsystem::EnsureComponent(APlayerState* PlayerState)
{
	if (!PlayerState)
	{
		return nullptr;
	}
	if (UDAPublicWorksSabotageComponent* Existing = PlayerState->FindComponentByClass<UDAPublicWorksSabotageComponent>())
	{
		return Existing;
	}
	UDAPublicWorksSabotageComponent* Component = NewObject<UDAPublicWorksSabotageComponent>(PlayerState, TEXT("PublicWorksSabotageComponent"));
	Component->SetIsReplicated(true);
	Component->RegisterComponent();
	return Component;
}

void UDAPublicWorksSabotageSubsystem::HandlePostLogin(AGameModeBase* GameMode, APlayerController* Controller)
{
	if (GameMode && GameMode->GetWorld() == GetWorld())
	{
		EnsureComponent(Controller ? Controller->PlayerState.Get() : nullptr);
	}
}

void UDAPublicWorksSabotageSubsystem::Notify(ADAPlayerState* Player, FName WorkId, EDAPublicWorkSabotageKind Kind, EDAPublicWorkSabotageResult Result,
	EDAPublicWorkSabotageDetection Detection, float Seconds) const
{
	if (UDAPublicWorksSabotageComponent* Component = Player ? Player->FindComponentByClass<UDAPublicWorksSabotageComponent>() : nullptr)
	{
		Component->SendResult(WorkId, Kind, Result, Detection, Seconds);
	}
}

double UDAPublicWorksSabotageSubsystem::NowWorldHours() const
{
	return DALivelihoodTime::GetWorldHours(this);
}

bool UDAPublicWorksSabotageSubsystem::IsEnabled() const
{
	return GetDefault<UDAPublicWorksSabotageSettings>()->bSabotageEnabled;
}

// ---- The law ----

FDAPublicWorkSabotageLaw UDAPublicWorksSabotageSubsystem::GetLawFor(const ADAPlayerState& Player, const ADAPublicWorkSite& Site) const
{
	const FDAPublicWorkDefinitionData Definition = Site.GetEffectiveDefinition();
	const UDAZoneRiskSubsystem* Zones = UDAZoneRiskSubsystem::Get(this);
	const EDAZoneRiskTier Tier = Zones ? Zones->GetTierAt(Site.GetActorLocation()) : EDAZoneRiskTier::Safe;
	const UDABattleSubsystem* Battles = UDABattleSubsystem::Get(this);
	const FName LandFaction = Battles && !Definition.RegionId.IsNone() ? Battles->GetDominantFaction(Definition.RegionId) : NAME_None;

	bool bOwnerGuild = false;
	bool bSiegeFighter = false;
	if (const UDAGuildSubsystem* Guilds = UDAGuildSubsystem::Get(this); Guilds && !Definition.TerritoryId.IsNone())
	{
		const FDAGuild* Guild = Guilds->GetRoster().FindGuildOf(FDAPlayerKey::FromPlayerState(&Player));
		if (Guild && Guild->Id.IsValid())
		{
			const FDATerritoryMap& Map = Guilds->GetTerritoryMap();
			bOwnerGuild = Map.GetOwner(Definition.TerritoryId) == Guild->Id;
			if (const FDASiege* Siege = Map.FindActiveSiegeAt(Definition.TerritoryId))
			{
				bSiegeFighter = Siege->Attacker == Guild->Id || Siege->Defender == Guild->Id;
			}
		}
	}
	return FDAPublicWorksSabotage::ResolveLaw(Rules, Tier, LandFaction, bOwnerGuild, bSiegeFighter);
}

// ---- Checks ----

FName UDAPublicWorksSabotageSubsystem::ResolveTakeItem(FName WorkId, FName TakeItem, bool& bOutCoin) const
{
	using namespace DAPublicWorksSabotageSubsystemPrivate;
	bOutCoin = false;
	const UDAPublicWorksSubsystem* WorksSystem = UDAPublicWorksSubsystem::Get(this);
	const FDAPublicWorkState* State = WorksSystem ? WorksSystem->GetWorks().FindState(WorkId) : nullptr;
	if (!State || !State->bRoundOpen)
	{
		return NAME_None;
	}
	if (TakeItem == CoinPile)
	{
		bOutCoin = State->CoinsPledged > 0;
		return NAME_None;
	}
	if (!TakeItem.IsNone())
	{
		// Only a pile that is really on the board; never anything else a client names.
		const FDAPublicWorkLine* Line = State->Lines.FindByPredicate([TakeItem](const FDAPublicWorkLine& L) { return L.ItemId == TakeItem; });
		return Line && Line->Pledged > 0 ? TakeItem : NAME_None;
	}
	FName Biggest;
	int32 Most = 0;
	for (const FDAPublicWorkLine& Line : State->Lines)
	{
		if (Line.Pledged > Most)
		{
			Most = Line.Pledged;
			Biggest = Line.ItemId;
		}
	}
	if (Biggest.IsNone() && State->CoinsPledged > 0)
	{
		bOutCoin = true;
	}
	return Biggest;
}

EDAPublicWorkSabotageResult UDAPublicWorksSabotageSubsystem::Check(ADAPlayerState& Player, ADAPublicWorkSite* Site, EDAPublicWorkSabotageKind Kind,
	FName TakeItem, FDAPublicWorkSabotageLaw& OutLaw) const
{
	using namespace DAPublicWorksSabotageSubsystemPrivate;
	const UDAPublicWorksSubsystem* WorksSystem = UDAPublicWorksSubsystem::Get(this);
	if (!IsEnabled() || !WorksSystem || !WorksSystem->IsSavingReady() || !IsValidKind(Kind))
	{
		return EDAPublicWorkSabotageResult::Disabled;
	}
	const FDAPublicWorkSabotageKindRules& K = Rules.ForKind(Kind);
	if (!K.bEnabled)
	{
		return EDAPublicWorkSabotageResult::KindDisabled;
	}
	if (!Site || Site->GetWorld() != GetWorld())
	{
		return EDAPublicWorkSabotageResult::UnknownWork;
	}
	const FName WorkId = Site->GetWorkId();
	const FDAPublicWorks& Works = WorksSystem->GetWorks();
	const FDAPublicWorkDefinitionData* Definition = Works.FindDefinition(WorkId);
	const FDAPublicWorkState* State = Works.FindState(WorkId);
	if (!Definition || !State)
	{
		return EDAPublicWorkSabotageResult::UnknownWork;
	}
	if (!Site->bCanBeSabotaged)
	{
		return EDAPublicWorkSabotageResult::Forbidden;
	}
	if (!K.AllowsWork(Definition->Kind))
	{
		return EDAPublicWorkSabotageResult::WrongWorkKind;
	}
	// Goods can move between the player's bags and saved world data: both must be saved.
	const UDAPersistenceSubsystem* Persistence = UDAPersistenceSubsystem::GetServer(this);
	if (Persistence && Persistence->GetState() == EDAPersistenceState::Running && !UDAPersistenceSubsystem::IsPlayerSaved(&Player))
	{
		return EDAPublicWorkSabotageResult::NotSaved;
	}
	const APawn* Pawn = Player.GetPawn();
	if (!Pawn || !Site->IsWithinReach(Pawn->GetActorLocation(), Rules.ReachCm))
	{
		return EDAPublicWorkSabotageResult::OutOfRange;
	}
	OutLaw = GetLawFor(Player, *Site);
	if (OutLaw.Access == EDAPublicWorkSabotageAccess::Forbidden)
	{
		return EDAPublicWorkSabotageResult::Forbidden;
	}
	if (Ledger.HarmRoomToday(WorkId, NowWorldHours(), Rules) <= 0.f)
	{
		return EDAPublicWorkSabotageResult::DailyLimit;
	}
	const bool bHasTool = HasAnyTool(Player, K);
	if (Kind == EDAPublicWorkSabotageKind::Poison && !bHasTool)
	{
		return EDAPublicWorkSabotageResult::MissingPoison;
	}
	if (K.bRequiresTool && !bHasTool)
	{
		return EDAPublicWorkSabotageResult::MissingTool;
	}
	switch (Kind)
	{
	case EDAPublicWorkSabotageKind::Smash:
		if (State->Integrity <= OutLaw.IntegrityFloor)
		{
			return EDAPublicWorkSabotageResult::NothingToDo;
		}
		break;
	case EDAPublicWorkSabotageKind::StealMaterials:
	{
		bool bCoin = false;
		if (ResolveTakeItem(WorkId, TakeItem, bCoin).IsNone() && !bCoin)
		{
			return EDAPublicWorkSabotageResult::NothingToDo;
		}
		break;
	}
	case EDAPublicWorkSabotageKind::WeakenSupports:
		if (State->Integrity <= 0.f)
		{
			return EDAPublicWorkSabotageResult::NothingToDo; // Nothing left standing to weaken.
		}
		break;
	default:
		break;
	}
	return EDAPublicWorkSabotageResult::Started;
}

// ---- Attempts ----

EDAPublicWorkSabotageResult UDAPublicWorksSabotageSubsystem::StartAttempt(ADAPlayerState& Player, ADAPublicWorkSite* Site, EDAPublicWorkSabotageKind Kind,
	float Care, FName TakeItem, float& OutSeconds)
{
	OutSeconds = 0.f;
	const UWorld* World = GetWorld();
	if (!World)
	{
		return EDAPublicWorkSabotageResult::ServerError;
	}
	for (const FAttempt& Running : Attempts)
	{
		if (Running.Player.Get() == &Player)
		{
			return EDAPublicWorkSabotageResult::Busy;
		}
	}
	const FString Key = FDAPlayerKey::FromPlayerState(&Player).ToString();
	const double Now = World->GetTimeSeconds();
	if (const double* Last = LastAttemptSeconds.Find(Key); Last && Now - *Last < Rules.MinSecondsBetweenAttempts)
	{
		return EDAPublicWorkSabotageResult::TooFrequent;
	}
	FDAPublicWorkSabotageLaw Law;
	const EDAPublicWorkSabotageResult Result = Check(Player, Site, Kind, TakeItem, Law);
	if (Result != EDAPublicWorkSabotageResult::Started)
	{
		return Result;
	}
	FAttempt& Attempt = Attempts.AddDefaulted_GetRef();
	Attempt.Player = &Player;
	Attempt.Site = Site;
	Attempt.Kind = Kind;
	Attempt.Care = FMath::Clamp(FMath::IsFinite(Care) ? Care : 0.5f, 0.f, 1.f);
	Attempt.TakeItem = TakeItem;
	OutSeconds = FDAPublicWorksSabotage::AttemptSeconds(Kind, Attempt.Care, Rules);
	Attempt.FinishAtSeconds = Now + OutSeconds;
	LastAttemptSeconds.Add(Key, Now);
	return EDAPublicWorkSabotageResult::Started;
}

void UDAPublicWorksSabotageSubsystem::CancelAttempt(ADAPlayerState& Player)
{
	for (int32 Index = Attempts.Num() - 1; Index >= 0; --Index)
	{
		if (Attempts[Index].Player.Get() == &Player)
		{
			const FAttempt Gone = Attempts[Index];
			Attempts.RemoveAt(Index);
			Notify(&Player, Gone.Site.IsValid() ? Gone.Site->GetWorkId() : NAME_None, Gone.Kind, EDAPublicWorkSabotageResult::Cancelled);
		}
	}
}

void UDAPublicWorksSabotageSubsystem::CheckAttempts()
{
	const UWorld* World = GetWorld();
	if (!World || Attempts.Num() == 0)
	{
		return;
	}
	const double Now = World->GetTimeSeconds();
	TArray<FAttempt> Due;
	for (int32 Index = Attempts.Num() - 1; Index >= 0; --Index)
	{
		const FAttempt& Attempt = Attempts[Index];
		ADAPlayerState* Player = Attempt.Player.Get();
		ADAPublicWorkSite* Site = Attempt.Site.Get();
		const APawn* Pawn = Player ? Player->GetPawn() : nullptr;
		if (!Player || !Site || !Pawn || !Site->IsWithinReach(Pawn->GetActorLocation(), Rules.ReachCm))
		{
			const FAttempt Gone = Attempt;
			Attempts.RemoveAt(Index);
			Notify(Player, Site ? Site->GetWorkId() : NAME_None, Gone.Kind, EDAPublicWorkSabotageResult::Cancelled);
			continue;
		}
		if (Now >= Attempt.FinishAtSeconds)
		{
			Due.Add(Attempt);
			Attempts.RemoveAt(Index);
		}
	}
	for (const FAttempt& Attempt : Due)
	{
		FinishAttempt(Attempt);
	}
}

void UDAPublicWorksSabotageSubsystem::FinishAttempt(const FAttempt& Attempt)
{
	ADAPlayerState* Player = Attempt.Player.Get();
	ADAPublicWorkSite* Site = Attempt.Site.Get();
	if (!Player || !Site)
	{
		return;
	}
	// Everything is checked again: the work, the law or the bags may have changed while the attempt ran.
	FDAPublicWorkSabotageLaw Law;
	const EDAPublicWorkSabotageResult Result = Check(*Player, Site, Attempt.Kind, Attempt.TakeItem, Law);
	if (Result != EDAPublicWorkSabotageResult::Started)
	{
		Notify(Player, Site->GetWorkId(), Attempt.Kind, Result);
		return;
	}
	const UDAPublicWorksSubsystem* WorksSystem = UDAPublicWorksSubsystem::Get(this);
	const FDAPublicWorkDefinitionData* Definition = WorksSystem ? WorksSystem->GetWorks().FindDefinition(Site->GetWorkId()) : nullptr;
	if (!Definition)
	{
		Notify(Player, Site->GetWorkId(), Attempt.Kind, EDAPublicWorkSabotageResult::UnknownWork);
		return;
	}
	const FDAPublicWorkDefinitionData DefinitionCopy = *Definition; // The works ledger may change under us below.
	const FDAPublicWorkSabotageContext Context = BuildContext(*Player, *Site, DefinitionCopy, Attempt.Kind, Attempt.Care, Law);
	ApplyOutcome(*Player, *Site, DefinitionCopy, Law, Context, Attempt.TakeItem);
}

// ---- The scene ----

FDAPublicWorkSabotageContext UDAPublicWorksSabotageSubsystem::BuildContext(const ADAPlayerState& Player, const ADAPublicWorkSite& Site,
	const FDAPublicWorkDefinitionData& Definition, EDAPublicWorkSabotageKind Kind, float Care, const FDAPublicWorkSabotageLaw& Law) const
{
	const FDAPublicWorkSabotageKindRules& K = Rules.ForKind(Kind);
	const double Now = NowWorldHours();
	const FVector Where = Site.GetActorLocation();
	FDAPublicWorkSabotageContext C;
	C.Kind = Kind;
	C.Care = Care;

	// Saboteur: skills, tools, armour, name.
	if (const UDASkillComponent* Skills = Player.GetSkillComponent())
	{
		for (const TArray<FDAPublicWorkSabotageSkill>* List : {&K.CraftSkills, &K.StealthSkills})
		{
			for (const FDAPublicWorkSabotageSkill& Skill : *List)
			{
				C.SkillLevels.Add(Skill.SkillId, Skills->GetSkillLevel(Skill.SkillId));
			}
		}
	}
	if (const UDAInventoryComponent* Bag = Player.GetInventoryComponent())
	{
		for (const FDAPublicWorkSabotageTool& Tool : K.Tools)
		{
			if (!Tool.ItemId.IsNone())
			{
				C.ToolsHeld.Add(Tool.ItemId, Bag->GetInventory().CountItem(Tool.ItemId));
			}
		}
	}
	const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this);
	if (const UDAEquipmentComponent* Gear = Player.GetEquipmentComponent(); Gear && Catalog)
	{
		TArray<EDAArmourClass> Worn;
		for (int32 Slot = 0; Slot < Gear->NumSlots(); ++Slot)
		{
			const FName ItemId = Gear->GetEquippedItem(Slot);
			if (const UDAItemDefinition* Item = ItemId.IsNone() ? nullptr : Catalog->FindItemDefinition(ItemId))
			{
				Worn.Add(Item->ArmourClass);
			}
		}
		C.GearNoise = FDAPublicWorksSabotage::GearNoise(Worn, Rules);
	}
	if (const UDAInfamySubsystem* Infamy = UDAInfamySubsystem::Get(this))
	{
		C.Infamy = Infamy->GetInfamyTier(&Player);
	}
	C.Record = Ledger.GetRecord(FDAPlayerKey::FromPlayerState(&Player).ToString(), Now, Rules);

	// Villagers: how far the nearest home is, and who is about.
	const UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	const FDANpcSimulation* Npcs = Sim && Sim->IsSimulationRunning() ? &Sim->GetSimulation() : nullptr;
	if (Npcs)
	{
		double Nearest = TNumericLimits<double>::Max();
		for (const FDANpcRecord& Npc : Npcs->GetNpcs())
		{
			if (Npc.IsAlive())
			{
				Nearest = FMath::Min(Nearest, FVector::Dist(Npc.HomeLocation, Where));
			}
		}
		if (Nearest < TNumericLimits<double>::Max())
		{
			C.DistanceToHomesCm = static_cast<float>(Nearest);
		}
	}
	const APawn* Self = Player.GetPawn();
	const double RadiusSquared = FMath::Square(static_cast<double>(FMath::Max(0.f, Rules.WatchRadiusCm)));
	if (UWorld* World = GetWorld())
	{
		for (TActorIterator<APawn> It(World); It; ++It)
		{
			const APawn* Other = *It;
			if (!Other || Other == Self || FVector::DistSquared(Other->GetActorLocation(), Where) > RadiusSquared)
			{
				continue;
			}
			const ADASimulationNpc* Body = Cast<ADASimulationNpc>(Other);
			const FDANpcRecord* Record = Body && Npcs ? Npcs->FindNpc(Body->GetNpcId()) : nullptr;
			if (Body && (!Record || !Record->IsAlive()))
			{
				continue;
			}
			if (Record && Record->Action == EDANpcAction::Resting)
			{
				C.Sleepers += 1.f;
				continue;
			}
			const FString Archetype = Record ? Record->ArchetypeId.ToString() : FString();
			const bool bWatcher = Record && Rules.WatcherArchetypeWords.ContainsByPredicate(
				[&Archetype](const FString& Word) { return !Word.IsEmpty() && Archetype.Contains(Word, ESearchCase::IgnoreCase); });
			if (bWatcher)
			{
				++C.Watchers;
			}
			else
			{
				C.Bystanders += 1.f; // Villagers going about their day, and other players.
			}
		}
	}
	C.Alertness = Ledger.GetAlertness(Definition.RegionId, Now, Rules);
	C.PlaceWatchPoints = Law.WatchPoints;

	// Sky and weather.
	float Daylight = 1.f;
	const UDAWorldEnvironmentSubsystem* EnvSubsystem = UDAWorldEnvironmentSubsystem::Get(this);
	if (ADAWorldEnvironment* Environment = EnvSubsystem ? EnvSubsystem->GetEnvironment() : nullptr)
	{
		const FDASkyState Sky = Environment->GetSkyState();
		Daylight = Sky.Daylight;
		C.Light = FDAPublicWorksSabotage::SceneLight(Sky.Daylight, Sky.MoonIllumination, Sky.MoonElevationDegrees, C.DistanceToHomesCm, Rules);
		FDAWeatherReport Report;
		if (!Definition.RegionId.IsNone() && Environment->GetWeather(Definition.RegionId, Report))
		{
			C.Weather = Report.State;
			C.NextWeather = Report.NextState;
			C.WeatherBlend = Report.TransitionAlpha;
		}
	}
	else
	{
		C.Light = FDAPublicWorksSabotage::SceneLight(Daylight, 0.f, 0.f, C.DistanceToHomesCm, Rules);
	}

	// The work.
	C.WorkKind = Definition.Kind;
	C.Material = Site.Material;
	C.HardnessOffset = Site.SabotageHardnessOffset;
	if (const UDAPublicWorksSubsystem* WorksSystem = UDAPublicWorksSubsystem::Get(this))
	{
		if (const FDAPublicWorkState* State = WorksSystem->GetWorks().FindState(Definition.WorkId))
		{
			C.Integrity = State->Integrity;
			C.Condition = FDAPublicWorks::ConditionOf(*State, WorksSystem->GetRules());
		}
	}
	if (const FDAPublicWorkSabotageState* Sabotaged = Ledger.FindState(Definition.WorkId))
	{
		C.Weakness = Sabotaged->Weakness;
	}
	return C;
}

// ---- Applying ----

void UDAPublicWorksSabotageSubsystem::ApplyOutcome(ADAPlayerState& Player, ADAPublicWorkSite& Site, const FDAPublicWorkDefinitionData& Definition,
	const FDAPublicWorkSabotageLaw& Law, const FDAPublicWorkSabotageContext& Context, FName TakeItem)
{
	UDAPublicWorksSubsystem* WorksSystem = UDAPublicWorksSubsystem::Get(this);
	if (!WorksSystem)
	{
		return;
	}
	const EDAPublicWorkSabotageKind Kind = Context.Kind;
	const FDAPublicWorkSabotageKindRules& K = Rules.ForKind(Kind);
	const FName WorkId = Definition.WorkId;
	const double Now = NowWorldHours();
	const FDAPlayerKey Key = FDAPlayerKey::FromPlayerState(&Player);
	const FDAPublicWorkSabotageOutcome Outcome = FDAPublicWorksSabotage::Resolve(Context, Rules, FMath::FRand(), FMath::FRand());
	const float Room = Ledger.HarmRoomToday(WorkId, Now, Rules);
	const float HarmPerEffect = K.MaxEffect > 0.f ? FMath::Max(0.f, K.Severity) / K.MaxEffect : 0.f;
	const float Potency = Kind == EDAPublicWorkSabotageKind::Poison ? FMath::Max(0.f, Outcome.Odds.Potency) : 1.f;
	auto LimitByRoom = [Room](float Effect, float HarmPerUnit)
	{
		return HarmPerUnit > 0.f ? FMath::Min(Effect, Room / HarmPerUnit) : Effect;
	};

	float Applied = 0.f;
	FName StolenItem;
	int64 Units = 0;
	int64 Coins = 0;
	switch (Kind)
	{
	case EDAPublicWorkSabotageKind::Smash:
	{
		const FDAPublicWorkState* State = WorksSystem->GetWorks().FindState(WorkId);
		const float AboveFloor = State ? FMath::Max(0.f, State->Integrity - Law.IntegrityFloor) : 0.f;
		Applied = FMath::Min(LimitByRoom(Outcome.Effect, HarmPerEffect), AboveFloor);
		if (Applied > 0.f && !WorksSystem->ApplyDamage(WorkId, Applied, EDAPublicWorkDamageCause::Sabotage))
		{
			Applied = 0.f;
		}
		break;
	}
	case EDAPublicWorkSabotageKind::StealMaterials:
	{
		bool bCoin = false;
		StolenItem = ResolveTakeItem(WorkId, TakeItem, bCoin);
		const int64 Pile = WorksSystem->GetWorks().GetPledged(WorkId, bCoin ? NAME_None : StolenItem);
		const int64 Wanted = static_cast<int64>(FMath::CeilToDouble(static_cast<double>(Pile) * FMath::Clamp(static_cast<double>(Outcome.Effect), 0.0, 1.0)));
		const float HarmPerPiece = FMath::Max(0.f, Rules.HarmPerUnitStolen) * (bCoin ? 0.1f : 1.f);
		const int64 ByRoom = HarmPerPiece > 0.f ? static_cast<int64>(FMath::FloorToDouble(static_cast<double>(Room / HarmPerPiece))) : Wanted;
		const int64 Cap = bCoin ? FDAPublicWorksSabotage::StealCoinCap(Outcome.Odds.CraftMastery, Outcome.Strength, Rules)
			: static_cast<int64>(FDAPublicWorksSabotage::StealUnitCap(Outcome.Odds.CraftMastery, Outcome.Strength, Rules));
		int64 Count = FMath::Max<int64>(0, FMath::Min3(Wanted, Cap, ByRoom));
		if (bCoin && Count > 0)
		{
			UDAWalletComponent* Wallet = Player.GetWalletComponent();
			int64 Taken = 0;
			FDAEconomyReasonScope Why(DAEconomyReasons::Sabotage);
			if (Wallet && WorksSystem->TakeFromRound(WorkId, NAME_None, Count, Taken) == EDAPublicWorksResult::Ok)
			{
				if (Wallet->AddCoins(Taken))
				{
					Coins = Taken;
					if (UDAEconomySubsystem* Economy = UDAEconomySubsystem::Get(this))
					{
						Economy->PostCoin(DAEconomyHolders::PublicWorks, -Taken);
					}
				}
				else
				{
					WorksSystem->UndoTake(WorkId, NAME_None, Taken);
				}
			}
			StolenItem = NAME_None;
		}
		else if (!StolenItem.IsNone() && Count > 0)
		{
			UDAInventoryComponent* Bag = Player.GetInventoryComponent();
			const UDAItemCatalogSubsystem* ItemCatalog = UDAItemCatalogSubsystem::Get(this);
			if (Bag && ItemCatalog)
			{
				// Only what fits in the bags is taken: the rest stays on the work.
				while (Count > 0 && Bag->GetInventory().CanAddItem(*ItemCatalog, StolenItem, static_cast<int32>(Count)) != EDAInventoryResult::Success)
				{
					--Count;
				}
				int64 Taken = 0;
				if (Count > 0 && WorksSystem->TakeFromRound(WorkId, StolenItem, Count, Taken) == EDAPublicWorksResult::Ok)
				{
					FDAInventory After = Bag->GetInventory();
					if (After.AddItem(*ItemCatalog, StolenItem, static_cast<int32>(Taken)) == EDAInventoryResult::Success
						&& Bag->CommitServerInventory(After) == EDAInventoryResult::Success)
					{
						Units = Taken;
					}
					else
					{
						WorksSystem->UndoTake(WorkId, StolenItem, Taken);
					}
				}
			}
		}
		Applied = static_cast<float>(Units + Coins);
		break;
	}
	case EDAPublicWorkSabotageKind::Poison:
		Applied = LimitByRoom(Outcome.Effect, HarmPerEffect * Potency);
		break;
	default:
		Applied = LimitByRoom(Outcome.Effect, HarmPerEffect);
		break;
	}

	// A consumed tool (the poison) is used up by trying, whatever came of it.
	if (!Outcome.Odds.ConsumedTool.IsNone())
	{
		if (UDAInventoryComponent* Bag = Player.GetInventoryComponent())
		{
			FDAInventory After = Bag->GetInventory();
			if (After.RemoveItem(Outcome.Odds.ConsumedTool, 1) == EDAInventoryResult::Success)
			{
				Bag->CommitServerInventory(After);
			}
		}
	}

	const float Harm = Kind == EDAPublicWorkSabotageKind::StealMaterials ? FDAPublicWorksSabotage::HarmOf(Kind, 0.f, Units, Coins, Rules)
		: FDAPublicWorksSabotage::HarmOf(Kind, Applied * Potency, 0, 0, Rules);
	Ledger.Record(WorkId, Definition.RegionId, Key.ToString(), Outcome, Applied, Potency, Harm, Now, Rules);
	PushOverlay(WorkId);

	FDAPublicWorkSabotageReport Report;
	Report.Offender = Key;
	Report.OffenderName = Player.GetPlayerName();
	Report.WorkId = WorkId;
	Report.RegionId = Definition.RegionId;
	Report.TerritoryId = Definition.TerritoryId;
	Report.Location = Site.GetActorLocation();
	Report.Kind = Kind;
	Report.Crime = K.Crime;
	Report.Detection = Outcome.Detection;
	Report.Access = Law.Access;
	Report.Harm = Harm;
	Report.SuggestedInfamy = FDAPublicWorksSabotage::SuggestedInfamy(Kind, Harm, Outcome.Detection, Law, Rules);
	Report.StolenItem = StolenItem;
	Report.StolenCount = Units > 0 ? Units : Coins;
	Report.WorldHours = Now;
	FDAPublicWorksSabotage::StandingDeltas(Kind, Definition.Kind, Harm, Outcome.Detection, Law, Rules, Report.StandingDeltas);
	if (UDABattleSubsystem* Battles = UDABattleSubsystem::Get(this); Battles && Report.StandingDeltas.Num() > 0)
	{
		const FName StandingKey = DALivelihoodKeys::PlayerKey(&Player);
		for (const TPair<FName, float>& Delta : Report.StandingDeltas)
		{
			Battles->GetLedger().AddStanding(StandingKey, Delta.Key, Delta.Value);
		}
	}

	// The village is shaken when anyone knows: seen, or plain to see.
	const float Known = Outcome.WasSeen() ? 1.f : FMath::Clamp(K.Visibility, 0.f, 1.f);
	if (Harm > 0.f && Known > 0.f)
	{
		ShakeVillagers(Definition.RegionId, FMath::Max(0.f, K.SafetyPerHarm) * Harm * Known);
	}

	if (UDASkillComponent* Skills = Player.GetSkillComponent(); Skills && K.LearnActivities.Num() > 0)
	{
		Skills->ServerRecordUse(K.LearnActivities, Outcome.Odds.Challenge, Outcome.LearnWeight, WorkId);
	}

	if (GetDefault<UDAPublicWorksSabotageSettings>()->bLogOdds)
	{
		const FDAPublicWorkSabotageOdds& O = Outcome.Odds;
		UE_LOG(LogDALivelihoods, Log,
			TEXT("Sabotage odds %s on %s: craft %.2f (skill %.2f tools %.2f care %.2f conditions %.2f hardness %.2f) -> strength %.2f; ")
			TEXT("stealth %.2f vs watch %.2f (eyes %.2f alert %.2f upkeep %.2f noise %.2f exposure %.2f clumsy %.2f suspicion %.2f) -> unseen %.2f noticed %.2f identified %.2f"),
			LexToString(Kind), *WorkId.ToString(), O.CraftMargin, O.CraftSkill, O.Tools, O.CareCraft, O.WorkConditions, O.Hardness, O.EffectStrength,
			O.StealthTotal, O.WatchTotal, O.Eyes, O.Alert, O.Upkeep, O.NoiseHeard, O.Exposure, O.Clumsy, O.Suspicion, O.UnseenChance, O.NoticedChance,
			O.IdentifiedChance);
	}
	UE_LOG(LogDALivelihoods, Log, TEXT("Public works: %s did %s to %s (effect %.2f, harm %.2f, %s, %s)"), *GetNameSafe(&Player), LexToString(Kind),
		*WorkId.ToString(), Applied, Harm, LexToString(Outcome.Detection), Report.IsCrime() ? TEXT("crime") : TEXT("lawful"));

	OnSabotageNative.Broadcast(Report);
	if (CrimeSink && Report.IsCrime() && Harm > 0.f && (Outcome.WasSeen() || Rules.bReportUnseenCrimes))
	{
		CrimeSink(Report, &Player);
	}
	Notify(&Player, WorkId, Kind, EDAPublicWorkSabotageResult::Done, Outcome.Detection);
}

void UDAPublicWorksSabotageSubsystem::ShakeVillagers(FName Region, float SafetyLoss) const
{
	if (Region.IsNone() || !(SafetyLoss > 0.f))
	{
		return;
	}
	UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	if (!Sim || !Sim->IsSimulationRunning())
	{
		return;
	}
	// Same server-only write access the public works ledger uses for the fouled-well drain.
	FDANpcSimulation& Npcs = const_cast<FDANpcSimulation&>(Sim->GetSimulation());
	TArray<FDANpcId> Ids;
	for (const FDANpcRecord& Npc : Npcs.GetNpcs())
	{
		if (Npc.IsAlive() && Npc.HomeRegion == Region)
		{
			Ids.Add(Npc.Id);
		}
	}
	for (const FDANpcId Id : Ids)
	{
		if (FDANpcRecord* Npc = Npcs.GetMutableLivingNpc(Id))
		{
			Npc->Needs.Add(EDANeed::Safety, -SafetyLoss);
		}
	}
}

// ---- Overlays and the daily pass ----

void UDAPublicWorksSabotageSubsystem::PushOverlay(FName WorkId)
{
	UDAPublicWorksSubsystem* WorksSystem = UDAPublicWorksSubsystem::Get(this);
	if (!WorksSystem)
	{
		return;
	}
	const FDAPublicWorkOverlay Overlay = Ledger.OverlayFor(WorkId, NowWorldHours(), Rules);
	WorksSystem->SetOverlay(WorkId, Overlay);
	if (Overlay.IsNeutral())
	{
		OverlaidWorks.Remove(WorkId);
	}
	else
	{
		OverlaidWorks.Add(WorkId);
	}
}

void UDAPublicWorksSabotageSubsystem::PushAllOverlays()
{
	TSet<FName> Ids = OverlaidWorks;
	for (const FDAPublicWorkSabotageState& State : Ledger.GetSortedStates())
	{
		Ids.Add(State.WorkId);
	}
	for (const FName Id : Ids)
	{
		PushOverlay(Id);
	}
}

void UDAPublicWorksSabotageSubsystem::RunPass()
{
	UDAPublicWorksSubsystem* WorksSystem = UDAPublicWorksSubsystem::Get(this);
	if (!WorksSystem || !WorksSystem->IsSavingReady())
	{
		return; // Before the saved world is loaded, a pass would react to days the save already reacted to.
	}
	const double Now = NowWorldHours();
	const UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	const FDANpcSimulation* Npcs = Sim && Sim->IsSimulationRunning() ? &Sim->GetSimulation() : nullptr;
	const FDAPublicWorks& Works = WorksSystem->GetWorks();
	const FDAPublicWorksRules& WorkRules = WorksSystem->GetRules();

	FDAPublicWorkSabotageDayContext Day;
	if (Npcs)
	{
		Day.VillagersIn = [Npcs](FName Region)
		{
			int32 Count = 0;
			for (const FDANpcRecord& Npc : Npcs->GetNpcs())
			{
				Count += Npc.IsAlive() && Npc.HomeRegion == Region ? 1 : 0;
			}
			return Count;
		};
	}
	Day.ConditionOf = [&Works, &WorkRules](FName WorkId) { return Works.GetCondition(WorkId, WorkRules); };
	Day.RegionOf = [&Works](FName WorkId)
	{
		const FDAPublicWorkDefinitionData* Definition = Works.FindDefinition(WorkId);
		return Definition ? Definition->RegionId : NAME_None;
	};

	TMap<FName, float> Safety;
	const TArray<FDAPublicWorkSabotageReaction> Reactions = Ledger.StepDays(Day, Now, Rules, Safety);
	for (const FDAPublicWorkSabotageReaction& Reaction : Reactions)
	{
		if (Reaction.FoundDamage > 0.f)
		{
			UE_LOG(LogDALivelihoods, Log, TEXT("Public works: villagers found hidden weakening in %s and took out %.1f integrity of cut work."),
				*Reaction.WorkId.ToString(), Reaction.FoundDamage);
			WorksSystem->ApplyDamage(Reaction.WorkId, Reaction.FoundDamage, EDAPublicWorkDamageCause::Sabotage);
		}
	}
	for (const TPair<FName, float>& Pair : Safety)
	{
		ShakeVillagers(Pair.Key, Pair.Value);
	}
	Ledger.Prune(Now, Rules);
	PushAllOverlays();
}

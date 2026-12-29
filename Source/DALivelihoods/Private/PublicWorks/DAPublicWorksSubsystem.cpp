// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "PublicWorks/DAPublicWorksSubsystem.h"
#include "Economy/DAEconomyJournal.h"
#include "Economy/DAEconomySubsystem.h"
#include "DALivelihoodTime.h"
#include "DALivelihoods.h"
#include "DANpcSimulationSubsystem.h"
#include "DAPlayerState.h"
#include "Economy/DAWalletComponent.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Guilds/DAGuildRoster.h"
#include "Guilds/DAGuildSubsystem.h"
#include "Infamy/DAInfamyTypes.h"
#include "Items/DAInventoryComponent.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Persistence/DAPersistenceSubsystem.h"
#include "PublicWorks/DAPublicWorkSite.h"
#include "PublicWorks/DAPublicWorksComponent.h"
#include "PublicWorks/DAPublicWorksPersistence.h"
#include "PublicWorks/DAPublicWorksSettings.h"
#include "Territory/DATerritoryTypes.h"
#include "TimerManager.h"
#include "World/DAWorldEnvironment.h"
#include "World/DAWorldEnvironmentSettings.h"

namespace DAPublicWorksSubsystemPrivate
{
	constexpr int32 TopNamesShown = 5;
}

UDAPublicWorksSubsystem* UDAPublicWorksSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDAPublicWorksSubsystem>() : nullptr;
}

bool UDAPublicWorksSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && World->GetNetMode() != NM_Client;
}

void UDAPublicWorksSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	// Rules first: sites register at their begin play, which can come before ours.
	Rules = GetDefault<UDAPublicWorksSettings>()->Rules;
	FString Error;
	if (!Rules.Validate(Error))
	{
		UE_LOG(LogDALivelihoods, Warning, TEXT("Public works: settings rules are invalid (%s); using the defaults."), *Error);
		Rules = FDAPublicWorksRules();
	}
}

void UDAPublicWorksSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	const UDAPublicWorksSettings* Settings = GetDefault<UDAPublicWorksSettings>();

	if (UDAPersistenceSubsystem* Persistence = UDAPersistenceSubsystem::GetServer(this))
	{
		TWeakObjectPtr<UDAPublicWorksSubsystem> WeakThis(this);
		Persistence->RegisterWorldSection(DAPublicWorksPersistence::SectionId, DAPublicWorksPersistence::SectionVersion,
			[WeakThis](TArray<uint8>& OutData)
			{
				const UDAPublicWorksSubsystem* Self = WeakThis.Get();
				if (!Self)
				{
					return false;
				}
				DAPublicWorksPersistence::Write(Self->Works.GetSortedStates(), Self->Works.GetTotals(), Self->Works.GetLastRegionDay(), OutData);
				return true;
			},
			[WeakThis](uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError)
			{
				UDAPublicWorksSubsystem* Self = WeakThis.Get();
				TArray<FDAPublicWorkState> Saved;
				FDAPublicWorksTotals SavedTotals;
				int64 RegionDay = -1;
				if (!Self || !DAPublicWorksPersistence::Read(SavedVersion, Data, Saved, SavedTotals, RegionDay, OutError))
				{
					return false;
				}
				Self->Works.RestoreSaved(MoveTemp(Saved), SavedTotals, Self->Rules);
				Self->Works.SetLastRegionDay(RegionDay);
				Self->RefreshAllSites();
				return true;
			});
	}

	if (!Settings->bPublicWorksEnabled)
	{
		return;
	}
	InWorld.GetTimerManager().SetTimer(PassTimer, this, &UDAPublicWorksSubsystem::RunPass, FMath::Max(1.f, Settings->PassRealSeconds), true);
	PostLoginHandle = FGameModeEvents::OnGameModePostLoginEvent().AddUObject(this, &UDAPublicWorksSubsystem::HandlePostLogin);
	if (UDAGuildSubsystem* Guilds = UDAGuildSubsystem::Get(this))
	{
		TerritoryHandle = Guilds->OnTerritoryEventNative.AddUObject(this, &UDAPublicWorksSubsystem::HandleTerritoryEvent);
	}
	if (const AGameStateBase* GameState = InWorld.GetGameState())
	{
		for (APlayerState* PlayerState : GameState->PlayerArray)
		{
			EnsureComponent(PlayerState);
		}
	}
}

void UDAPublicWorksSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PassTimer);
	}
	FGameModeEvents::OnGameModePostLoginEvent().Remove(PostLoginHandle);
	if (UDAGuildSubsystem* Guilds = UDAGuildSubsystem::Get(this))
	{
		Guilds->OnTerritoryEventNative.Remove(TerritoryHandle);
	}
	Super::Deinitialize();
}

// ---- Sites ----

void UDAPublicWorksSubsystem::RegisterSite(ADAPublicWorkSite* Site)
{
	if (!Site)
	{
		return;
	}
	const FDAPublicWorkDefinitionData Definition = Site->GetEffectiveDefinition();
	if (const TWeakObjectPtr<ADAPublicWorkSite>* Existing = Sites.Find(Definition.WorkId); Existing && Existing->IsValid() && Existing->Get() != Site)
	{
		UE_LOG(LogDALivelihoods, Error, TEXT("Public works: %s and %s share WorkId %s; the second is ignored."),
			*GetNameSafe(Existing->Get()), *GetNameSafe(Site), *Definition.WorkId.ToString());
		return;
	}
	FString Error;
	if (!Works.RegisterWork(Definition, Rules, &Error))
	{
		UE_LOG(LogDALivelihoods, Error, TEXT("Public works: %s was not registered: %s"), *GetNameSafe(Site), *Error);
		return;
	}
	Sites.Add(Definition.WorkId, Site);
	RefreshSite(Definition.WorkId);
}

void UDAPublicWorksSubsystem::UnregisterSite(ADAPublicWorkSite* Site)
{
	if (Site)
	{
		const TWeakObjectPtr<ADAPublicWorkSite>* Existing = Sites.Find(Site->GetWorkId());
		if (Existing && Existing->Get() == Site)
		{
			Sites.Remove(Site->GetWorkId()); // The work's state stays and is still saved.
		}
	}
}

void UDAPublicWorksSubsystem::RefreshSite(FName WorkId)
{
	using namespace DAPublicWorksSubsystemPrivate;
	const TWeakObjectPtr<ADAPublicWorkSite>* Found = Sites.Find(WorkId);
	ADAPublicWorkSite* Site = Found ? Found->Get() : nullptr;
	const FDAPublicWorkState* State = Works.FindState(WorkId);
	if (!Site || !State)
	{
		return;
	}
	FDAPublicWorkView View;
	View.Condition = FDAPublicWorks::ConditionOf(*State, Rules);
	View.IntegrityPercent = static_cast<uint8>(FMath::Clamp(FMath::FloorToInt(State->Integrity), 0, 100));
	View.bRoundOpen = State->bRoundOpen;
	View.Lines = State->Lines;
	View.CoinsNeeded = State->CoinsNeeded;
	View.CoinsPledged = State->CoinsPledged;
	View.TimesRestored = State->TimesRestored;
	View.LastDamageCause = State->LastDamageCause;
	for (int32 Index = 0; Index < State->Contributors.Num() && Index < TopNamesShown; ++Index)
	{
		View.TopContributors.Add(State->Contributors[Index].Name);
	}
	for (int32 GuildIndex = 0; GuildIndex < State->GuildCredits.Num() && GuildIndex < TopNamesShown; ++GuildIndex)
	{
		View.TopGuilds.Add(State->GuildCredits[GuildIndex].Name);
	}
	const FDAPublicWorkOverlay Overlay = Works.GetOverlay(WorkId);
	View.bJammed = Overlay.bJammed;
	View.bPoisoned = Overlay.bPoisoned;
	Site->SetServerView(View, Works.IsCrossingOpen(WorkId, Rules));
}

void UDAPublicWorksSubsystem::RefreshAllSites()
{
	TArray<FName> Ids;
	Sites.GetKeys(Ids);
	for (const FName Id : Ids)
	{
		RefreshSite(Id);
	}
}

// ---- Players ----

UDAPublicWorksComponent* UDAPublicWorksSubsystem::EnsureComponent(APlayerState* PlayerState)
{
	if (!PlayerState)
	{
		return nullptr;
	}
	if (UDAPublicWorksComponent* Existing = PlayerState->FindComponentByClass<UDAPublicWorksComponent>())
	{
		return Existing;
	}
	UDAPublicWorksComponent* Component = NewObject<UDAPublicWorksComponent>(PlayerState, TEXT("PublicWorksComponent"));
	Component->SetIsReplicated(true);
	Component->RegisterComponent();
	return Component;
}

void UDAPublicWorksSubsystem::HandlePostLogin(AGameModeBase* GameMode, APlayerController* Controller)
{
	if (GameMode && GameMode->GetWorld() == GetWorld())
	{
		EnsureComponent(Controller ? Controller->PlayerState.Get() : nullptr);
	}
}

bool UDAPublicWorksSubsystem::IsSavingReady() const
{
	const UDAPersistenceSubsystem* Persistence = UDAPersistenceSubsystem::GetServer(this);
	if (!Persistence)
	{
		return true;
	}
	const EDAPersistenceState SaveState = Persistence->GetState();
	return SaveState == EDAPersistenceState::Disabled || SaveState == EDAPersistenceState::Running;
}

EDAPublicWorksResult UDAPublicWorksSubsystem::CheckPlayer(ADAPlayerState& Player, const ADAPublicWorkSite* Site) const
{
	if (!GetDefault<UDAPublicWorksSettings>()->bPublicWorksEnabled || !IsSavingReady())
	{
		return EDAPublicWorksResult::Disabled;
	}
	if (!Site || Site->GetWorld() != GetWorld() || !Works.FindDefinition(Site->GetWorkId()))
	{
		return EDAPublicWorksResult::UnknownWork;
	}
	// A contribution moves the player's coin or goods into saved world data: both sides must be saved, or a restart
	// could hand them back while the work keeps them.
	const UDAPersistenceSubsystem* Persistence = UDAPersistenceSubsystem::GetServer(this);
	if (Persistence && Persistence->GetState() == EDAPersistenceState::Running && !UDAPersistenceSubsystem::IsPlayerSaved(&Player))
	{
		return EDAPublicWorksResult::NotSaved;
	}
	const APawn* Pawn = Player.GetPawn();
	if (!Pawn || !Site->IsWithinReach(Pawn->GetActorLocation(), GetDefault<UDAPublicWorksSettings>()->DefaultContributeRangeCm))
	{
		return EDAPublicWorksResult::OutOfRange;
	}
	return EDAPublicWorksResult::Ok;
}

FDAPublicWorkDonor UDAPublicWorksSubsystem::MakeDonor(const ADAPlayerState& Player) const
{
	FDAPublicWorkDonor Donor;
	const FDAPlayerKey Key = FDAPlayerKey::FromPlayerState(&Player);
	Donor.Key = Key.ToString();
	Donor.Name = Player.GetPlayerName();
	if (const UDAGuildSubsystem* Guilds = UDAGuildSubsystem::Get(this))
	{
		if (const FDAGuild* Guild = Guilds->GetRoster().FindGuildOf(Key))
		{
			Donor.GuildTag = Guild->Tag;
		}
	}
	return Donor;
}

EDAPublicWorksResult UDAPublicWorksSubsystem::ContributeItems(ADAPlayerState& Player, ADAPublicWorkSite* Site, FName ItemId, int32 Count, int32& OutAccepted)
{
	OutAccepted = 0;
	const EDAPublicWorksResult Check = CheckPlayer(Player, Site);
	if (Check != EDAPublicWorksResult::Ok)
	{
		return Check;
	}
	if (Count <= 0 || ItemId.IsNone())
	{
		return EDAPublicWorksResult::InvalidCount;
	}
	UDAInventoryComponent* Bag = Player.GetInventoryComponent();
	if (!Bag)
	{
		return EDAPublicWorksResult::Disabled;
	}
	const FName WorkId = Site->GetWorkId();
	const int32 Needed = Works.GetItemsNeeded(WorkId, ItemId);
	if (Needed <= 0)
	{
		return Works.FindState(WorkId) && Works.FindState(WorkId)->bRoundOpen ? EDAPublicWorksResult::NotNeeded : EDAPublicWorksResult::NothingNeeded;
	}
	const int32 ToTake = FMath::Min(Count, Needed);
	if (Bag->GetInventory().CountItem(ItemId) < ToTake)
	{
		return EDAPublicWorksResult::MissingItems;
	}

	// Take from the bag first (it must really hold them), then give to the work; undo the bag if the work refuses.
	const FDAInventory Before = Bag->GetInventory();
	FDAInventory After = Before;
	if (After.RemoveItem(ItemId, ToTake) != EDAInventoryResult::Success || Bag->CommitServerInventory(After) != EDAInventoryResult::Success)
	{
		return EDAPublicWorksResult::MissingItems;
	}
	TArray<FDAPublicWorkEvent> Events;
	int32 Taken = 0;
	const EDAPublicWorksResult Result = Works.ContributeItems(WorkId, MakeDonor(Player), ItemId, ToTake, NowWorldHours(), Rules, Taken, &Events);
	if (Result != EDAPublicWorksResult::Ok || Taken != ToTake)
	{
		Bag->CommitServerInventory(Before);
		UE_LOG(LogDALivelihoods, Error, TEXT("Public works: %s refused %d %s after the check (%s); returned to the player."), *WorkId.ToString(), ToTake,
			*ItemId.ToString(), LexToString(Result));
		return Result == EDAPublicWorksResult::Ok ? EDAPublicWorksResult::ServerError : Result;
	}
	OutAccepted = Taken;
	UE_LOG(LogDALivelihoods, Log, TEXT("Public works: %s gave %d %s to %s"), *GetNameSafe(&Player), Taken, *ItemId.ToString(), *WorkId.ToString());
	HandleEvents(Events);
	RefreshSite(WorkId);
	return EDAPublicWorksResult::Ok;
}

EDAPublicWorksResult UDAPublicWorksSubsystem::ContributeCoins(ADAPlayerState& Player, ADAPublicWorkSite* Site, int64 Coins, int64& OutAccepted)
{
	OutAccepted = 0;
	const EDAPublicWorksResult Check = CheckPlayer(Player, Site);
	if (Check != EDAPublicWorksResult::Ok)
	{
		return Check;
	}
	if (Coins <= 0)
	{
		return EDAPublicWorksResult::InvalidCount;
	}
	UDAWalletComponent* Wallet = Player.GetWalletComponent();
	if (!Wallet)
	{
		return EDAPublicWorksResult::Disabled;
	}
	const FName WorkId = Site->GetWorkId();
	const int64 Needed = Works.GetCoinsNeeded(WorkId);
	if (Needed <= 0)
	{
		return Works.FindState(WorkId) && Works.FindState(WorkId)->bRoundOpen ? EDAPublicWorksResult::NotNeeded : EDAPublicWorksResult::NothingNeeded;
	}
	const int64 ToTake = FMath::Min(Coins, Needed);
	FDAEconomyReasonScope Why(DAEconomyReasons::PublicWorks);
	if (!Wallet->RemoveCoins(ToTake))
	{
		return EDAPublicWorksResult::CannotAfford;
	}
	TArray<FDAPublicWorkEvent> Events;
	int64 Taken = 0;
	const EDAPublicWorksResult Result = Works.ContributeCoins(WorkId, MakeDonor(Player), ToTake, NowWorldHours(), Rules, Taken, &Events);
	if (Result != EDAPublicWorksResult::Ok || Taken != ToTake)
	{
		Wallet->AddCoins(ToTake);
		UE_LOG(LogDALivelihoods, Error, TEXT("Public works: %s refused %lld coin after the check (%s); returned to the player."), *WorkId.ToString(), ToTake,
			LexToString(Result));
		return Result == EDAPublicWorksResult::Ok ? EDAPublicWorksResult::ServerError : Result;
	}
	OutAccepted = Taken;
	if (UDAEconomySubsystem* Economy = UDAEconomySubsystem::Get(this))
	{
		Economy->PostCoin(DAEconomyHolders::PublicWorks, Taken);
	}
	UE_LOG(LogDALivelihoods, Log, TEXT("Public works: %s gave %lld coin to %s"), *GetNameSafe(&Player), Taken, *WorkId.ToString());
	HandleEvents(Events);
	RefreshSite(WorkId);
	return EDAPublicWorksResult::Ok;
}

// ---- Time, damage and effects ----

double UDAPublicWorksSubsystem::NowWorldHours() const
{
	return DALivelihoodTime::GetWorldHours(this);
}

EDASeason UDAPublicWorksSubsystem::GetSeason() const
{
	const UDAWorldEnvironmentSubsystem* EnvSubsystem = UDAWorldEnvironmentSubsystem::Get(this);
	const ADAWorldEnvironment* Environment = EnvSubsystem ? EnvSubsystem->GetEnvironment() : nullptr;
	if (!Environment)
	{
		return GetDefault<UDAPublicWorksSettings>()->SeasonWithoutEnvironment;
	}
	return FDAWorldTime::SeasonAt(GetDefault<UDAWorldEnvironmentSettings>()->Time, Environment->GetWorldSeconds());
}

void UDAPublicWorksSubsystem::RunPass()
{
	if (!GetDefault<UDAPublicWorksSettings>()->bPublicWorksEnabled || !IsSavingReady())
	{
		return; // Before the saved world is loaded, a pass would roll days the save already rolled.
	}
	FDAPublicWorksStepContext Context(Rules, NowWorldHours(), GetSeason());

	const UDAWorldEnvironmentSubsystem* EnvSubsystem = UDAWorldEnvironmentSubsystem::Get(this);
	TWeakObjectPtr<ADAWorldEnvironment> Environment = EnvSubsystem ? EnvSubsystem->GetEnvironment() : nullptr;
	if (Environment.IsValid())
	{
		Context.WeatherOf = [Environment](FName Region)
		{
			FDAWeatherReport Report;
			ADAWorldEnvironment* Env = Environment.Get();
			return Env && Env->GetWeather(Region, Report) ? Report.State : EDAWeatherState::Clear;
		};
	}
	// The ledger writes NPC coin, goods and needs through the same server-only access the farms and shops use.
	UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	if (Sim && Sim->IsSimulationRunning())
	{
		Context.Npcs = const_cast<FDANpcSimulation*>(&Sim->GetSimulation());
	}
	Context.Catalog = UDAItemCatalogSubsystem::Get(this);

	TArray<FDAPublicWorkEvent> Events;
	Works.Step(Context, &Events);
	HandleEvents(Events);
	if (Events.Num() > 0)
	{
		RefreshAllSites();
	}
}

bool UDAPublicWorksSubsystem::ApplyDamage(FName WorkId, float Percent, EDAPublicWorkDamageCause Cause)
{
	TArray<FDAPublicWorkEvent> Events;
	if (!Works.ApplyDamage(WorkId, Percent, Cause, NowWorldHours(), Rules, &Events))
	{
		return false;
	}
	HandleEvents(Events);
	RefreshSite(WorkId);
	return true;
}

EDAPublicWorksResult UDAPublicWorksSubsystem::TakeFromRound(FName WorkId, FName ItemId, int64 MaxCount, int64& OutTaken)
{
	TArray<FDAPublicWorkEvent> Events;
	const EDAPublicWorksResult Result = Works.TakeFromRound(WorkId, ItemId, MaxCount, NowWorldHours(), Rules, OutTaken, &Events);
	if (Result == EDAPublicWorksResult::Ok)
	{
		HandleEvents(Events);
		RefreshSite(WorkId);
	}
	return Result;
}

void UDAPublicWorksSubsystem::UndoTake(FName WorkId, FName ItemId, int64 Count)
{
	Works.UndoTake(WorkId, ItemId, Count);
	RefreshSite(WorkId);
}

void UDAPublicWorksSubsystem::SetOverlay(FName WorkId, const FDAPublicWorkOverlay& Overlay)
{
	if (Works.GetOverlay(WorkId) != Overlay)
	{
		Works.SetOverlay(WorkId, Overlay);
		RefreshSite(WorkId);
	}
}

ADAPublicWorkSite* UDAPublicWorksSubsystem::FindSite(FName WorkId) const
{
	const TWeakObjectPtr<ADAPublicWorkSite>* Found = Sites.Find(WorkId);
	return Found ? Found->Get() : nullptr;
}

bool UDAPublicWorksSubsystem::AdminSetIntegrity(FName WorkId, float Integrity)
{
	TArray<FDAPublicWorkEvent> Events;
	if (!Works.AdminSetIntegrity(WorkId, Integrity, NowWorldHours(), Rules, &Events))
	{
		return false;
	}
	HandleEvents(Events);
	RefreshSite(WorkId);
	return true;
}

void UDAPublicWorksSubsystem::HandleTerritoryEvent(const FDATerritoryEvent& Event)
{
	if (Event.Type != EDATerritoryEventType::SiegeWonByAttackers)
	{
		return;
	}
	TArray<FDAPublicWorkEvent> Events;
	const int32 Hit = Works.DamageTerritory(Event.TerritoryId, Rules.SiegeDamagePercent, EDAPublicWorkDamageCause::Siege, NowWorldHours(), Rules, &Events);
	if (Hit > 0)
	{
		UE_LOG(LogDALivelihoods, Log, TEXT("Public works: the fall of %s damaged %d work(s)."), *Event.TerritoryId.ToString(), Hit);
		HandleEvents(Events);
		RefreshAllSites();
	}
}

void UDAPublicWorksSubsystem::HandleEvents(const TArray<FDAPublicWorkEvent>& Events)
{
	for (const FDAPublicWorkEvent& Event : Events)
	{
		if (Event.Type == EDAPublicWorkEventType::ConditionChanged)
		{
			UE_LOG(LogDALivelihoods, Log, TEXT("Public works: %s is now %s (was %s)"), *Event.WorkId.ToString(), LexToString(Event.NewCondition),
				LexToString(Event.OldCondition));
		}
		OnPublicWorkEventNative.Broadcast(Event);
	}
}

float UDAPublicWorksSubsystem::GetPriceMultiplier(FName Region, FName ItemId) const { return Works.GetPriceMultiplier(Region, ItemId, Rules); }
bool UDAPublicWorksSubsystem::IsCrossingOpen(FName WorkId) const { return Works.IsCrossingOpen(WorkId, Rules); }
bool UDAPublicWorksSubsystem::IsWaterFouled(FName Region) const { return Works.IsWaterFouled(Region, Rules); }
bool UDAPublicWorksSubsystem::IsRootrotHeldBack(FName Region) const { return Works.IsRootrotHeldBack(Region, Rules); }

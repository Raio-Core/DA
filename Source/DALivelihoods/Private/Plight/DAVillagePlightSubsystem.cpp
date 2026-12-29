// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Plight/DAVillagePlightSubsystem.h"
#include "DALivelihoodPersistence.h"
#include "DALivelihoods.h"
#include "DANpcArchetype.h"
#include "DANpcArchetypePresets.h"
#include "DANpcSimulation.h"
#include "DANpcSimulationSubsystem.h"
#include "DANpcMemory.h"
#include "DANpcTrader.h"
#include "DASimulationSettings.h"
#include "DAPlayerState.h"
#include "DAQuestSettings.h"
#include "DAQuestSubsystem.h"
#include "Enemies/DAEnemyCharacter.h"
#include "Enemies/DAEnemyDefinition.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Farming/DAFarmSubsystem.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Market/DAMarketSubsystem.h"
#include "Market/DAMarketTypes.h"
#include "Persistence/DAPersistenceSubsystem.h"
#include "Plight/DAPlightPersistence.h"
#include "Plight/DAPlightSettings.h"
#include "PublicWorks/DAPublicWorksSubsystem.h"
#include "Settlements/DASettlement.h"
#include "TimerManager.h"
#include "VillageHealth/DAVillageHealth.h"
#include "VillageHealth/DAVillageHealthSettings.h"
#include "VillageHealth/DAVillageHealthSubsystem.h"
#include "World/DAWorldEnvironment.h"
#include "World/DAWorldEnvironmentSettings.h"
#include "World/DAWorldTime.h"

namespace DAVillagePlightPrivate
{
	constexpr double SecondsPerHour = 3600.0;
	constexpr double SecondsPerDay = 86400.0;

	const FName BannerKey(TEXT("Plight_Plea"));
	const FName WellKey(TEXT("Plight_Well"));

	/** Who speaks for a village about each cause, most fitting first. */
	TArray<FName> SpokesRoles(EDAPlightCause Cause)
	{
		switch (Cause)
		{
		case EDAPlightCause::Famine:      return {TEXT("Farmer"), TEXT("Cook")};
		case EDAPlightCause::Sickness:    return {TEXT("Cook"), TEXT("Farmer")};
		case EDAPlightCause::Blight:      return {TEXT("Farmer"), TEXT("Labourer")};
		case EDAPlightCause::BrokenWorks: return {TEXT("Carpenter"), TEXT("Labourer")};
		case EDAPlightCause::Raiders:     return {TEXT("Soldier"), TEXT("Labourer")};
		case EDAPlightCause::Wildlife:    return {TEXT("Labourer"), TEXT("Farmer")};
		case EDAPlightCause::LostLabour:  return {TEXT("Smith"), TEXT("Labourer")};
		default:                          return {};
		}
	}

	/** Causes whose delivered goods are used up on arrival (remedies given, salt laid, timber built in). */
	bool UsesUpDelivery(EDAPlightCause Cause)
	{
		return Cause == EDAPlightCause::Sickness || Cause == EDAPlightCause::Blight || Cause == EDAPlightCause::BrokenWorks;
	}

	bool IsBigSettlement(int32 Founded, int32 Soldiers)
	{
		return Soldiers >= 3 || Founded >= 15;
	}
}

/** Puts plight pleas on the quest boards and hears how they end. */
class FDAPlightQuestSource final : public IDAQuestOfferSource
{
public:
	explicit FDAPlightQuestSource(UDAVillagePlightSubsystem& InOwner) : Owner(&InOwner) {}

	virtual bool OwnsQuest(const FDAQuest& Quest) const override { return Quest.Reason == EDAQuestReason::Plight; }

	virtual void ProposeOffers(FName Region, const TSet<FDANpcId>& BusyGivers, int32 Room, double NowSimSeconds, TArray<FDAQuest>& OutOffers) override;
	virtual void OnOfferPosted(const FDAQuest& Offer) override;
	virtual bool IsStillNeeded(const FDAQuest& Quest, double NowSimSeconds) const override;
	virtual EDAQuestResult CanAccept(const ADAPlayerState& Player, const FDAQuest& Quest) const override;
	virtual void OnQuestAccepted(ADAPlayerState& Player, const FDAQuest& Quest) override;
	virtual void OnQuestEnded(ADAPlayerState* Player, const FDAQuest& Quest, EDAQuestEnd How, double NowSimSeconds) override;

private:
	TWeakObjectPtr<UDAVillagePlightSubsystem> Owner;
};

// ---- Subsystem ----

UDAVillagePlightSubsystem* UDAVillagePlightSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDAVillagePlightSubsystem>() : nullptr;
}

bool UDAVillagePlightSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && World->GetNetMode() != NM_Client && Super::ShouldCreateSubsystem(Outer);
}

const FDAPlightRules& UDAVillagePlightSubsystem::GetRules() const
{
	return GetDefault<UDAVillagePlightSettings>()->Rules;
}

double UDAVillagePlightSubsystem::NowSimSeconds() const
{
	const UDANpcSimulationSubsystem* Npcs = UDANpcSimulationSubsystem::Get(this);
	return Npcs ? Npcs->GetSimTimeSeconds() : 0.0;
}

void UDAVillagePlightSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	const UDAVillagePlightSettings* Settings = GetDefault<UDAVillagePlightSettings>();

	// Saved even when switched off, so a world keeps its villages' history across a toggle.
	if (UDAPersistenceSubsystem* Persistence = UDAPersistenceSubsystem::GetServer(this))
	{
		TWeakObjectPtr<UDAVillagePlightSubsystem> WeakThis(this);
		Persistence->RegisterWorldSection(DAPlightPersistence::SectionId, DAPlightPersistence::SectionVersion,
			[WeakThis](TArray<uint8>& OutData)
			{
				const UDAVillagePlightSubsystem* Self = WeakThis.Get();
				if (!Self)
				{
					return false;
				}
				DAPlightPersistence::Write(Self->State, OutData);
				return true;
			},
			[WeakThis](uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError)
			{
				UDAVillagePlightSubsystem* Self = WeakThis.Get();
				FDAPlightSaveState Loaded;
				if (!Self || !DAPlightPersistence::Read(SavedVersion, Data, Loaded, OutError))
				{
					return false;
				}
				Self->State = MoveTemp(Loaded);
				return true;
			});
	}

	if (!Settings->bEnabled)
	{
		return;
	}
	QuestSource = MakeShared<FDAPlightQuestSource>(*this);
	if (UDAQuestSubsystem* Quests = UDAQuestSubsystem::Get(this))
	{
		Quests->AddOfferSource(QuestSource);
	}
	if (UDAMarketSubsystem* Market = UDAMarketSubsystem::GetServer(this))
	{
		TradeHandle = Market->OnTradeExecuted.AddUObject(this, &UDAVillagePlightSubsystem::HandleTrade);
	}
	if (UDAFarmSubsystem* Farms = UDAFarmSubsystem::Get(this))
	{
		Farms->OnFarmEvent.AddDynamic(this, &UDAVillagePlightSubsystem::HandleFarmEvent);
		bBoundFarms = true;
	}
	InWorld.GetTimerManager().SetTimer(PassTimer, this, &UDAVillagePlightSubsystem::RunPass, FMath::Max(1.f, Settings->PassSeconds), true, 2.f);
}

void UDAVillagePlightSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PassTimer);
	}
	if (QuestSource.IsValid())
	{
		if (UDAQuestSubsystem* Quests = UDAQuestSubsystem::Get(this))
		{
			Quests->RemoveOfferSource(QuestSource);
		}
		QuestSource.Reset();
	}
	if (TradeHandle.IsValid())
	{
		if (UDAMarketSubsystem* Market = UDAMarketSubsystem::GetServer(this))
		{
			Market->OnTradeExecuted.Remove(TradeHandle);
		}
		TradeHandle.Reset();
	}
	if (bBoundFarms)
	{
		if (UDAFarmSubsystem* Farms = UDAFarmSubsystem::Get(this))
		{
			Farms->OnFarmEvent.RemoveDynamic(this, &UDAVillagePlightSubsystem::HandleFarmEvent);
		}
		bBoundFarms = false;
	}
	Super::Deinitialize();
}

FDAVillagePlight* UDAVillagePlightSubsystem::FindPlight(FName Region)
{
	return State.Plights.FindByPredicate([Region](const FDAVillagePlight& P) { return P.Region == Region; });
}

const FDAVillagePlight* UDAVillagePlightSubsystem::FindPlight(FName Region) const
{
	return State.Plights.FindByPredicate([Region](const FDAVillagePlight& P) { return P.Region == Region; });
}

FDAPlightPleaRecord* UDAVillagePlightSubsystem::FindPlea(int64 QuestId)
{
	return State.Pleas.FindByPredicate([QuestId](const FDAPlightPleaRecord& P) { return P.QuestId == QuestId; });
}

bool UDAVillagePlightSubsystem::GetVillagePlight(FName Region, FDAVillagePlightView& OutView) const
{
	const FDAVillagePlight* Plight = FindPlight(Region);
	if (!Plight)
	{
		return false;
	}
	OutView = Plight->MakeView(GetRules().Wellbeing);
	return true;
}

EDAPlightWelcome UDAVillagePlightSubsystem::GetWelcome(const APlayerState* Player, FName Region) const
{
	const FDAVillagePlight* Plight = FindPlight(Region);
	const FName Key = DALivelihoodKeys::PlayerKey(Player);
	if (!Plight || Key.IsNone())
	{
		return EDAPlightWelcome::Neutral;
	}
	return State.Standing.GetWelcome(Key, Region, Plight->Faction, GetRules().Standing);
}

float UDAVillagePlightSubsystem::GetStanding(const APlayerState* Player, FName Region) const
{
	const FDAVillagePlight* Plight = FindPlight(Region);
	const FName Key = DALivelihoodKeys::PlayerKey(Player);
	return Plight && !Key.IsNone() ? State.Standing.GetCombined(Key, Region, Plight->Faction, GetRules().Standing) : 0.f;
}

bool UDAVillagePlightSubsystem::WillTradeWith(const APlayerState* Player, FName Region) const
{
	return !GetRules().Standing.bShunnedCannotTrade || GetWelcome(Player, Region) != EDAPlightWelcome::Shunned;
}

void UDAVillagePlightSubsystem::HandleFarmEvent(const FDAFarmEvent& Event)
{
	if (Event.Type != EDAFarmEventType::CropRotted)
	{
		return;
	}
	const UDAFarmSubsystem* Farms = UDAFarmSubsystem::Get(this);
	if (const FDAFarmPlot* Plot = Farms ? Farms->GetFarms().FindPlot(Event.Site) : nullptr)
	{
		RottedAt.FindOrAdd(Plot->Region).Add(NowSimSeconds());
	}
}

void UDAVillagePlightSubsystem::GatherSpots(TArray<FSpot>& OutSpots) const
{
	OutSpots.Reset();
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	for (TActorIterator<ADASettlement> It(World); It; ++It)
	{
		const FName Region = It->GetRegion();
		if (Region.IsNone() || OutSpots.ContainsByPredicate([Region](const FSpot& S) { return S.Region == Region; }))
		{
			continue;
		}
		FSpot& Spot = OutSpots.AddDefaulted_GetRef();
		Spot.Region = Region;
		Spot.Faction = It->GetFactionId();
		Spot.Centre = It->GetActorLocation();
		Spot.Radius = It->GetRadius();
		for (const FDASettlementRole& Role : It->GetRoles())
		{
			Spot.Founded += FMath::Max(0, Role.Count);
			Spot.Soldiers += Role.Role == TEXT("Soldier") ? FMath::Max(0, Role.Count) : 0;
		}
		Spot.bBig = DAVillagePlightPrivate::IsBigSettlement(Spot.Founded, Spot.Soldiers);
	}
	OutSpots.Sort([](const FSpot& A, const FSpot& B) { return A.Region.LexicalLess(B.Region); });
	for (FSpot& Spot : OutSpots)
	{
		if (Spot.bBig)
		{
			continue;
		}
		double Nearest = -1.0;
		for (const FSpot& Other : OutSpots)
		{
			if (&Other != &Spot && Other.bBig)
			{
				const double Km = FVector::Dist2D(Spot.Centre, Other.Centre) / 100000.0;
				Nearest = Nearest < 0.0 ? Km : FMath::Min(Nearest, Km);
			}
		}
		Spot.IsolationKm = static_cast<float>(Nearest < 0.0 ? 5.0 : Nearest);
	}
}

void UDAVillagePlightSubsystem::RunPass()
{
	using namespace DAVillagePlightPrivate;
	if (!GetDefault<UDAVillagePlightSettings>()->bEnabled)
	{
		return;
	}
	UDANpcSimulationSubsystem* Npcs = UDANpcSimulationSubsystem::Get(this);
	if (!Npcs || !Npcs->IsSimulationRunning())
	{
		return;
	}
	const double Now = Npcs->GetSimTimeSeconds();
	if (State.LastDaySimTime < 0.0)
	{
		State.LastDaySimTime = Now;
	}

	// Who is standing in a village that begs, and for how long: walking past is remembered when the village recovers.
	const double PassHours = LastPassSimTime >= 0.0 ? FMath::Max(0.0, Now - LastPassSimTime) / SecondsPerHour : 0.0;
	LastPassSimTime = Now;
	if (PassHours > 0.0)
	{
		TArray<FSpot> Spots;
		GatherSpots(Spots);
		const float Scale = GetDefault<UDAVillagePlightSettings>()->PresenceRadiusScale;
		const AGameStateBase* GameState = GetWorld() ? GetWorld()->GetGameState() : nullptr;
		for (const FSpot& Spot : Spots)
		{
			const FDAVillagePlight* Plight = FindPlight(Spot.Region);
			if (!Plight || !Plight->bDistressed || !GameState)
			{
				continue;
			}
			const float Worst = FDAPlightMath::Severity(*Plight, Plight->GetWorstCause(), GetRules());
			for (APlayerState* PlayerState : GameState->PlayerArray)
			{
				const APawn* Pawn = PlayerState ? PlayerState->GetPawn() : nullptr;
				const FName Key = DALivelihoodKeys::PlayerKey(PlayerState);
				if (!Pawn || Key.IsNone() || FVector::Dist2D(Pawn->GetActorLocation(), Spot.Centre) > Spot.Radius * Scale)
				{
					continue;
				}
				FDAPlightPresence* Entry = State.Presence.FindByPredicate([&Spot, Key](const FDAPlightPresence& P) { return P.Region == Spot.Region && P.Player == Key; });
				if (!Entry)
				{
					Entry = &State.Presence.AddDefaulted_GetRef();
					Entry->Region = Spot.Region;
					Entry->Player = Key;
					Entry->Person = Npcs->GetPlayerPerson(PlayerState);
				}
				Entry->Hours += static_cast<float>(PassHours);
				Entry->WorstSeverity = FMath::Max(Entry->WorstSeverity, Worst);
			}
		}
	}

	if (Now - State.LastDaySimTime >= SecondsPerDay)
	{
		StepDay();
	}
}

void UDAVillagePlightSubsystem::StepDay()
{
	using namespace DAVillagePlightPrivate;
	UDANpcSimulationSubsystem* Npcs = UDANpcSimulationSubsystem::Get(this);
	if (!Npcs)
	{
		return;
	}
	const FDAPlightRules& Rules = GetRules();
	const double Now = Npcs->GetSimTimeSeconds();
	const double DtDays = State.LastDaySimTime >= 0.0 ? FMath::Clamp((Now - State.LastDaySimTime) / SecondsPerDay, 1.0, 30.0) : 1.0;
	State.LastDaySimTime = Now;

	TArray<FSpot> Spots;
	GatherSpots(Spots);
	if (Spots.IsEmpty())
	{
		return;
	}

	// What the simulation holds per region, as village health counts it.
	const FDAVillageHealthRules& HealthRules = GetDefault<UDAVillageHealthSettings>()->Rules;
	TMap<FName, FDAVillageHealthInputs> Counts;
	for (const FSpot& Each : Spots)
	{
		Counts.Add(Each.Region);
	}
	const UDAFarmSubsystem* Farms = UDAFarmSubsystem::Get(this);
	TSet<FName> GrainItems;
	if (Farms)
	{
		for (const FDACropSpec& Crop : Farms->GetRules().Crops)
		{
			if (!Crop.YieldItem.IsNone())
			{
				GrainItems.Add(Crop.YieldItem);
			}
		}
	}
	FDAVillageHealthMath::GatherNpcs(Npcs->GetSimulation(), GrainItems, HealthRules,
		[](FName ArchetypeId) { return DANpcArchetypePresets::GetRole(ArchetypeId); }, Counts);
	if (Farms)
	{
		FDAVillageHealthMath::GatherPlots(Farms->GetFarms().GetPlots(), Counts);
	}

	// Food held and soldiers left, per region.
	TMap<FName, int64> Food;
	TMap<FName, int32> Soldiers;
	for (const FDANpcRecord& Npc : Npcs->GetSimulation().GetNpcs())
	{
		if (!Npc.IsAlive() || !Counts.Contains(Npc.HomeRegion))
		{
			continue;
		}
		if (DANpcArchetypePresets::GetRole(Npc.ArchetypeId) == TEXT("Soldier"))
		{
			++Soldiers.FindOrAdd(Npc.HomeRegion);
		}
		if (const UDANpcArchetype* Archetype = Npcs->FindArchetype(Npc.ArchetypeId))
		{
			int64& Held = Food.FindOrAdd(Npc.HomeRegion);
			for (const FDANpcConsumable& Eat : Archetype->Consumables)
			{
				if (Eat.Need == EDANeed::Hunger && !Eat.GetItemId().IsNone())
				{
					Held += Npc.Inventory.CountItem(Eat.GetItemId());
				}
			}
		}
	}

	// Creatures near each settlement: Rootrot for blight, raiders and beasts by the pleas' own lists.
	const FDAPlightAsk* RaidAsk = Rules.Pleas.Asks.IsValidIndex(static_cast<int32>(EDAPlightCause::Raiders)) ? &Rules.Pleas.Asks[static_cast<int32>(EDAPlightCause::Raiders)] : nullptr;
	const FDAPlightAsk* BeastAsk = Rules.Pleas.Asks.IsValidIndex(static_cast<int32>(EDAPlightCause::Wildlife)) ? &Rules.Pleas.Asks[static_cast<int32>(EDAPlightCause::Wildlife)] : nullptr;
	TMap<FName, int32> Bandits;
	TMap<FName, int32> Beasts;
	for (TActorIterator<ADAEnemyCharacter> It(GetWorld()); It; ++It)
	{
		const UDAEnemyDefinition* Definition = It->GetDefinition();
		if (!Definition || It->IsDead())
		{
			continue;
		}
		const FName EnemyId = Definition->GetEnemyId();
		const bool bBandit = RaidAsk && RaidAsk->Ids.Contains(EnemyId);
		const bool bBeast = BeastAsk && BeastAsk->Ids.Contains(EnemyId);
		const FVector Where = It->GetActorLocation();
		for (const FSpot& Near : Spots)
		{
			const double Reach = static_cast<double>(Near.Radius) * FMath::Max(1.f, HealthRules.RootrotRadiusScale);
			if (FVector::Dist2D(Where, Near.Centre) > Reach)
			{
				continue;
			}
			Counts.FindChecked(Near.Region).RootrotNearby += Definition->bRootrotTouched ? 1 : 0;
			Bandits.FindOrAdd(Near.Region) += bBandit ? 1 : 0;
			Beasts.FindOrAdd(Near.Region) += bBeast ? 1 : 0;
		}
	}

	// Public works serving each region, as one condition.
	TMap<FName, TPair<double, int32>> Works;
	if (const UDAPublicWorksSubsystem* PublicWorks = UDAPublicWorksSubsystem::Get(this))
	{
		for (const FDAPublicWorkState& Work : PublicWorks->GetWorks().GetSortedStates())
		{
			if (const FDAPublicWorkDefinitionData* Definition = PublicWorks->GetWorks().FindDefinition(Work.WorkId))
			{
				TPair<double, int32>& Sum = Works.FindOrAdd(Definition->RegionId);
				Sum.Key += FMath::Clamp(static_cast<double>(Work.Integrity) / 100.0, 0.0, 1.0);
				++Sum.Value;
			}
		}
	}

	// Season and weather.
	int32 SeasonIndex = 0;
	if (Farms)
	{
		SeasonIndex = static_cast<int32>(Farms->GetSeason());
	}
	for (const FSpot& Spot : Spots)
	{
		FDAVillagePlight* Plight = FindPlight(Spot.Region);
		if (!Plight)
		{
			Plight = &State.Plights.AddDefaulted_GetRef();
			FDAPlightMath::Found(*Plight, Spot.Region, Spot.Faction, Spot.Centre, Rules.Seed, Rules);
		}
		Plight->Faction = Spot.Faction;
		Plight->Centre = Spot.Centre;

		FDAPlightInputs In;
		In.Health = Counts.FindChecked(Spot.Region);
		In.Levels = FDAVillageHealthMath::Compute(Spot.Region, In.Health, HealthRules);
		In.Founded = Spot.Founded;
		In.Homes = Spot.Founded;
		In.Soldiers = Soldiers.FindRef(Spot.Region);
		In.FoodHeld = Food.FindRef(Spot.Region);
		TArray<double>& Rotted = RottedAt.FindOrAdd(Spot.Region);
		Rotted.RemoveAll([Now, &HealthRules](double When) { return Now - When > static_cast<double>(HealthRules.RecentWorldHours) * SecondsPerHour; });
		In.RottedPlots = Rotted.Num();
		In.SeasonIndex = SeasonIndex;
		In.WeatherSeverity = FDAPlightMath::SeasonalWeather(Rules.Seed, Plight->Day, SeasonIndex);
		In.IsolationKm = Spot.IsolationKm;
		if (const TPair<double, int32>* Sum = Works.Find(Spot.Region); Sum && Sum->Value > 0)
		{
			In.PublicWorksCondition = static_cast<float>(Sum->Key / Sum->Value);
		}
		In.BanditsNearby = Bandits.FindRef(Spot.Region);
		In.BeastsNearby = Beasts.FindRef(Spot.Region);

		const FDAPlightDayResult Day = FDAPlightMath::Step(*Plight, In, Rules, DtDays, Now);
		ApplyDayToWorld(Spot, *Plight, Day);
		UpdateTells(Spot, *Plight, Day);
		if (Day.bFellIntoDistress)
		{
			UE_LOG(LogDALivelihoods, Log, TEXT("Plight: %s fell below healthy (%.2f, worst %s)"), *Spot.Region.ToString(), Plight->Wellbeing,
				FDAPlightMath::CauseName(Plight->GetWorstCause()));
		}
		if (Day.bRecovered)
		{
			UE_LOG(LogDALivelihoods, Log, TEXT("Plight: %s recovered (%.2f)"), *Spot.Region.ToString(), Plight->Wellbeing);
			ResolveEpisode(Spot);
		}
	}

	// Pleas that ran out on the board, standing that fades, stories on the road.
	State.Pleas.RemoveAll([Now](const FDAPlightPleaRecord& Plea) { return Plea.TakenBy.IsEmpty() && Now > Plea.ExpiresSimTime; });
	State.Standing.Fade(DtDays, Rules.Standing);
	SpreadStories(Spots);
}

void UDAVillagePlightSubsystem::ApplyDayToWorld(const FSpot& Spot, const FDAVillagePlight& Plight, const FDAPlightDayResult& Day)
{
	UDANpcSimulationSubsystem* Npcs = UDANpcSimulationSubsystem::Get(this);
	if (!Npcs || (Day.FoodTakenShare <= 0.f && Day.RestDrain <= 0.f && Day.FearDrop <= 0.f))
	{
		return;
	}
	TArray<FDANpcId> Living;
	for (const FDANpcRecord& Record : Npcs->GetSimulation().GetNpcs())
	{
		if (Record.IsAlive() && Record.HomeRegion == Spot.Region)
		{
			Living.Add(Record.Id);
		}
	}
	int32 SickLeft = FMath::RoundToInt(static_cast<float>(Living.Num()) * Plight.SickShare);
	for (int32 Index = 0; Index < Living.Num(); ++Index)
	{
		FDANpcRecord* Npc = Npcs->GetMutableLivingNpc(Living[Index]);
		const UDANpcArchetype* Archetype = Npc ? Npcs->FindArchetype(Npc->ArchetypeId) : nullptr;
		if (!Npc)
		{
			continue;
		}
		if (Day.FoodTakenShare > 0.f && Archetype)
		{
			for (const FDANpcConsumable& Eat : Archetype->Consumables)
			{
				const FName Item = Eat.GetItemId();
				const int32 Held = Item.IsNone() || Eat.Need != EDANeed::Hunger ? 0 : Npc->Inventory.CountItem(Item);
				const int32 Taken = FMath::Min(Held, FMath::FloorToInt(static_cast<double>(Held) * Day.FoodTakenShare + 0.5));
				if (Taken > 0 && Npc->Inventory.RemoveItem(Item, Taken) == EDAInventoryResult::Success)
				{
					State.FoodCarriedOff += Taken;
				}
			}
		}
		// The sick are spread through the village by the day's roll order: the first SickShare of the living, rotated by day.
		const int32 Rotated = (Index + static_cast<int32>(Plight.Day % FMath::Max(1, Living.Num()))) % FMath::Max(1, Living.Num());
		if (Day.RestDrain > 0.f && Rotated < SickLeft)
		{
			Npc->Needs.Rest = FMath::Max(0.f, Npc->Needs.Rest - Day.RestDrain);
		}
		if (Day.FearDrop > 0.f)
		{
			Npc->Needs.Safety = FMath::Max(0.f, Npc->Needs.Safety - Day.FearDrop);
		}
	}
}

void UDAVillagePlightSubsystem::UpdateTells(const FSpot& Spot, const FDAVillagePlight& Plight, const FDAPlightDayResult& Day)
{
	using namespace DAVillagePlightPrivate;
	UDAVillageHealthSubsystem* Health = UDAVillageHealthSubsystem::Get(this);
	if (!Health)
	{
		return;
	}
	const UDAVillagePlightSettings* Settings = GetDefault<UDAVillagePlightSettings>();
	// The plea banner hangs at the gate while the village begs: on the far side from the market, toward the road.
	const FVector Gate = Spot.Centre + FVector(0.f, -Spot.Radius * 0.9f, 0.f);
	if (Plight.bDistressed)
	{
		Health->SetMarker(Spot.Region, BannerKey, EDAVillageMarkerKind::PleaBanner, Gate);
	}
	else
	{
		Health->ClearMarker(Spot.Region, BannerKey);
	}
	if (Plight.GetPressure(EDAPlightCause::Sickness) >= Settings->FouledWellAtSickness)
	{
		Health->SetMarker(Spot.Region, WellKey, EDAVillageMarkerKind::FouledWell, Spot.Centre + FVector(Spot.Radius * 0.15f, 0.f, 0.f));
	}
	else
	{
		Health->ClearMarker(Spot.Region, WellKey);
	}
	if (Day.bRaid)
	{
		// A scorch mark at a home on the outskirts, a different one each raid.
		const double Angle = FDAPlightMath::Roll(GetRules().Seed, Spot.Region, Plight.Day, 0x5C0C) * UE_DOUBLE_TWO_PI;
		const FVector Where = Spot.Centre + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0) * (Spot.Radius * 0.75);
		Health->SetMarker(Spot.Region, FName(*FString::Printf(TEXT("Plight_Scorch_%lld"), Plight.Day)), EDAVillageMarkerKind::Scorched, Where,
			Settings->ScorchWorldHours);
	}
}

FDANpcId UDAVillagePlightSubsystem::PickSpokesperson(FName Region, EDAPlightCause Cause, const TSet<FDANpcId>& Busy) const
{
	const UDANpcSimulationSubsystem* Npcs = UDANpcSimulationSubsystem::Get(this);
	if (!Npcs)
	{
		return FDANpcId();
	}
	const TArray<FName> Roles = DAVillagePlightPrivate::SpokesRoles(Cause);
	FDANpcId Best;
	int32 BestRank = MAX_int32;
	for (const FDANpcRecord& Npc : Npcs->GetSimulation().GetNpcs())
	{
		if (!Npc.IsAlive() || Npc.HomeRegion != Region || Busy.Contains(Npc.Id))
		{
			continue;
		}
		const int32 RoleIndex = Roles.Find(DANpcArchetypePresets::GetRole(Npc.ArchetypeId));
		const int32 Rank = RoleIndex == INDEX_NONE ? Roles.Num() : RoleIndex;
		if (Rank < BestRank || (Rank == BestRank && Npc.Id.Value < Best.Value))
		{
			Best = Npc.Id;
			BestRank = Rank;
		}
	}
	return Best;
}

FName UDAVillagePlightSubsystem::VillageFood(FName Region) const
{
	const UDANpcSimulationSubsystem* Npcs = UDANpcSimulationSubsystem::Get(this);
	if (!Npcs)
	{
		return NAME_None;
	}
	TMap<FName, int32> Votes;
	for (const FDANpcRecord& Npc : Npcs->GetSimulation().GetNpcs())
	{
		const UDANpcArchetype* Archetype = Npc.IsAlive() && Npc.HomeRegion == Region ? Npcs->FindArchetype(Npc.ArchetypeId) : nullptr;
		if (!Archetype)
		{
			continue;
		}
		for (const FDANpcConsumable& Eat : Archetype->Consumables)
		{
			if (Eat.Need == EDANeed::Hunger && !Eat.GetItemId().IsNone())
			{
				++Votes.FindOrAdd(Eat.GetItemId());
				break;
			}
		}
	}
	FName Best;
	int32 BestVotes = 0;
	for (const TPair<FName, int32>& Pair : Votes)
	{
		if (Pair.Value > BestVotes || (Pair.Value == BestVotes && Pair.Key.LexicalLess(Best)))
		{
			Best = Pair.Key;
			BestVotes = Pair.Value;
		}
	}
	return Best;
}

void UDAVillagePlightSubsystem::RecordDeed(FName PlayerKey, const FDAPersonRef& Person, FName Region, EDAPlightDeed Deed, float StandingDelta,
	float Severity, FDANpcId Target)
{
	FDAVillagePlight* Plight = FindPlight(Region);
	if (!Plight || PlayerKey.IsNone())
	{
		return;
	}
	const FDAPlightRules& Rules = GetRules();
	State.Standing.Add(PlayerKey, Region, Plight->Faction, StandingDelta, Rules.Standing);

	int64 FactId = 0;
	UDANpcSimulationSubsystem* Npcs = UDANpcSimulationSubsystem::Get(this);
	if (Npcs && Person.IsValid())
	{
		const FDANpcRecord* TargetNpc = Npcs->GetSimulation().FindNpc(Target);
		FDANpcFact Fact;
		Fact.Kind = DAPlightFactKind(Deed);
		Fact.Actor = Person;
		Fact.Target = Target.IsValid() ? FDAPersonRef::FromNpc(Target) : FDAPersonRef();
		Fact.Region = Region;
		Fact.Location = TargetNpc ? TargetNpc->HomeLocation : Plight->Centre;
		Fact.SimTime = Npcs->GetSimTimeSeconds();
		Fact.Severity = 0.5f + 2.5f * FMath::Clamp(Severity, 0.f, 1.f) * (Deed == EDAPlightDeed::PartlyRelieved ? 0.6f : 1.f);
		FactId = Npcs->ReportIncident(Fact);
	}

	FDAPlightStory& Story = State.Stories.AddDefaulted_GetRef();
	Story.FactId = FactId;
	Story.Player = PlayerKey;
	Story.Person = Person;
	Story.OriginRegion = Region;
	Story.OriginFaction = Plight->Faction;
	Story.Origin = Plight->Centre;
	Story.Deed = Deed;
	Story.Standing = FMath::Clamp(StandingDelta, -100.f, 100.f);
	Story.Severity = FMath::Clamp(Severity, 0.f, 1.f);
	Story.StartSimTime = NowSimSeconds();
	Story.Reached.Add(Region);
}

void UDAVillagePlightSubsystem::ResolveEpisode(const FSpot& Spot)
{
	const FDAPlightRules& Rules = GetRules();
	const TSet<FDANpcId> Nobody;
	const FDANpcId Spokes = PickSpokesperson(Spot.Region, EDAPlightCause::Famine, Nobody);
	for (const FDAPlightPresence& Entry : State.Presence)
	{
		if (Entry.Region != Spot.Region || Entry.bHelped)
		{
			continue;
		}
		FDAPlightDeedContext Context;
		Context.Deed = EDAPlightDeed::Ignored;
		Context.Severity = Entry.WorstSeverity;
		Context.PresenceHours = Entry.Hours;
		const float Delta = FDAPlightMath::DeedStanding(Context, Rules.Standing);
		if (Delta < -0.25f)
		{
			RecordDeed(Entry.Player, Entry.Person, Spot.Region, EDAPlightDeed::Ignored, Delta, Entry.WorstSeverity * 0.5f, Spokes);
		}
	}
	State.Presence.RemoveAll([&Spot](const FDAPlightPresence& Gone) { return Gone.Region == Spot.Region; });
}

void UDAVillagePlightSubsystem::SpreadStories(const TArray<FSpot>& Spots)
{
	UDANpcSimulationSubsystem* Npcs = UDANpcSimulationSubsystem::Get(this);
	const FDAPlightRules& Rules = GetRules();
	const int32 MaxRumours = GetDefault<UDAVillagePlightSettings>()->MaxRumoursPerEcho;
	TArray<FDAPlightPlace> Places;
	for (const FSpot& Spot : Spots)
	{
		FDAPlightPlace& Place = Places.AddDefaulted_GetRef();
		Place.Region = Spot.Region;
		Place.Faction = Spot.Faction;
		Place.Centre = Spot.Centre;
	}
	TArray<FDAPlightEcho> Echoes;
	FDAPlightGossip::Advance(State.Stories, Places, NowSimSeconds(), Rules.Gossip, Echoes);
	for (const FDAPlightEcho& Echo : Echoes)
	{
		if (!State.Stories.IsValidIndex(Echo.StoryIndex))
		{
			continue;
		}
		const FDAPlightStory& Story = State.Stories[Echo.StoryIndex];
		const FDAVillagePlight* Plight = FindPlight(Echo.Region);
		// Standing: the village that hears it thinks a little better or worse of the player, with its faction.
		State.Standing.Add(Story.Player, Echo.Region, Plight ? Plight->Faction : NAME_None,
			Story.Standing * Echo.Strength * FMath::Clamp(Rules.Gossip.EchoShare, 0.f, 1.f), Rules.Standing);

		// Memories: a few of its people pick the story up as a rumour, as sure as the strength allows. Gossip within the
		// village spreads it further from there, losing detail as rumour always does.
		if (!Npcs || !Story.Person.IsValid() || Story.FactId <= 0)
		{
			continue;
		}
		TArray<FDANpcId> Living;
		for (const FDANpcRecord& Npc : Npcs->GetSimulation().GetNpcs())
		{
			if (Npc.IsAlive() && Npc.HomeRegion == Echo.Region)
			{
				Living.Add(Npc.Id);
			}
		}
		const int32 Tellers = FMath::Min(MaxRumours, FMath::CeilToInt(Rules.Gossip.StrengthToTellers.Eval(Echo.Strength) * static_cast<float>(Living.Num())));
		const float Confidence = FMath::Clamp(Rules.Gossip.StrengthToConfidence.Eval(Echo.Strength), 0.f, 1.f);
		const FDANpcSocialRules& Social = GetDefault<UDASimulationSettings>()->Social;
		for (int32 Index = 0; Index < Tellers && Index < Living.Num(); ++Index)
		{
			// Spread the tellers through the village rather than the first few homes.
			const int32 Pick = (Index * 7 + static_cast<int32>(Story.FactId % 13)) % Living.Num();
			FDANpcRecord* Listener = Npcs->GetMutableLivingNpc(Living[Pick]);
			if (!Listener)
			{
				continue;
			}
			FDANpcMemory Memory;
			Memory.Fact.FactId = Story.FactId;
			Memory.Fact.Kind = DAPlightFactKind(Story.Deed);
			Memory.Fact.Actor = Story.Person;
			Memory.Fact.Region = Story.OriginRegion;
			Memory.Fact.Location = Story.Origin;
			Memory.Fact.SimTime = Story.StartSimTime;
			Memory.Fact.Severity = 0.5f + 2.5f * Story.Severity;
			Memory.Source = EDAMemorySource::Rumour;
			Memory.Hops = 1 + FMath::RoundToInt((1.f - Echo.Strength) * 3.f);
			Memory.Confidence = Confidence;
			Memory.Salience = FMath::Clamp(Social.Memory.WitnessSalience * Echo.Strength, 0.f, 1.f);
			Memory.LearnedSimTime = NowSimSeconds();
			Memory.NextRetellSimTime = Memory.LearnedSimTime + static_cast<double>(Social.Rumour.RetellCooldownSimHours) * DAVillagePlightPrivate::SecondsPerHour;
			Memory.bKnowsActor = true;
			Memory.bKnowsTarget = false;
			Memory.bKnowsRegion = true;
			Memory.bKnowsLocation = false;
			Memory.bKnowsSeverity = Echo.Strength > 0.5f;
			FDANpcMemoryBank::Remember(Listener->Memories, Memory, Social.Memory);
		}
	}
}

void UDAVillagePlightSubsystem::HandleTrade(FName MarketRegion, const FDAMarketFill& Fill)
{
	const UDANpcSimulationSubsystem* Npcs = UDANpcSimulationSubsystem::Get(this);
	if (!Npcs || Fill.Quantity <= 0 || Fill.UnitPrice <= 0)
	{
		return;
	}
	// The buyer's home, if an NPC bought: that is whose need the sale met.
	FName Region = MarketRegion;
	FDANpcId BuyerNpc;
	if (Fill.Buyer.Kind == EDATraderKind::Npc)
	{
		FString Key = Fill.Buyer.Key.ToString();
		if (Key.RemoveFromStart(TEXT("Npc_")))
		{
			BuyerNpc = FDANpcId(FCString::Atoi64(*Key));
			if (const FDANpcRecord* Npc = Npcs->GetSimulation().FindNpc(BuyerNpc))
			{
				Region = Npc->HomeRegion;
			}
		}
	}
	const FDAVillagePlight* Plight = FindPlight(Region);
	if (!Plight)
	{
		return;
	}
	FDAPlightFairPrice* Fair = State.FairPrices.FindByPredicate([Region, &Fill](const FDAPlightFairPrice& P) { return P.Region == Region && P.ItemId == Fill.ItemId; });
	if (!Plight->bDistressed)
	{
		// Healthy days set what things are worth here: a slow average, so one odd sale doesn't move it.
		if (!Fair)
		{
			Fair = &State.FairPrices.AddDefaulted_GetRef();
			Fair->Region = Region;
			Fair->ItemId = Fill.ItemId;
			Fair->Price = static_cast<double>(Fill.UnitPrice);
		}
		Fair->Price += (static_cast<double>(Fill.UnitPrice) - Fair->Price) * 0.1;
		return;
	}
	// In hard times: a player selling to the village's people what its trouble makes them need, far over what it was worth.
	if (Fill.Seller.Kind != EDATraderKind::Player || !BuyerNpc.IsValid() || !Fair || Fair->Price <= 0.0)
	{
		return;
	}
	const FDAPlightRules& Rules = GetRules();
	EDAPlightCause Cause = EDAPlightCause::Count;
	for (const FDAPlightPleaRecord& Plea : State.Pleas)
	{
		if (Plea.Plea.Region == Region && Plea.Plea.ItemId == Fill.ItemId)
		{
			Cause = Plea.Plea.Cause;
			break;
		}
	}
	if (Cause == EDAPlightCause::Count && Fill.ItemId == VillageFood(Region) && Plight->GetPressure(EDAPlightCause::Famine) >= Rules.Pleas.AskAtPressure)
	{
		Cause = EDAPlightCause::Famine;
	}
	if (Cause == EDAPlightCause::Count)
	{
		return;
	}
	FDAPlightDeedContext Context;
	Context.Deed = EDAPlightDeed::Profiteered;
	Context.Severity = FDAPlightMath::Severity(*Plight, Cause, Rules);
	Context.Markup = static_cast<float>(static_cast<double>(Fill.UnitPrice) / Fair->Price);
	Context.Units = Fill.Quantity;
	const float Delta = FDAPlightMath::DeedStanding(Context, Rules.Standing);
	if (Delta >= -0.25f)
	{
		return;
	}
	// The seller's person for memories, if they are online.
	FDAPersonRef Person;
	if (const AGameStateBase* GameState = GetWorld() ? GetWorld()->GetGameState() : nullptr)
	{
		for (APlayerState* PlayerState : GameState->PlayerArray)
		{
			if (PlayerState && DALivelihoodKeys::PlayerKey(PlayerState) == Fill.Seller.Key)
			{
				Person = UDANpcSimulationSubsystem::Get(this)->GetPlayerPerson(PlayerState);
				break;
			}
		}
	}
	RecordDeed(Fill.Seller.Key, Person, Region, EDAPlightDeed::Profiteered, Delta, Context.Severity, BuyerNpc);
}

// ---- Quest source ----

void FDAPlightQuestSource::ProposeOffers(FName Region, const TSet<FDANpcId>& BusyGivers, int32 Room, double NowSimSeconds, TArray<FDAQuest>& OutOffers)
{
	UDAVillagePlightSubsystem* Self = Owner.Get();
	const FDAVillagePlight* Plight = Self ? Self->FindPlight(Region) : nullptr;
	const UDANpcSimulationSubsystem* Npcs = Self ? UDANpcSimulationSubsystem::Get(Self) : nullptr;
	if (!Plight || !Plight->bDistressed || !Npcs || Room <= 0)
	{
		return;
	}
	const FDAPlightRules& Rules = Self->GetRules();
	int32 Living = 0;
	for (const FDANpcRecord& Npc : Npcs->GetSimulation().GetNpcs())
	{
		Living += Npc.IsAlive() && Npc.HomeRegion == Region ? 1 : 0;
	}
	const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(Self);
	TArray<FDAPlightPlea> Pleas;
	FDAPlightMath::BuildPleas(*Plight, Living, Self->VillageFood(Region), Rules,
		[Catalog](FName ItemId) { return Catalog && Catalog->FindItemDefinition(ItemId) != nullptr; }, Pleas);

	const int64 MaxReward = GetDefault<UDAQuestSettings>()->Rules.MaxRewardCoins;
	TSet<FDANpcId> Busy = BusyGivers;
	Self->Proposed.Reset();
	for (const FDAPlightPlea& Plea : Pleas)
	{
		if (OutOffers.Num() >= Room)
		{
			break;
		}
		// Each part once: skip parts already on the board or in someone's log.
		const bool bOpen = Self->State.Pleas.ContainsByPredicate([&Plea](const FDAPlightPleaRecord& Open)
		{
			return Open.Plea.Region == Plea.Region && Open.Plea.Cause == Plea.Cause && Open.Plea.Part == Plea.Part;
		});
		if (bOpen)
		{
			continue;
		}
		const FDANpcId Giver = Self->PickSpokesperson(Region, Plea.Cause, Busy);
		const FDANpcRecord* GiverRecord = Npcs->GetSimulation().FindNpc(Giver);
		if (!GiverRecord)
		{
			continue;
		}
		Busy.Add(Giver);

		FDAQuest& Quest = OutOffers.AddDefaulted_GetRef();
		Quest.Kind = Plea.bHunt ? EDAQuestKind::Hunt : EDAQuestKind::Deliver;
		Quest.Reason = EDAQuestReason::Plight;
		Quest.Status = EDAQuestStatus::Offered;
		Quest.Giver = Giver;
		Quest.Region = Region;
		if (Plea.bHunt)
		{
			Quest.TargetEnemyIds = Plea.EnemyIds;
			Quest.KillsRequired = Plea.Amount;
		}
		else
		{
			Quest.ItemId = Plea.ItemId;
			Quest.ItemCount = Plea.Amount;
		}
		// What the village can pay: its going rate for the need, never more than the speaker can spare.
		const int64 Asked = Plea.CoinsPerUnit * Plea.Amount;
		const int64 Spare = static_cast<int64>(static_cast<double>(GiverRecord->Coins) * FMath::Clamp(Rules.Pleas.MaxPurseShare, 0.f, 1.f));
		Quest.RewardCoins = FMath::Clamp<int64>(FMath::Min(Asked, Spare), 0, MaxReward);
		Quest.Priority = 10.f + 10.f * Plea.Severity;
		Quest.CreatedSimTime = NowSimSeconds;
		Quest.ExpiresSimTime = NowSimSeconds + static_cast<double>(Plea.DeadlineHours) * DAVillagePlightPrivate::SecondsPerHour;

		FDAPlightPleaRecord& Record = Self->Proposed.AddDefaulted_GetRef();
		Record.Plea = Plea;
		Record.Giver = Giver;
		Record.PostedSimTime = NowSimSeconds;
		Record.ExpiresSimTime = Quest.ExpiresSimTime;
	}
}

void FDAPlightQuestSource::OnOfferPosted(const FDAQuest& Offer)
{
	UDAVillagePlightSubsystem* Self = Owner.Get();
	if (!Self)
	{
		return;
	}
	const int32 Index = Self->Proposed.IndexOfByPredicate([&Offer](const FDAPlightPleaRecord& R) { return R.Giver == Offer.Giver; });
	if (Index == INDEX_NONE)
	{
		return;
	}
	FDAPlightPleaRecord Record = Self->Proposed[Index];
	Self->Proposed.RemoveAt(Index);
	Record.QuestId = Offer.QuestId;
	Self->State.Pleas.Add(MoveTemp(Record));
}

bool FDAPlightQuestSource::IsStillNeeded(const FDAQuest& Quest, double NowSimSeconds) const
{
	UDAVillagePlightSubsystem* Self = Owner.Get();
	const FDAPlightPleaRecord* Record = Self ? Self->FindPlea(Quest.QuestId) : nullptr;
	if (!Record || NowSimSeconds > Record->ExpiresSimTime)
	{
		return false;
	}
	// Taken pleas stay until their time is up: help that is on its way is still help.
	if (Quest.Status != EDAQuestStatus::Offered)
	{
		return true;
	}
	const FDAVillagePlight* Plight = Self->FindPlight(Record->Plea.Region);
	return Plight && Plight->bDistressed && Plight->GetPressure(Record->Plea.Cause) >= 0.6f * Self->GetRules().Pleas.AskAtPressure;
}

EDAQuestResult FDAPlightQuestSource::CanAccept(const ADAPlayerState& Player, const FDAQuest& Quest) const
{
	UDAVillagePlightSubsystem* Self = Owner.Get();
	const FDAPlightPleaRecord* Record = Self ? Self->FindPlea(Quest.QuestId) : nullptr;
	if (!Record)
	{
		return EDAQuestResult::UnknownQuest;
	}
	const EDAPlightWelcome Welcome = Self->GetWelcome(&Player, Record->Plea.Region);
	if (Welcome == EDAPlightWelcome::Shunned || (Record->Plea.bTrustedOnly && Welcome != EDAPlightWelcome::Trusted))
	{
		return EDAQuestResult::NotTrusted;
	}
	return EDAQuestResult::Ok;
}

void FDAPlightQuestSource::OnQuestAccepted(ADAPlayerState& Player, const FDAQuest& Quest)
{
	UDAVillagePlightSubsystem* Self = Owner.Get();
	if (FDAPlightPleaRecord* Record = Self ? Self->FindPlea(Quest.QuestId) : nullptr)
	{
		Record->TakenBy.AddUnique(DALivelihoodKeys::PlayerKey(&Player));
	}
}

void FDAPlightQuestSource::OnQuestEnded(ADAPlayerState* Player, const FDAQuest& Quest, EDAQuestEnd How, double NowSimSeconds)
{
	using namespace DAVillagePlightPrivate;
	UDAVillagePlightSubsystem* Self = Owner.Get();
	FDAPlightPleaRecord* Record = Self ? Self->FindPlea(Quest.QuestId) : nullptr;
	if (!Record)
	{
		return;
	}
	const FDAPlightRules& Rules = Self->GetRules();
	const FName Key = DALivelihoodKeys::PlayerKey(Player);
	UDANpcSimulationSubsystem* Npcs = UDANpcSimulationSubsystem::Get(Self);
	const FDAPersonRef Person = Player && Npcs ? Npcs->GetPlayerPerson(Player) : FDAPersonRef();
	const FDAPlightPlea Plea = Record->Plea;
	const FDANpcId Giver = Record->Giver;
	const double Window = FMath::Max(1.0, Record->ExpiresSimTime - Record->PostedSimTime);
	Record->TakenBy.Remove(Key);

	if (How == EDAQuestEnd::TurnedIn && !Key.IsNone())
	{
		FDAVillagePlight* Plight = Self->FindPlight(Plea.Region);
		const float Share = static_cast<float>(Plea.Amount) / static_cast<float>(FMath::Max(1, Plea.TotalNeed));
		if (Plight)
		{
			FDAPlightMath::ApplyRelief(*Plight, Plea.Cause, Share, Rules);
		}
		// Remedies are given, salt laid, timber built in: what was brought is used up here.
		if (!Plea.bHunt && UsesUpDelivery(Plea.Cause) && Npcs)
		{
			if (FDAInventory* Bag = Npcs->GetMutableNpcInventory(Giver))
			{
				Bag->RemoveItem(Plea.ItemId, FMath::Min(Plea.Amount, Bag->CountItem(Plea.ItemId)));
			}
		}
		// What it was worth, for "did they help or did they sell".
		double Worth = 0.0;
		if (Plea.bHunt)
		{
			Worth = static_cast<double>(Plea.Amount) * FMath::Max(1.f, Rules.Pleas.SeverityToCoinsPerUnit.Eval(1.f));
		}
		else if (const FDAPlightFairPrice* Fair = Self->State.FairPrices.FindByPredicate([&Plea](const FDAPlightFairPrice& P) { return P.Region == Plea.Region && P.ItemId == Plea.ItemId; }))
		{
			Worth = Fair->Price * Plea.Amount;
		}
		FDAPlightDeedContext Context;
		Context.Deed = Share >= Rules.Standing.RelievedAtShare ? EDAPlightDeed::Relieved : EDAPlightDeed::PartlyRelieved;
		Context.Severity = Plea.Severity;
		Context.ShareMet = Share;
		Context.TimeLeftShare = static_cast<float>(FMath::Clamp((Record->ExpiresSimTime - NowSimSeconds) / Window, 0.0, 1.0));
		Context.PayRatio = Worth > 0.0 ? static_cast<float>(static_cast<double>(Quest.RewardCoins) / Worth) : (Quest.RewardCoins > 0 ? 1.f : 0.f);
		Context.PriorHelps = Self->State.Standing.GetHelps(Key, Plea.Region);
		const float Delta = FDAPlightMath::DeedStanding(Context, Rules.Standing);
		Self->RecordDeed(Key, Person, Plea.Region, Context.Deed, Delta, Plea.Severity, Giver);
		Self->State.Standing.NoteHelp(Key, Plea.Region);
		for (FDAPlightPresence& Entry : Self->State.Presence)
		{
			if (Entry.Region == Plea.Region && Entry.Player == Key)
			{
				Entry.bHelped = true;
			}
		}
		if (!Self->State.Presence.ContainsByPredicate([&Plea, Key](const FDAPlightPresence& P) { return P.Region == Plea.Region && P.Player == Key; }))
		{
			FDAPlightPresence& Added = Self->State.Presence.AddDefaulted_GetRef();
			Added.Region = Plea.Region;
			Added.Player = Key;
			Added.Person = Person;
			Added.bHelped = true;
		}
	}
	else if ((How == EDAQuestEnd::Abandoned || How == EDAQuestEnd::Expired) && !Key.IsNone())
	{
		FDAPlightDeedContext Context;
		Context.Deed = EDAPlightDeed::Abandoned;
		Context.Severity = Plea.Severity;
		Self->RecordDeed(Key, Person, Plea.Region, EDAPlightDeed::Abandoned, FDAPlightMath::DeedStanding(Context, Rules.Standing), Plea.Severity, Giver);
	}

	// A delivery is one part, done or dropped either way: let the village ask for it again if it still needs it.
	if (Quest.Kind != EDAQuestKind::Hunt)
	{
		Self->State.Pleas.RemoveAll([&Quest](const FDAPlightPleaRecord& R) { return R.QuestId == Quest.QuestId; });
	}
}

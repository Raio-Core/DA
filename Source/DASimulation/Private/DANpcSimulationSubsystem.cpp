// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DANpcSimulationSubsystem.h"
#include "DANpcArchetypePresets.h"
#include "DANpcArchetype.h"
#include "DANpcPersistence.h"
#include "DANpcSharing.h"
#include "DANpcTrader.h"
#include "DANpcNaming.h"
#include "DASimulation.h"
#include "DASimulationSettings.h"
#include "Engine/AssetManager.h"
#include "Engine/Engine.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "GameFramework/PlayerState.h"
#include "DAAttributeSet.h"
#include "DAPlayerState.h"
#include "Economy/DAWalletComponent.h"
#include "GameFramework/Pawn.h"
#include "Infamy/DAInfamySubsystem.h"
#include "World/DAWorldEnvironment.h"
#include "SimulationNpc/DANpcGreeting.h"
#include "Skills/DASkillPresets.h"
#include "Skills/DASkillLogic.h"
#include "Skills/DASkillComponent.h"
#include "Items/DAWeaponTypes.h"
#include "Items/DAItemDefinition.h"
#include "Items/DAInventoryComponent.h"
#include "Items/DAEquipmentComponent.h"
#include "SimulationNpc/DASimulationNpc.h"
#include "Zones/DAZoneRiskSubsystem.h"
#include "Market/DAMarketComponent.h"
#include "Market/DAMarketSubsystem.h"
#include "Persistence/DAPersistenceSubsystem.h"
#include "UObject/Class.h"
#include "World/DAWorldEnvironmentSettings.h"

namespace DANpcSimulationSubsystemPrivate
{
	/** Serves the subsystem's loaded archetypes to the simulation core. */
	class FSubsystemArchetypes final : public FDANpcArchetypeSource
	{
	public:
		explicit FSubsystemArchetypes(const UDANpcSimulationSubsystem& InOwner) : Owner(InOwner) {}

		virtual const UDANpcArchetype* FindArchetype(FName ArchetypeId) const override
		{
			return Owner.FindArchetype(ArchetypeId);
		}

	private:
		const UDANpcSimulationSubsystem& Owner;
	};
	/** Trades one region through UDAMarketSubsystem, so each fill fires the events players' market components listen to. */
	class FWorldMarketPort final : public IDANpcMarketPort
	{
	public:
		FWorldMarketPort(UDAMarketSubsystem& InMarkets, FName InRegion) : Markets(InMarkets), Region(InRegion) {}

		virtual FDAMarketItemSummary GetItemSummary(FName ItemId) const override
		{
			const FDARegionalMarket* Market = Markets.FindMarket(Region);
			return Market ? Market->GetItemSummary(ItemId, 1) : FDAMarketItemSummary();
		}
		virtual TArray<FDAMarketOrder> GetOrdersOf(const FDATraderId& Trader) const override
		{
			const FDARegionalMarket* Market = Markets.FindMarket(Region);
			return Market ? Market->GetOrdersOf(Trader) : TArray<FDAMarketOrder>();
		}
		virtual EDAMarketResult CancelOrder(const FDATraderId& Trader, int64 OrderId) override { return Markets.CancelOrder(Region, Trader, OrderId); }
		virtual FDAMarketCollectResult Collect(FDAMarketAccount& Account) override { return Markets.Collect(Region, Account); }
		virtual FDAMarketPlaceResult PlaceOrder(FDAMarketAccount& Account, const FDAMarketOrderRequest& Request) override { return Markets.PlaceOrder(Region, Account, Request); }
		virtual int64 GetMaxUnitPrice() const override
		{
			const FDARegionalMarket* Market = Markets.FindMarket(Region);
			return Market ? Market->GetMaxUnitPrice() : 0;
		}
		virtual int32 GetMaxOrderQuantity() const override
		{
			const FDARegionalMarket* Market = Markets.FindMarket(Region);
			return Market ? Market->GetMaxOrderQuantity() : 0;
		}

	private:
		UDAMarketSubsystem& Markets;
		FName Region;
	};
}

UDANpcSimulationSubsystem* UDANpcSimulationSubsystem::Get(const UObject* WorldContextObject)
{
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	return World ? World->GetSubsystem<UDANpcSimulationSubsystem>() : nullptr;
}

bool UDANpcSimulationSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	if (!Super::ShouldCreateSubsystem(Outer))
	{
		return false;
	}
	// Game worlds only (PIE, standalone, server). Net mode is not known yet; OnWorldBeginPlay checks authority.
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld();
}

void UDANpcSimulationSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	const UDASimulationSettings* Settings = GetDefault<UDASimulationSettings>();
	Clock.Configure(Settings->TimeRatio, Settings->StepSimSeconds, Settings->MaxStepsPerFrame);
	SocialRules = Settings->Social;
	bNpcTrading = Settings->bNpcTradingEnabled;
	bNpcFoodSharing = Settings->bNpcFoodSharing;
	NpcMarketLimits = Settings->NpcMarketLimits;
	JusticeRules = Settings->Justice;
	WorldSeed = static_cast<uint64>(Settings->WorldSeed);
	// World content names all ten factions; Project Settings can still replace any one of them.
	NamingOverrides = FDANpcNaming::MergeProfiles(FDANpcNaming::LoadDataProfiles(), Settings->NamingProfiles);
}

void UDANpcSimulationSubsystem::Deinitialize()
{
	if (bRunning)
	{
		if (UDAInfamySubsystem* Infamy = UDAInfamySubsystem::Get(this))
		{
			Infamy->SetCrimeWitnessProviders(nullptr, nullptr);
			Infamy->SetPrisonSceneProvider(nullptr);
			Infamy->OnSentenceStartedNative.Remove(SentenceStartedHandle);
		}
	}
	UDAAttributeSet::OnAnyDamageTakenNative.Remove(DamageHandle);
	bRunning = false;
	PendingEvents.Reset();
	Archetypes.Reset();
	RegionTrade.Reset();
	Super::Deinitialize();
}

void UDANpcSimulationSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	if (InWorld.GetNetMode() == NM_Client)
	{
		return; // Clients never simulate. They will see NPCs only through replicated proxy actors, later.
	}
	if (!GetDefault<UDASimulationSettings>()->bSimulationEnabled)
	{
		UE_LOG(LogDASimulation, Log, TEXT("NPC simulation is turned off in Project Settings."));
		return;
	}

	LoadArchetypes();
	// Saved with the world checkpoint, in the same file as the markets that hold NPC orders.
	if (UDAPersistenceSubsystem* Persistence = UDAPersistenceSubsystem::GetServer(this))
	{
		TWeakObjectPtr<UDANpcSimulationSubsystem> WeakThis(this);
		Persistence->RegisterWorldSection(DANpcPersistence::SectionId, DANpcPersistence::SectionVersion,
			[WeakThis](TArray<uint8>& OutData)
			{
				const UDANpcSimulationSubsystem* Self = WeakThis.Get();
				return Self && Self->ExportSaved(OutData);
			},
			[WeakThis](uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError)
			{
				UDANpcSimulationSubsystem* Self = WeakThis.Get();
				return Self && Self->ImportSaved(SavedVersion, Data, OutError);
			});
	}
	else if (bNpcTrading)
	{
		UE_LOG(LogDASimulation, Warning, TEXT("NPC trading is on but saving is not running: NPC orders would be lost on restart."));
	}
	// Which person number each player is to NPC memory. Saved beside the NPC records, so a grudge outlives a restart.
	if (UDAPersistenceSubsystem* Persistence = UDAPersistenceSubsystem::GetServer(this))
	{
		TWeakObjectPtr<UDANpcSimulationSubsystem> WeakThis(this);
		Persistence->RegisterWorldSection(DAPlayerPersonPersistence::SectionId, DAPlayerPersonPersistence::SectionVersion,
			[WeakThis](TArray<uint8>& OutData)
			{
				const UDANpcSimulationSubsystem* Self = WeakThis.Get();
				if (!Self)
				{
					return false;
				}
				DAPlayerPersonPersistence::Write(Self->PlayerPersons, OutData);
				return true;
			},
			[WeakThis](uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError)
			{
				UDANpcSimulationSubsystem* Self = WeakThis.Get();
				FDAPlayerPersonRegistry Loaded;
				if (!Self || !DAPlayerPersonPersistence::Read(SavedVersion, Data, Loaded, OutError))
				{
					return false;
				}
				// Anyone given a number before the save arrived keeps a fresh one after the saved range.
				int64 Next = Loaded.GetNextId();
				TMap<FName, int64> Merged = Loaded.GetAll();
				for (const TPair<FName, int64>& Pair : Self->PlayerPersons.GetAll())
				{
					if (!Merged.Contains(Pair.Key))
					{
						Merged.Add(Pair.Key, Next++);
					}
				}
				Self->PlayerPersons.Reset(MoveTemp(Merged), Next);
				return true;
			});
	}

	bRunning = true;
	InstallCrimeWitnesses();
	if (UDAInfamySubsystem* Infamy = UDAInfamySubsystem::Get(this))
	{
		SentenceStartedHandle = Infamy->OnSentenceStartedNative.AddUObject(this, &UDANpcSimulationSubsystem::HandleSentenceStarted);
	}
	DamageHandle = UDAAttributeSet::OnAnyDamageTakenNative.AddUObject(this, &UDANpcSimulationSubsystem::HandleDamageTaken);
	UE_LOG(LogDASimulation, Log, TEXT("NPC simulation running: %d archetypes, ratio %.2f, step %.0f sim s."),
		Archetypes.Num(), Clock.GetTimeRatio(), Clock.GetStepSimSeconds());
}

void UDANpcSimulationSubsystem::LoadArchetypes()
{
	Archetypes.Reset();
	if (!UAssetManager::IsInitialized())
	{
		UE_LOG(LogDASimulation, Error, TEXT("NPC simulation: Asset Manager is not initialized; code preset archetypes only."));
		AddPresetArchetypes();
		return;
	}

	UAssetManager& AssetManager = UAssetManager::Get();
	TArray<FPrimaryAssetId> Ids;
	AssetManager.GetPrimaryAssetIdList(UDANpcArchetype::ArchetypeAssetType, Ids);
	if (Ids.IsEmpty())
	{
		AddPresetArchetypes();
		return;
	}

	// Synchronous on purpose, like the item catalog: archetypes are small and the first step needs them.
	const TSharedPtr<FStreamableHandle> Handle = AssetManager.LoadPrimaryAssets(Ids);
	if (Handle.IsValid())
	{
		Handle->WaitUntilComplete();
	}
	for (const FPrimaryAssetId& Id : Ids)
	{
		if (UDANpcArchetype* Archetype = Cast<UDANpcArchetype>(AssetManager.GetPrimaryAssetObject(Id)))
		{
			Archetypes.Add(Id.PrimaryAssetName, Archetype);
		}
		else
		{
			UE_LOG(LogDASimulation, Warning, TEXT("NPC simulation: %s did not load."), *Id.ToString());
		}
	}
	AddPresetArchetypes();
}

void UDANpcSimulationSubsystem::AddPresetArchetypes()
{
	// Real assets win: a preset only fills an ID no asset claimed.
	int32 Added = 0;
	for (const FName Id : DANpcArchetypePresets::GetIds())
	{
		if (!Archetypes.Contains(Id))
		{
			if (UDANpcArchetype* Preset = DANpcArchetypePresets::Create(Id, this))
			{
				Archetypes.Add(Id, Preset);
				++Added;
			}
		}
	}
	UE_LOG(LogDASimulation, Log, TEXT("NPC simulation: %d archetype(s) loaded, %d from code presets."), Archetypes.Num(), Added);
}

bool UDANpcSimulationSubsystem::IsTickable() const
{
	return bRunning;
}

TStatId UDANpcSimulationSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UDANpcSimulationSubsystem, STATGROUP_Tickables);
}

void UDANpcSimulationSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!bRunning)
	{
		return;
	}

	const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this);
	if (!Catalog)
	{
		return;
	}

	const int32 Steps = Clock.Advance(DeltaTime);
	if (Steps <= 0)
	{
		return;
	}

	const DANpcSimulationSubsystemPrivate::FSubsystemArchetypes ArchetypeSource(*this);
	const FDANpcSimContext Context = MakeContext(*Catalog, ArchetypeSource);
	for (int32 Step = 0; Step < Steps; ++Step)
	{
		const int32 FirstEvent = PendingEvents.Num();
		Simulation.Step(Context, Clock.GetStepSimSeconds(), &PendingEvents);
		// Deaths become memories in the same step; gossip runs on its own, slower clock.
		Social.HandleEvents(Simulation, SocialRules, PendingEvents, FirstEvent);
		Social.Advance(Simulation, SocialRules, Clock.GetStepSimSeconds());
	}
	// Once per frame is often enough: a hungry NPC has hours before its hunger runs out.
	if (bNpcFoodSharing)
	{
		FDANpcSharing::ShareFood(*Catalog, ArchetypeSource, Simulation);
	}

	if (bNpcTrading)
	{
		RunMarketVisits(*Catalog, ArchetypeSource);
	}

	if (OnNpcEvent.IsBound())
	{
		// Copy first: a listener may call back into the subsystem.
		const TArray<FDANpcEvent> Events = MoveTemp(PendingEvents);
		PendingEvents.Reset();
		for (const FDANpcEvent& Event : Events)
		{
			OnNpcEvent.Broadcast(Event);
		}
	}
	PendingEvents.Reset();
}

FDANpcId UDANpcSimulationSubsystem::AddNpc(const FDANpcSpawnParams& Params)
{
	const UDAItemCatalogSubsystem* Catalog = bRunning ? UDAItemCatalogSubsystem::Get(this) : nullptr;
	if (!Catalog)
	{
		return FDANpcId();
	}
	const DANpcSimulationSubsystemPrivate::FSubsystemArchetypes ArchetypeSource(*this);
	return Simulation.AddNpc(MakeContext(*Catalog, ArchetypeSource), Params);
}

void UDANpcSimulationSubsystem::SetWorldClockOffset(double OffsetSeconds)
{
	if (!FMath::IsFinite(OffsetSeconds))
	{
		return;
	}
	const double Jump = FMath::Abs(OffsetSeconds - WorldClockOffsetSeconds);
	WorldClockOffsetSeconds = OffsetSeconds;
	if (bRunning && Jump > Clock.GetStepSimSeconds())
	{
		// The hour jumped: whoever is mid-shift looks at the new hour on the next step (home at night, out by day).
		const int32 Ended = Simulation.EndShiftWork(&PendingEvents);
		UE_LOG(LogDASimulation, Log, TEXT("NPC simulation: world clock jumped %.0f s; %d NPCs stopped shift work to look at the new hour."), Jump, Ended);
	}
}

FDANpcSimContext UDANpcSimulationSubsystem::MakeContext(const FDAItemCatalog& Catalog, const FDANpcArchetypeSource& ArchetypeSource) const
{
	FDANpcSimContext Context(Catalog, ArchetypeSource, Clock.GetTimeRatio());
	Context.WorldSeed = WorldSeed;
	Context.NamingOverrides = &NamingOverrides;
	// The world clock's hour, not the simulation's own: one clock for the sun and the NPCs' day.
	Context.CalendarOffsetSeconds = GetDefault<UDAWorldEnvironmentSettings>()->Time.ToCalendarSeconds(0.0) + WorldClockOffsetSeconds;
	return Context;
}

FText UDANpcSimulationSubsystem::GetNpcTitle(FDANpcId Id) const
{
	const FDANpcRecord* Npc = bRunning ? Simulation.FindNpc(Id) : nullptr;
	if (!Npc)
	{
		return FText::GetEmpty();
	}
	return FText::FromString(FDANpcNaming::MakeTitle(*Npc, FindArchetype(Npc->ArchetypeId), FDANpcNaming::FindProfile(&NamingOverrides, Npc->FactionId)));
}

bool UDANpcSimulationSubsystem::KillNpc(FDANpcId Id, EDANpcDeathCause Cause)
{
	return KillNpcInternal(Id, Cause, FDAPersonRef(), nullptr);
}

bool UDANpcSimulationSubsystem::KillNpcBy(FDANpcId Id, const FDAPersonRef& Killer, const FVector& Location, EDANpcDeathCause Cause)
{
	return KillNpcInternal(Id, Cause, Killer, &Location);
}

bool UDANpcSimulationSubsystem::KillNpcInternal(FDANpcId Id, EDANpcDeathCause Cause, const FDAPersonRef& Killer, const FVector* Location)
{
	if (!bRunning)
	{
		return false;
	}
	TArray<FDANpcEvent> Events;
	const bool bKilled = Simulation.KillNpc(Id, Cause, &Events, Killer, Location);
	Social.HandleEvents(Simulation, SocialRules, Events);
	for (const FDANpcEvent& Event : Events)
	{
		OnNpcEvent.Broadcast(Event);
	}
	return bKilled;
}

int64 UDANpcSimulationSubsystem::ReportIncident(const FDANpcFact& InFact)
{
	if (!bRunning)
	{
		return 0;
	}
	FDANpcFact Fact = InFact;
	if (Fact.SimTime <= 0.0)
	{
		Fact.SimTime = Simulation.GetSimTimeSeconds();
	}
	return Social.ReportIncident(Simulation, SocialRules, Fact);
}

FDAPersonBeliefs UDANpcSimulationSubsystem::GetBeliefsAbout(FName Region, const FDAPersonRef& Person, EDABeliefRole Role, float MinConfidence) const
{
	FDAPersonBeliefs Beliefs;
	if (bRunning)
	{
		FDANpcSocialSystem::QueryBeliefs(Simulation, Region, Person, Role, MinConfidence, Beliefs);
	}
	return Beliefs;
}

bool UDANpcSimulationSubsystem::LinkParentChild(FDANpcId Parent, FDANpcId Child)
{
	return bRunning && Simulation.LinkParentChild(Parent, Child);
}

bool UDANpcSimulationSubsystem::LinkSpouses(FDANpcId A, FDANpcId B)
{
	return bRunning && Simulation.LinkSpouses(A, B);
}

bool UDANpcSimulationSubsystem::LinkSiblings(FDANpcId A, FDANpcId B)
{
	return bRunning && Simulation.LinkSiblings(A, B);
}

EDAKinship UDANpcSimulationSubsystem::GetKinship(FDANpcId Id, FDANpcId Other) const
{
	return bRunning ? Simulation.GetKinship(Id, Other) : EDAKinship::None;
}

TArray<FDANpcId> UDANpcSimulationSubsystem::GetRelatives(FDANpcId Id) const
{
	TArray<FDANpcId> Ids;
	if (bRunning)
	{
		Simulation.GatherRelatives(Id, Ids);
	}
	return Ids;
}

void UDANpcSimulationSubsystem::RunGossipTickNow()
{
	if (bRunning)
	{
		Social.RunGossipTick(Simulation, SocialRules, 0.0);
	}
}

bool UDANpcSimulationSubsystem::GetNpc(FDANpcId Id, FDANpcRecord& OutRecord) const
{
	const FDANpcRecord* Record = bRunning ? Simulation.FindNpc(Id) : nullptr;
	if (!Record)
	{
		return false;
	}
	OutRecord = *Record;
	return true;
}

TArray<FDANpcId> UDANpcSimulationSubsystem::GetAliveNpcsNear(FVector Origin, float Radius) const
{
	TArray<FDANpcId> Ids;
	if (bRunning)
	{
		Simulation.GatherAliveNpcsNear(Origin, Radius, Ids);
	}
	return Ids;
}

const UDANpcArchetype* UDANpcSimulationSubsystem::FindArchetype(FName ArchetypeId) const
{
	const TObjectPtr<UDANpcArchetype>* Found = Archetypes.Find(ArchetypeId);
	return Found ? Found->Get() : nullptr;
}

FDAInventory* UDANpcSimulationSubsystem::GetMutableNpcInventory(FDANpcId Id)
{
	return bRunning ? Simulation.GetMutableInventory(Id) : nullptr;
}

FDANpcRecord* UDANpcSimulationSubsystem::GetMutableLivingNpc(FDANpcId Id)
{
	return bRunning ? Simulation.GetMutableLivingNpc(Id) : nullptr;
}

// ---- Debug console commands (not in shipping builds) ----

#if !UE_BUILD_SHIPPING
namespace DANpcSimulationSubsystemPrivate
{
	/** The running (server) simulation: the command's world first, else any running one (PIE clients type into their own world). */
	UDANpcSimulationSubsystem* FindRunningSimulation(UWorld* World)
	{
		if (UDANpcSimulationSubsystem* Sim = World ? World->GetSubsystem<UDANpcSimulationSubsystem>() : nullptr; Sim && Sim->IsSimulationRunning())
		{
			return Sim;
		}
		if (GEngine)
		{
			for (const FWorldContext& Context : GEngine->GetWorldContexts())
			{
				UWorld* Candidate = Context.World();
				UDANpcSimulationSubsystem* Sim = Candidate ? Candidate->GetSubsystem<UDANpcSimulationSubsystem>() : nullptr;
				if (Sim && Sim->IsSimulationRunning())
				{
					return Sim;
				}
			}
		}
		UE_LOG(LogDASimulation, Warning, TEXT("No running NPC simulation (start PIE as a listen or dedicated server, or standalone)."));
		return nullptr;
	}

	void DumpNpcs(const TArray<FString>& Args, UWorld* World)
	{
		const UDANpcSimulationSubsystem* Sim = FindRunningSimulation(World);
		if (!Sim)
		{
			return;
		}
		UE_LOG(LogDASimulation, Display, TEXT("Sim time %.0f s, %d NPCs (%d alive)."), Sim->GetSimTimeSeconds(), Sim->NumNpcs(), Sim->NumAliveNpcs());
		for (const FDANpcRecord& Npc : Sim->GetSimulation().GetNpcs())
		{
			UE_LOG(LogDASimulation, Display, TEXT("  #%lld %s [%s] %s  hunger %.2f rest %.2f safety %.2f  %s %s"),
				Npc.Id.Value, *Npc.DisplayName, *Npc.ArchetypeId.ToString(), Npc.bAlive ? TEXT("alive") : TEXT("DEAD"),
				Npc.Needs.Hunger, Npc.Needs.Rest, Npc.Needs.Safety,
				*UEnum::GetValueAsString(Npc.Action), *Npc.CurrentRecipeId.ToString());
			for (const FDAInventorySlot& Slot : Npc.Inventory.Slots)
			{
				if (!Slot.IsEmpty())
				{
					UE_LOG(LogDASimulation, Display, TEXT("      %d x %s"), Slot.Count, *Slot.ItemId.ToString());
				}
			}
		}
	}

	void AddNpcs(const TArray<FString>& Args, UWorld* World)
	{
		UDANpcSimulationSubsystem* Sim = FindRunningSimulation(World);
		if (!Sim || Args.IsEmpty())
		{
			UE_LOG(LogDASimulation, Display, TEXT("Usage: DA.Sim.AddNpc <ArchetypeAssetName> [Count]"));
			return;
		}
		const int32 Count = Args.Num() > 1 ? FMath::Clamp(FCString::Atoi(*Args[1]), 1, 1000) : 1;
		FDANpcSpawnParams Params;
		Params.ArchetypeId = FName(*Args[0]);
		for (int32 Index = 0; Index < Count; ++Index)
		{
			Params.DisplayName = FString::Printf(TEXT("%s %d"), *Args[0], Index + 1);
			const FDANpcId Id = Sim->AddNpc(Params);
			UE_LOG(LogDASimulation, Display, TEXT("AddNpc %s -> %lld"), *Args[0], Id.Value);
		}
	}

	void KillNpcCommand(const TArray<FString>& Args, UWorld* World)
	{
		UDANpcSimulationSubsystem* Sim = FindRunningSimulation(World);
		if (!Sim || Args.IsEmpty())
		{
			UE_LOG(LogDASimulation, Display, TEXT("Usage: DA.Sim.Kill <NpcId> [KillerPlayerId]"));
			return;
		}
		const FDANpcId Id(FCString::Atoi64(*Args[0]));
		bool bKilled = false;
		FDANpcRecord Record;
		if (Args.Num() > 1 && Sim->GetNpc(Id, Record))
		{
			bKilled = Sim->KillNpcBy(Id, FDAPersonRef::FromPlayer(FCString::Atoi64(*Args[1])), Record.HomeLocation);
		}
		else
		{
			bKilled = Sim->KillNpc(Id);
		}
		UE_LOG(LogDASimulation, Display, TEXT("Kill %lld -> %s"), Id.Value, bKilled ? TEXT("dead") : TEXT("refused"));
	}

	FString DescribePerson(const FDAPersonRef& Person, bool bKnown)
	{
		if (!bKnown || !Person.IsValid())
		{
			return TEXT("someone");
		}
		return FString::Printf(TEXT("%s %lld"), Person.IsNpc() ? TEXT("npc") : TEXT("player"), Person.Id);
	}

	void DumpMemories(const TArray<FString>& Args, UWorld* World)
	{
		const UDANpcSimulationSubsystem* Sim = FindRunningSimulation(World);
		FDANpcRecord Record;
		if (!Sim || Args.IsEmpty() || !Sim->GetNpc(FDANpcId(FCString::Atoi64(*Args[0])), Record))
		{
			UE_LOG(LogDASimulation, Display, TEXT("Usage: DA.Sim.Memories <NpcId>"));
			return;
		}
		TArray<FString> Family;
		for (const FDANpcId Relative : Sim->GetRelatives(Record.Id))
		{
			Family.Add(FString::Printf(TEXT("%lld:%s"), Relative.Value, *UEnum::GetDisplayValueAsText(Sim->GetKinship(Record.Id, Relative)).ToString()));
		}
		UE_LOG(LogDASimulation, Display, TEXT("#%lld %s (%s): family [%s], %d memories"), Record.Id.Value, *Record.DisplayName,
			Record.bAlive ? TEXT("alive") : TEXT("DEAD"), *FString::Join(Family, TEXT(", ")), Record.Memories.Num());
		for (const FDANpcMemory& Memory : Record.Memories)
		{
			UE_LOG(LogDASimulation, Display, TEXT("  fact %lld %s: %s -> %s in %s  sev %.2f  %s hops %d  conf %.2f sal %.2f%s"),
				Memory.Fact.FactId, *UEnum::GetDisplayValueAsText(Memory.Fact.Kind).ToString(),
				*DescribePerson(Memory.Fact.Actor, Memory.bKnowsActor), *DescribePerson(Memory.Fact.Target, Memory.bKnowsTarget),
				Memory.bKnowsRegion ? *Memory.Fact.Region.ToString() : TEXT("?"), Memory.Fact.Severity,
				*UEnum::GetDisplayValueAsText(Memory.Source).ToString(), Memory.Hops, Memory.Confidence, Memory.Salience,
				Memory.bDistorted ? TEXT("  [distorted]") : TEXT(""));
		}
	}

	void DumpBeliefs(const TArray<FString>& Args, UWorld* World)
	{
		const UDANpcSimulationSubsystem* Sim = FindRunningSimulation(World);
		if (!Sim || Args.Num() < 2)
		{
			UE_LOG(LogDASimulation, Display, TEXT("Usage: DA.Sim.Beliefs <Region> <PlayerId>"));
			return;
		}
		const FDAPersonBeliefs Beliefs = Sim->GetBeliefsAbout(FName(*Args[0]), FDAPersonRef::FromPlayer(FCString::Atoi64(*Args[1])));
		UE_LOG(LogDASimulation, Display, TEXT("%s: %d of %d living NPCs believe something about player %s."),
			*Args[0], Beliefs.Believers, Beliefs.LivingNpcs, *Args[1]);
		for (const FDABelievedFact& Fact : Beliefs.Facts)
		{
			UE_LOG(LogDASimulation, Display, TEXT("  fact %lld %s: %d believers (%d first-hand), conf mean %.2f max %.2f, severity %.2f"),
				Fact.FactId, *UEnum::GetDisplayValueAsText(Fact.Kind).ToString(), Fact.Believers, Fact.FirstHandBelievers,
				Fact.MeanConfidence, Fact.MaxConfidence, Fact.MeanSeverity);
		}
	}

	void GossipNow(const TArray<FString>& Args, UWorld* World)
	{
		if (UDANpcSimulationSubsystem* Sim = FindRunningSimulation(World))
		{
			Sim->RunGossipTickNow();
			const FDASocialTickStats& Stats = Sim->GetSocial().GetLastTickStats();
			UE_LOG(LogDASimulation, Display, TEXT("Gossip: %d conversations, %d stories, %d learned, %d reinforced, %d evicted, %d forgotten."),
				Stats.Conversations, Stats.StoriesTold, Stats.Learned, Stats.Reinforced, Stats.Evicted, Stats.Forgotten);
		}
	}

	FAutoConsoleCommandWithWorldAndArgs DumpCommand(
		TEXT("DA.Sim.Dump"), TEXT("Logs every simulated NPC: needs, action and inventory."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&DumpNpcs), ECVF_Cheat);

	FAutoConsoleCommandWithWorldAndArgs AddCommand(
		TEXT("DA.Sim.AddNpc"), TEXT("DA.Sim.AddNpc <ArchetypeAssetName> [Count]: adds NPCs to the server simulation."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&AddNpcs), ECVF_Cheat);

	FAutoConsoleCommandWithWorldAndArgs KillCommand(
		TEXT("DA.Sim.Kill"), TEXT("DA.Sim.Kill <NpcId> [KillerPlayerId]: kills a simulated NPC permanently, optionally by a player, seen by neighbours."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&KillNpcCommand), ECVF_Cheat);

	FAutoConsoleCommandWithWorldAndArgs MemoriesCommand(
		TEXT("DA.Sim.Memories"), TEXT("DA.Sim.Memories <NpcId>: logs an NPC's family and memories."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&DumpMemories), ECVF_Cheat);

	FAutoConsoleCommandWithWorldAndArgs BeliefsCommand(
		TEXT("DA.Sim.Beliefs"), TEXT("DA.Sim.Beliefs <Region> <PlayerId>: what a region's NPCs believe a player did."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&DumpBeliefs), ECVF_Cheat);

	FAutoConsoleCommandWithWorldAndArgs GossipCommand(
		TEXT("DA.Sim.Gossip"), TEXT("DA.Sim.Gossip: runs one gossip tick now and logs what happened."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&GossipNow), ECVF_Cheat);
}
#endif

void UDANpcSimulationSubsystem::RunMarketVisits(const FDAItemCatalog& Catalog, const FDANpcArchetypeSource& ArchetypeSource)
{
	UDAMarketSubsystem* Markets = UDAMarketSubsystem::GetServer(this);
	if (!Markets)
	{
		return;
	}
	const double Now = Simulation.GetSimTimeSeconds();
	// Index loop in ID order: a visit changes records but never adds or removes them.
	for (int32 Index = 0; Index < Simulation.GetNpcs().Num(); ++Index)
	{
		const FDANpcId Id = Simulation.GetNpcs()[Index].Id;
		FDANpcRecord* Npc = Simulation.GetMutableLivingNpc(Id);
		if (!Npc || Npc->NextTradeSimTime > Now)
		{
			continue;
		}
		const UDANpcArchetype* Archetype = ArchetypeSource.FindArchetype(Npc->ArchetypeId);
		if (!Archetype || !Archetype->TradePolicy.bTrades)
		{
			continue;
		}
		// Whatever happens, the next visit is one interval away, so a closed or unknown region isn't retried every frame.
		Npc->NextTradeSimTime = Now + FMath::Max(0.1f, Archetype->TradePolicy.TradeIntervalSimHours) * 3600.0;
		if (!Markets->HasRegion(Npc->HomeRegion) || !Markets->IsRegionOpen(Npc->HomeRegion))
		{
			continue;
		}
		DANpcSimulationSubsystemPrivate::FWorldMarketPort Port(*Markets, Npc->HomeRegion);
		FDANpcVisitOptions Options;
		Options.Region = &RegionTrade.FindOrAdd(Npc->HomeRegion);
		Options.Limits = &NpcMarketLimits;
		Options.SimTimeSeconds = Now;
		FDANpcTrader::Visit(Catalog, *Archetype, *Npc, Port, Options);
	}
}

bool UDANpcSimulationSubsystem::ExportSaved(TArray<uint8>& OutData) const
{
	DANpcPersistence::FWorldState State;
	State.SimTimeSeconds = Simulation.GetSimTimeSeconds();
	State.NextNpcId = Simulation.GetNextNpcId();
	State.NextFactId = Social.GetNextFactId();
	State.PendingGossipSeconds = Social.GetPendingGossipSeconds();
	State.GossipTicks = Social.GetGossipTickCount();
	State.LastSpeakerId = Social.GetLastSpeakerId();
	State.Npcs = Simulation.GetNpcs();
	DANpcPersistence::Write(State, OutData);
	return true;
}

bool UDANpcSimulationSubsystem::ImportSaved(uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError)
{
	DANpcPersistence::FWorldState State;
	if (!DANpcPersistence::Read(SavedVersion, Data, State, OutError))
	{
		return false;
	}
	if (State.bFromBeforeStarterItems)
	{
		// Saved before crafters started with a day of materials: give them theirs now, once (the next save is version 2).
		if (const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this))
		{
			const DANpcSimulationSubsystemPrivate::FSubsystemArchetypes ArchetypeSource(*this);
			const int32 Count = FDANpcSimulation::TopUpStartingItems(*Catalog, ArchetypeSource, State.Npcs);
			UE_LOG(LogDASimulation, Log, TEXT("NPC simulation: old save; gave starting materials to %d NPCs"), Count);
		}
	}
	if (!Simulation.RestoreState(MoveTemp(State.Npcs), State.SimTimeSeconds, State.NextNpcId, OutError))
	{
		return false;
	}
	Social.RestoreClocks(State.NextFactId, State.PendingGossipSeconds, State.GossipTicks, State.LastSpeakerId);
	UE_LOG(LogDASimulation, Log, TEXT("NPC simulation: restored %d NPCs from the save"), Simulation.NumNpcs());
	return true;
}

FDAPersonRef UDANpcSimulationSubsystem::GetPlayerPerson(const APlayerState* PlayerState)
{
	if (!PlayerState)
	{
		return FDAPersonRef();
	}
	return FDAPersonRef::FromPlayer(PlayerPersons.FindOrAssign(UDAMarketComponent::MakeTraderId(PlayerState).Key));
}

void UDANpcSimulationSubsystem::SetTimeRatio(double NewRatio)
{
	Clock.Configure(NewRatio, Clock.GetStepSimSeconds(), Clock.GetMaxStepsPerAdvance());
	UE_LOG(LogDASimulation, Log, TEXT("Simulation time ratio set to %.2f."), Clock.GetTimeRatio());
}

void UDANpcSimulationSubsystem::HandleSentenceStarted(const FDASentenceNews& News)
{
	const EDAFactKind Kind = FDANpcJustice::FactKindForSentence(News.Sentence.Kind);
	if (!bRunning || !JusticeRules.bSentencesAreNews || Kind == EDAFactKind::None || News.Law.Region.IsNone() || !News.Player.IsValid())
	{
		return;
	}
	// The town that locked them up saw it; gossip carries it from there, bending it as rumour does.
	FDANpcFact Fact;
	Fact.Kind = Kind;
	Fact.Actor = GetPlayerPerson(News.Player.Get());
	Fact.Region = News.Law.Region;
	Fact.Location = News.Location;
	if (const UDAInfamySubsystem* Infamy = UDAInfamySubsystem::Get(this))
	{
		Fact.Severity = FMath::Max(1.f, static_cast<float>(Infamy->GetRules().Justice.GetSeverity(News.Sentence.Crime)) / 3.f);
	}
	ReportIncident(Fact);
}

void UDANpcSimulationSubsystem::HandleDamageTaken(AActor* Victim, AActor* InstigatorActor, float Damage)
{
	// The hook is shared by every world (PIE runs several): only this world's villagers count.
	const ADASimulationNpc* Npc = Cast<ADASimulationNpc>(Victim);
	if (!bRunning || !JusticeRules.bVillagerAssault || !Npc || Npc->GetWorld() != GetWorld() || Damage <= 0.f)
	{
		return;
	}
	ADAPlayerState* Attacker = UDAZoneRiskSubsystem::ResolvePlayerState(InstigatorActor);
	const UWorld* World = GetWorld();
	if (!Attacker || !World || !Npc->GetNpcId().IsValid())
	{
		return;
	}
	const FDAPersonRef Person = GetPlayerPerson(Attacker);
	const TPair<int64, int64> Pair(Npc->GetNpcId().Value, Person.Id);
	const double Now = World->GetTimeSeconds();
	if (const double* Until = AssaultCooldowns.Find(Pair); Until && Now < *Until)
	{
		return;
	}
	AssaultCooldowns.Add(Pair, Now + FMath::Max(0.f, JusticeRules.AssaultCooldownSeconds));
	if (UDAInfamySubsystem* Infamy = UDAInfamySubsystem::Get(this))
	{
		Infamy->RecordCrime(Attacker, nullptr, Npc->GetNpcId().Value, EDACrimeKind::Assault, 1.f, Npc->GetActorLocation());
	}
}

bool UDANpcSimulationSubsystem::BuildPickpocketContext(ADAPlayerState& Player, FDANpcId Npc, const FDAPickpocketScene& Scene,
	FDAPickpocketContext& Out)
{
	const UWorld* World = GetWorld();
	const FDANpcRecord* Record = bRunning ? Simulation.FindNpc(Npc) : nullptr;
	if (!World || !Record || !Record->IsAlive())
	{
		return false;
	}
	const FDAPickpocketRules& Rules = JusticeRules.Pickpocket;
	const double Now = World->GetTimeSeconds();
	const FDAPersonRef Person = GetPlayerPerson(&Player);
	Out = FDAPickpocketContext();

	// ---- Thief: skills, record, gear, body ----
	if (const UDASkillComponent* Skills = Player.GetSkillComponent())
	{
		Out.PickpocketLevel = Skills->GetSkillLevel(TEXT("Skill_Pickpocketing"));
		Out.AcrobaticsLevel = Skills->GetSkillLevel(TEXT("Skill_Acrobatics"));
		Out.HagglingLevel = Skills->GetSkillLevel(TEXT("Skill_Haggling"));
	}
	FDALawContext Law;
	if (const UDAInfamySubsystem* Infamy = UDAInfamySubsystem::Get(this))
	{
		Out.Infamy = Infamy->GetInfamyTier(&Player);
		if (const FDACriminalHistory* History = Infamy->GetCriminalHistory(&Player))
		{
			Out.UnderworldStanding = History->UnderworldStanding;
			Out.KnownThefts = History->CountKnown(EDACrimeKind::Theft);
		}
		Law = Infamy->GetLawAt(Scene.MarkLocation);
	}
	Out.bMarketDay = Law.bMarketDay;
	if (const UDAInventoryComponent* Inventory = Player.GetInventoryComponent())
	{
		Out.CarriedWeight = Inventory->GetTotalWeight();
	}
	if (const UDAEquipmentComponent* Equipment = Player.GetEquipmentComponent())
	{
		Out.bWeaponOut = !Equipment->GetWieldedWeaponItem().IsNone();
		TArray<EDAArmourClass, TInlineAllocator<8>> Worn;
		if (const UDAItemCatalogSubsystem* Items = UDAItemCatalogSubsystem::Get(this))
		{
			for (int32 Slot = 0; Slot < Equipment->NumSlots(); ++Slot)
			{
				const UDAItemDefinition* Item = Items->FindItemDefinition(Equipment->GetEquippedItem(Slot));
				if (Item && Item->ArmourClass != EDAArmourClass::None)
				{
					Worn.Add(Item->ArmourClass);
				}
			}
		}
		Out.GearNoise = FDAPickpocket::GearNoise(Worn, Rules);
	}
	Out.bCrouched = Scene.bThiefCrouched;
	Out.ThiefSpeed = Scene.ThiefSpeed;

	// ---- Scene ----
	const FVector ToThief = (Scene.ThiefLocation - Scene.MarkLocation).GetSafeNormal2D();
	Out.FacingCos = ToThief.IsNearlyZero() ? 0.f : static_cast<float>(FVector::DotProduct(Scene.MarkForward.GetSafeNormal2D(), ToThief));
	Out.Distance = static_cast<float>(FVector::Dist2D(Scene.ThiefLocation, Scene.MarkLocation));
	Out.MarkSpeed = Scene.MarkSpeed;
	Out.Bystanders = Scene.Bystanders;
	Out.Watchers = Scene.Watchers;
	Out.Light = 1.f;
	if (const UDAWorldEnvironmentSubsystem* EnvironmentSubsystem = UDAWorldEnvironmentSubsystem::Get(this))
	{
		if (ADAWorldEnvironment* Environment = EnvironmentSubsystem->GetEnvironment())
		{
			const FDASkyState Sky = Environment->GetSkyState();
			Out.Light = FDAPickpocket::SceneLight(Sky.Daylight, Sky.MoonIllumination, Sky.MoonElevationDegrees, Law.bInTown, Rules);
			FDAWeatherReport Weather;
			const FName Region = Law.Region.IsNone() ? Record->HomeRegion : Law.Region;
			if (!Region.IsNone() && Environment->GetWeather(Region, Weather))
			{
				Out.Weather = Weather.State;
				Out.NextWeather = Weather.NextState;
				Out.WeatherBlend = Weather.TransitionAlpha;
			}
		}
	}

	// ---- Mark: who they are, what they are doing, what they believe ----
	if (const UDANpcArchetype* Archetype = FindArchetype(Record->ArchetypeId))
	{
		Out.Vigilance = Archetype->Vigilance;
		Out.bShopkeeper = Archetype->Shop.bKeepsShop;
	}
	Out.Standing = Record->Standing;
	Out.Coins = Record->Coins;
	Out.Action = Record->Action;
	Out.Needs = Record->Needs;
	const FDANpcGreetingTuning& Tuning = GetDefault<UDASimulationSettings>()->Greetings;
	Out.bGrieving = FDANpcGreetingRules::IsGrieving(*Record, GetSimTimeSeconds(), Tuning);
	const FDANpcPlayerOpinion Opinion = FDANpcGreetingRules::OpinionOf(*Record, Person, Tuning);
	Out.OpinionScore = Opinion.Score;
	Out.bBelievesThief = Opinion.bBelievesThief;
	Out.bBelievesViolent = Opinion.bBelievesViolent || Opinion.bBelievesKiller;
	Out.bBelievesServedTime = Opinion.bBelievesServedTime;
	Out.bHarmedSelfOrKin = Opinion.bHarmedSelfOrKin;
	if (const FDAPickpocketWariness* Wary = PurseWariness.Find(Npc.Value))
	{
		Out.MarkWariness = Wary->ValueAt(Now, Rules.WaryHalfLifeSeconds);
	}
	if (const FDAPickpocketWariness* Heat = Person.IsPlayer() ? ThiefHeat.Find(Person.Id) : nullptr)
	{
		Out.ThiefHeat = Heat->ValueAt(Now, Rules.WaryHalfLifeSeconds);
	}
	return true;
}

EDAInteractResult UDANpcSimulationSubsystem::TryPickpocket(ADAPlayerState& Player, FDANpcId Npc, const FDAPickpocketScene& Scene)
{
	const UWorld* World = GetWorld();
	const FDANpcRecord* Record = bRunning ? Simulation.FindNpc(Npc) : nullptr;
	UDAWalletComponent* Wallet = Player.GetWalletComponent();
	const FDAPickpocketRules& Rules = JusticeRules.Pickpocket;
	if (!World || !Record || !Record->IsAlive() || !Wallet || !Rules.bEnabled)
	{
		return EDAInteractResult::NotAvailable;
	}
	if (Record->Coins <= 0)
	{
		return EDAInteractResult::NotAvailable;
	}
	const double Now = World->GetTimeSeconds();
	const FDAPersonRef Person = GetPlayerPerson(&Player);
	const TPair<int64, int64> TryKey(Npc.Value, Person.Id);
	if (const double* Last = LastPickpocketTry.Find(TryKey); Last && Now - *Last < Rules.MinSecondsBetweenTries)
	{
		return EDAInteractResult::TooFrequent;
	}
	LastPickpocketTry.Add(TryKey, Now);

	FDAPickpocketContext Context;
	if (!BuildPickpocketContext(Player, Npc, Scene, Context))
	{
		return EDAInteractResult::NotAvailable;
	}
	const FDAPickpocketOutcome Outcome = FDAPickpocket::Resolve(Context, FMath::FRand(), Rules);
	const FDAPickpocketOdds& Odds = Outcome.Odds;
	UE_LOG(LogDASimulation, Verbose, TEXT("Pickpocket by %s on NPC %lld: margin %.2f (thief %.2f, mark %.2f), clean %.2f caught %.2f"),
		*Player.GetPlayerName(), Npc.Value, Odds.Margin, Odds.ThiefTotal, Odds.MarkTotal, Odds.CleanChance, Odds.CaughtChance);

	// The mark's hand stays nearer the purse, and the square talks about this thief.
	const float Wary = FDAPickpocket::WarinessFrom(Outcome.Result, Rules);
	PurseWariness.FindOrAdd(Npc.Value).Add(Now, Wary, Rules.WaryHalfLifeSeconds);
	if (Person.IsPlayer() && Outcome.Result != EDAPickpocketResult::Clean)
	{
		ThiefHeat.FindOrAdd(Person.Id).Add(Now, Wary, Rules.WaryHalfLifeSeconds);
	}

	// Every try trains the skill; a harder mark teaches more (the skill system reads the challenge as a level).
	if (UDASkillComponent* Skills = Player.GetSkillComponent(); Skills && Outcome.LearnWeight > 0.f)
	{
		const FName Activity = FDASkillLogic::MakeActivity(DASkillPresets::CheckPrefix, FString(TEXT("Pickpocket")));
		Skills->ServerRecordUse(MakeArrayView(&Activity, 1), Odds.Challenge, Outcome.LearnWeight,
			FName(*FString::Printf(TEXT("Npc%lld"), Npc.Value)));
	}

	UDAInteractionComponent* Interaction = Player.FindComponentByClass<UDAInteractionComponent>();
	if (Outcome.IsCaught())
	{
		// Caught in the act: the villager (and anyone near) remembers a robbery, and the law hears of it.
		UE_LOG(LogDASimulation, Log, TEXT("%s was caught picking the pocket of NPC %lld"), *Player.GetPlayerName(), Npc.Value);
		if (UDAInfamySubsystem* Infamy = UDAInfamySubsystem::Get(this))
		{
			Infamy->RecordCrime(&Player, nullptr, Npc.Value, EDACrimeKind::Theft, 1.f, Scene.MarkLocation);
		}
		if (Interaction)
		{
			Interaction->ServerNotify(NSLOCTEXT("DASimulation", "PickpocketCaught", "A hand closes on your wrist. You've been caught."), true);
		}
		return EDAInteractResult::CheckFailed;
	}
	if (Outcome.Result == EDAPickpocketResult::Fumbled)
	{
		if (Interaction)
		{
			Interaction->ServerNotify(NSLOCTEXT("DASimulation", "PickpocketFumbled", "Your fingers find nothing they can take unseen. You draw back."), true);
		}
		return EDAInteractResult::CheckFailed;
	}
	if (Outcome.Taken <= 0 || !Wallet->AddCoins(Outcome.Taken))
	{
		return EDAInteractResult::NoRoom;
	}
	// Context.Coins came from this purse a moment ago, so the coins only move, never appear.
	Simulation.TakeCoins(Npc, Outcome.Taken);
	if (Interaction)
	{
		Interaction->ServerNotify(FText::Format(NSLOCTEXT("DASimulation", "PickpocketClean", "You lift {0} coins unseen."), FText::AsNumber(Outcome.Taken)));
	}
	UE_LOG(LogDASimulation, Log, TEXT("%s lifted %lld coins from NPC %lld unseen"), *Player.GetPlayerName(), Outcome.Taken, Npc.Value);
	return EDAInteractResult::Ok;
}

void UDANpcSimulationSubsystem::InstallCrimeWitnesses()
{
	UDAInfamySubsystem* Infamy = UDAInfamySubsystem::Get(this);
	if (!Infamy)
	{
		return;
	}
	// Player kills become facts NPCs can see and gossip about; infamy waits until enough of the region believes one.
	TWeakObjectPtr<UDANpcSimulationSubsystem> WeakThis(this);
	// Prison breaks see the same sky, weather and watch as a pickpocket does.
	Infamy->SetPrisonSceneProvider([WeakThis](const APlayerState* Prisoner)
	{
		FDAPrisonScene Scene;
		UDANpcSimulationSubsystem* Self = WeakThis.Get();
		const APawn* Pawn = Prisoner ? Prisoner->GetPawn() : nullptr;
		UWorld* World = Self ? Self->GetWorld() : nullptr;
		if (!Pawn || !World)
		{
			return Scene;
		}
		const FDAPickpocketRules& Rules = Self->JusticeRules.Pickpocket;
		const FVector Where = Pawn->GetActorLocation();
		const UDAInfamySubsystem* Law = UDAInfamySubsystem::Get(Self);
		const FDALawContext Here = Law ? Law->GetLawAt(Where) : FDALawContext();
		if (const UDAWorldEnvironmentSubsystem* EnvironmentSubsystem = UDAWorldEnvironmentSubsystem::Get(Self))
		{
			if (ADAWorldEnvironment* Environment = EnvironmentSubsystem->GetEnvironment())
			{
				const FDASkyState Sky = Environment->GetSkyState();
				Scene.Light = FDAPickpocket::SceneLight(Sky.Daylight, Sky.MoonIllumination, Sky.MoonElevationDegrees, Here.bInTown, Rules);
				FDAWeatherReport Weather;
				if (!Here.Region.IsNone() && Environment->GetWeather(Here.Region, Weather))
				{
					Scene.WeatherCover = FDAPickpocket::WeatherCover(Weather.State, Weather.NextState, Weather.TransitionAlpha, Rules);
				}
			}
		}
		// Watchful villagers near (soldiers on the watch) are the guards.
		const double RadiusSq = FMath::Square(static_cast<double>(Rules.CrowdRadius));
		for (TActorIterator<ADASimulationNpc> It(World); It; ++It)
		{
			const ADASimulationNpc* Villager = *It;
			const UDANpcArchetype* Kind = Villager && !Villager->IsDead() ? Villager->GetArchetype() : nullptr;
			if (Kind && Kind->Vigilance >= Rules.WatcherVigilance && FVector::DistSquared(Villager->GetActorLocation(), Where) <= RadiusSq)
			{
				++Scene.Guards;
			}
		}
		return Scene;
	});
	Infamy->SetCrimeWitnessProviders(
		[WeakThis](const FDACrimeWitnessRequest& Request)
		{
			FDACrimeWitnessReport Seen;
			UDANpcSimulationSubsystem* Self = WeakThis.Get();
			if (!Self || !Self->bRunning)
			{
				return Seen;
			}
			Seen.bAvailable = true;
			const FDAPersonRef Killer = Self->GetPlayerPerson(Request.Killer);
			Seen.KillerPersonId = Killer.IsPlayer() ? Killer.Id : 0;
			// Each kind of crime is its own story: a theft is remembered as a robbery, a beating as an assault.
			const EDAFactKind Kind = FDANpcJustice::FactKindFor(Request.Kind);
			if (!Killer.IsPlayer() || Request.Law.Region.IsNone() || Kind == EDAFactKind::None)
			{
				// No one's land (no village to see it or tell of it), or nothing NPCs keep a story of.
				return Seen;
			}
			FDANpcFact Fact;
			Fact.Kind = Kind;
			Fact.Actor = Killer;
			Fact.Target = Request.Victim ? Self->GetPlayerPerson(Request.Victim)
				: (Request.VictimNpcId > 0 ? FDAPersonRef::FromNpc(FDANpcId(Request.VictimNpcId)) : FDAPersonRef());
			Fact.Region = Request.Law.Region;
			Fact.Location = Request.Location;
			Seen.FactId = Self->ReportIncident(Fact);
			Seen.Believers = FDANpcSocialSystem::CountBelieversOfFact(Self->Simulation, Fact.Region, Killer, Seen.FactId, Kind, Request.MinConfidence);
			return Seen;
		},
		[WeakThis](const FDAPendingCrime& Crime, float MinConfidence)
		{
			const UDANpcSimulationSubsystem* Self = WeakThis.Get();
			if (!Self || !Self->bRunning || Crime.KillerPersonId <= 0)
			{
				return 0;
			}
			return FDANpcSocialSystem::CountBelieversOfFact(Self->Simulation, Crime.Law.Region, FDAPersonRef::FromPlayer(Crime.KillerPersonId),
				Crime.WitnessFactId, FDANpcJustice::FactKindFor(Crime.Kind), MinConfidence);
		});
}

// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAQuestSubsystem.h"
#include "DAQuestPremises.h"
#include "World/DAChronicleSubsystem.h"
#include "World/DAWorldNames.h"
#include "DANpcArchetype.h"
#include "DANpcSimulationSubsystem.h"
#include "DAPlayerState.h"
#include "DAQuestComponent.h"
#include "DAQuestGenerator.h"
#include "DAQuestHostiles.h"
#include "DAQuestPersistence.h"
#include "DAQuestPurse.h"
#include "DAQuestSettings.h"
#include "DAQuests.h"
#include "Economy/DAWalletComponent.h"
#include "Enemies/DAEnemyCharacter.h"
#include "Enemies/DAEnemyDefinition.h"
#include "Enemies/DAEnemyPresets.h"
#include "Enemies/DAEnemySpawnRegion.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Items/DAInventoryComponent.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Items/DAItemDefinition.h"
#include "Persistence/DAPersistenceSubsystem.h"
#include "SimulationNpc/DASimulationNpc.h"
#include "SimulationNpc/DASimulationNpcProxySubsystem.h"
#include "TimerManager.h"

namespace
{
	/** Adapts the simulation subsystem to the archetype lookup the generator takes. */
	class FSubsystemArchetypes : public FDANpcArchetypeSource
	{
	public:
		explicit FSubsystemArchetypes(const UDANpcSimulationSubsystem& InSim) : Sim(InSim) {}
		virtual const UDANpcArchetype* FindArchetype(FName ArchetypeId) const override { return Sim.FindArchetype(ArchetypeId); }

	private:
		const UDANpcSimulationSubsystem& Sim;
	};
}

UDAQuestSubsystem* UDAQuestSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDAQuestSubsystem>() : nullptr;
}

bool UDAQuestSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && World->GetNetMode() != NM_Client;
}

void UDAQuestSubsystem::SetPurse(TSharedPtr<IDAQuestNpcPurse> InPurse)
{
	Purse = InPurse;
}

void UDAQuestSubsystem::AddOfferSource(TSharedPtr<IDAQuestOfferSource> Source)
{
	if (Source.IsValid() && !OfferSources.Contains(Source))
	{
		OfferSources.Add(Source);
	}
}

void UDAQuestSubsystem::RemoveOfferSource(const TSharedPtr<IDAQuestOfferSource>& Source)
{
	OfferSources.Remove(Source);
}

IDAQuestOfferSource* UDAQuestSubsystem::FindSource(const FDAQuest& Quest) const
{
	for (const TSharedPtr<IDAQuestOfferSource>& Source : OfferSources)
	{
		if (Source.IsValid() && Source->OwnsQuest(Quest))
		{
			return Source.Get();
		}
	}
	return nullptr;
}

void UDAQuestSubsystem::NotifyEnded(APlayerState* Owner, const FDAQuest& Quest, EDAQuestEnd How) const
{
	if (IDAQuestOfferSource* Source = FindSource(Quest))
	{
		const UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
		Source->OnQuestEnded(Cast<ADAPlayerState>(Owner), Quest, How, Sim ? Sim->GetSimTimeSeconds() : 0.0);
	}
}

void UDAQuestSubsystem::RefundEscrow(const FDAQuest& Quest)
{
	if (Quest.RewardCoins > 0 && Purse.IsValid() && !Purse->Give(Quest.Giver, Quest.RewardCoins))
	{
		UE_LOG(LogDAQuests, Warning, TEXT("Quest %lld: giver is gone, %lld coin of escrow is lost with them"), Quest.QuestId, Quest.RewardCoins);
	}
}

const FDAQuestRules& UDAQuestSubsystem::GetRules() const
{
	return GetDefault<UDAQuestSettings>()->Rules;
}

void UDAQuestSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (!Purse.IsValid())
	{
		// Quest coin comes out of the asking NPC's own purse in the simulation.
		if (UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this))
		{
			Purse = MakeShared<FDAQuestSimPurse>(Sim);
			UE_LOG(LogDAQuests, Log, TEXT("Quest NPC purse adapter connected to simulation subsystem"));
		}
		else
		{
			Purse = MakeShared<FDAQuestNullPurse>();
			UE_LOG(LogDAQuests, Warning, TEXT("No NPC simulation subsystem found: every NPC is broke, so no quest will be offered"));
		}
	}
	const UDAQuestSettings* Settings = GetDefault<UDAQuestSettings>();
	if (!Settings->bQuestsEnabled)
	{
		return;
	}

	// Persistence: world section (boards + next quest id) and player section (active quest log).
	if (UDAPersistenceSubsystem* Persistence = UDAPersistenceSubsystem::GetServer(this))
	{
		TWeakObjectPtr<UDAQuestSubsystem> WeakThis(this);
		Persistence->RegisterWorldSection(DAQuestPersistence::WorldSectionId, DAQuestPersistence::SectionVersion,
			[WeakThis](TArray<uint8>& OutData)
			{
				const UDAQuestSubsystem* Self = WeakThis.Get();
				if (!Self)
				{
					return false;
				}
				DAQuestPersistence::FWorldState State;
				State.NextQuestId = Self->NextQuestId;
				State.Boards = Self->Boards;
				DAQuestPersistence::WriteWorld(State, OutData);
				return true;
			},
			[WeakThis](uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError)
			{
				UDAQuestSubsystem* Self = WeakThis.Get();
				if (!Self)
				{
					return false;
				}
				DAQuestPersistence::FWorldState State;
				if (!DAQuestPersistence::ReadWorld(SavedVersion, Data, State, OutError))
				{
					return false;
				}
				// Never go backwards: a player loaded before the world may already hold a higher ID.
				Self->NextQuestId = FMath::Max(Self->NextQuestId, State.NextQuestId);
				Self->Boards = MoveTemp(State.Boards);
				return true;
			});

		Persistence->RegisterPlayerSection(DAQuestPersistence::PlayerSectionId, DAQuestPersistence::SectionVersion,
			[WeakThis](const APlayerState& PlayerState, TArray<uint8>& OutData)
			{
				const UDAQuestSubsystem* Self = WeakThis.Get();
				if (!Self)
				{
					return false;
				}
				if (const UDAQuestComponent* Component = PlayerState.FindComponentByClass<UDAQuestComponent>())
				{
					DAQuestPersistence::FPlayerState State;
					State.Quests = Component->GetServerQuests();
					DAQuestPersistence::WritePlayer(State, OutData);
					return true;
				}
				return false;
			},
			[WeakThis](APlayerState& PlayerState, uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError)
			{
				UDAQuestSubsystem* Self = WeakThis.Get();
				if (!Self)
				{
					return false;
				}
				DAQuestPersistence::FPlayerState State;
				if (!DAQuestPersistence::ReadPlayer(SavedVersion, Data, State, OutError))
				{
					return false;
				}
				// IDs are never reused, even if the world section that held the counter was lost.
				for (const FDAQuest& Quest : State.Quests)
				{
					Self->NextQuestId = FMath::Max(Self->NextQuestId, Quest.QuestId + 1);
				}
				UDAQuestComponent* Component = Self->EnsureComponent(&PlayerState);
				Component->GetServerQuests() = MoveTemp(State.Quests);
				Self->RebuildView(*Component);
				return true;
			});
	}
	else
	{
		UE_LOG(LogDAQuests, Warning, TEXT("Quests are on but saving is not running: quest logs and boards will be lost on restart."));
	}

	PostLoginHandle = FGameModeEvents::OnGameModePostLoginEvent().AddUObject(this, &UDAQuestSubsystem::HandlePostLogin);
	KilledHandle = ADAEnemyCharacter::OnEnemyKilledNative.AddUObject(this, &UDAQuestSubsystem::HandleEnemyKilled);
	TalkHandle = ADASimulationNpc::OnTalkNative.AddUObject(this, &UDAQuestSubsystem::HandleNpcTalk);
	InWorld.GetTimerManager().SetTimer(RefreshTimer, this, &UDAQuestSubsystem::Refresh, FMath::Max(1.f, Settings->RefreshSeconds), true);

	// Players who joined before this subsystem started listening.
	if (const AGameStateBase* GameState = InWorld.GetGameState())
	{
		for (APlayerState* PlayerState : GameState->PlayerArray)
		{
			if (PlayerState)
			{
				EnsureComponent(PlayerState);
			}
		}
	}
}

void UDAQuestSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RefreshTimer);
		World->GetTimerManager().ClearTimer(EscortTimer);
	}
	Escorts.Reset();
	FGameModeEvents::OnGameModePostLoginEvent().Remove(PostLoginHandle);
	ADAEnemyCharacter::OnEnemyKilledNative.Remove(KilledHandle);
	ADASimulationNpc::OnTalkNative.Remove(TalkHandle);
	Super::Deinitialize();
}

UDAQuestComponent* UDAQuestSubsystem::EnsureComponent(APlayerState* PlayerState)
{
	if (!PlayerState)
	{
		return nullptr;
	}
	if (UDAQuestComponent* Existing = PlayerState->FindComponentByClass<UDAQuestComponent>())
	{
		return Existing;
	}
	UDAQuestComponent* Component = NewObject<UDAQuestComponent>(PlayerState, TEXT("QuestComponent"));
	Component->SetIsReplicated(true);
	Component->RegisterComponent();
	return Component;
}

void UDAQuestSubsystem::HandlePostLogin(AGameModeBase* GameMode, APlayerController* Controller)
{
	// The event is global: only this world's logins count.
	if (GameMode && GameMode->GetWorld() == GetWorld())
	{
		EnsureComponent(Controller ? Controller->PlayerState.Get() : nullptr);
	}
}

// ---- Board ----

FDAQuest* UDAQuestSubsystem::FindOffer(int64 QuestId, FName* OutRegion)
{
	for (TPair<FName, TArray<FDAQuest>>& Pair : Boards)
	{
		for (FDAQuest& Quest : Pair.Value)
		{
			if (Quest.QuestId == QuestId)
			{
				if (OutRegion)
				{
					*OutRegion = Pair.Key;
				}
				return &Quest;
			}
		}
	}
	return nullptr;
}

TArray<FDAQuestView> UDAQuestSubsystem::MakeBoardViews(FName Region) const
{
	TArray<FDAQuestView> Views;
	if (const TArray<FDAQuest>* Board = Boards.Find(Region))
	{
		for (const FDAQuest& Quest : *Board)
		{
			Views.Add(MakeView(Quest));
		}
	}
	return Views;
}

void UDAQuestSubsystem::CollectBusyGivers(TSet<FDANpcId>& OutGivers) const
{
	for (const TPair<FName, TArray<FDAQuest>>& Pair : Boards)
	{
		for (const FDAQuest& Quest : Pair.Value)
		{
			OutGivers.Add(Quest.Giver);
		}
	}
	if (const AGameStateBase* GameState = GetWorld()->GetGameState())
	{
		for (const APlayerState* PlayerState : GameState->PlayerArray)
		{
			const UDAQuestComponent* Component = PlayerState ? PlayerState->FindComponentByClass<UDAQuestComponent>() : nullptr;
			if (!Component)
			{
				continue;
			}
			for (const FDAQuest& Quest : Component->GetServerQuests())
			{
				OutGivers.Add(Quest.Giver);
			}
		}
	}
}

/**
 * True while the world still needs this quest done. Unfinished quests end with their giver. Hunts otherwise stay until they
 * expire, a delivery also stops being needed once the giver has been fed or supplied, and an escort once the person they
 * are going to has died (unless they are already on the road, see bUnderwayNeverExpires).
 */
bool UDAQuestSubsystem::IsStillNeeded(const FDAQuest& Quest) const
{
	const UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	if (!Sim)
	{
		return false;
	}
	// Finished work is always owed: the reward was taken from the giver at accept, so it is paid even if they died since.
	if (Quest.Status == EDAQuestStatus::ReadyToTurnIn)
	{
		return true;
	}
	// A dead giver has no purse to refund into, so RefundEscrow logs the reserved coin as lost with them.
	const FDANpcRecord* Npc = Sim->GetSimulation().FindNpc(Quest.Giver);
	if (!Npc || !Npc->IsAlive())
	{
		return false;
	}
	if (Quest.Kind == EDAQuestKind::Escort && GetRules().bUnderwayNeverExpires && FindEscort(Quest.QuestId))
	{
		return true;
	}
	if (FDAQuestLogic::IsExpired(Quest, Sim->GetSimTimeSeconds()))
	{
		return false;
	}
	if (const IDAQuestOfferSource* Source = FindSource(Quest))
	{
		return Source->IsStillNeeded(Quest, Sim->GetSimTimeSeconds());
	}
	if (Quest.Kind == EDAQuestKind::Escort)
	{
		if (Quest.Status == EDAQuestStatus::Offered && !GetRules().bEscorts)
		{
			return false; // Escorts were switched off: take the offer down. Accepted ones may still be finished.
		}
		const FDANpcRecord* Host = Sim->GetSimulation().FindNpc(Quest.DestinationNpc);
		return Host && Host->IsAlive();
	}
	if (Quest.Kind != EDAQuestKind::Deliver)
	{
		return true; // Hunts stay until they expire, as long as the giver lives
	}
	if (Quest.Reason == EDAQuestReason::Work)
	{
		// Someone else (the market, another player) may have supplied them meanwhile.
		return Npc->Inventory.CountItem(Quest.ItemId) < Quest.ItemCount;
	}
	return Npc->Needs.Hunger < GetRules().HungerQuestBelow;
}

bool UDAQuestSubsystem::DropUnneededQuests(UDAQuestComponent& Component)
{
	const UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	if (!Sim)
	{
		return false;
	}
	bool bChanged = false;
	TArray<FDAQuest>& Active = Component.GetServerQuests();
	for (int32 Index = Active.Num() - 1; Index >= 0; --Index)
	{
		if (!IsStillNeeded(Active[Index]))
		{
			const bool bExpired = FDAQuestLogic::IsExpired(Active[Index], Sim->GetSimTimeSeconds());
			Component.SendResult(Active[Index].QuestId, bExpired ? EDAQuestResult::Expired : EDAQuestResult::GiverUnavailable);
			StopEscort(Active[Index].QuestId);
			RefundEscrow(Active[Index]);
			NotifyEnded(Cast<APlayerState>(Component.GetOwner()), Active[Index], bExpired ? EDAQuestEnd::Expired : EDAQuestEnd::NoLongerNeeded);
			Active.RemoveAt(Index);
			bChanged = true;
		}
	}
	return bChanged;
}

void UDAQuestSubsystem::Refresh()
{
	const UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	if (!Sim || !Sim->IsSimulationRunning())
	{
		return;
	}
	const FDAQuestRules& Rules = GetRules();

	// 1. Take down offers the world no longer needs.
	for (TPair<FName, TArray<FDAQuest>>& Pair : Boards)
	{
		Pair.Value.RemoveAll([this](const FDAQuest& Quest) { return !IsStillNeeded(Quest); });
	}

	// 2. Check every player's quests: a delivery nobody needs any more fails, an old quest expires. No penalty either way.
	if (const AGameStateBase* GameState = GetWorld()->GetGameState())
	{
		for (APlayerState* PlayerState : GameState->PlayerArray)
		{
			UDAQuestComponent* Component = PlayerState ? PlayerState->FindComponentByClass<UDAQuestComponent>() : nullptr;
			if (!Component)
			{
				continue;
			}
			if (DropUnneededQuests(*Component))
			{
				RebuildView(*Component);
			}
		}
	}

	// 3. Fill each region's board from what its NPCs actually need.
	TSet<FName> Regions;
	for (const FDANpcRecord& Npc : Sim->GetSimulation().GetNpcs())
	{
		if (Npc.IsAlive() && !Npc.HomeRegion.IsNone())
		{
			Regions.Add(Npc.HomeRegion);
		}
	}
	TSet<FDANpcId> Busy;
	CollectBusyGivers(Busy);
	const FSubsystemArchetypes Archetypes(*Sim);
	const UDAQuestSettings* Settings = GetDefault<UDAQuestSettings>();
	TArray<FDAQuestNearbySpawn> Spawns;
	if (Settings->bHostilesFromNearbySpawns)
	{
		GatherSpawnRegions(Spawns);
	}
	for (const FName Region : Regions)
	{
		TArray<FDAQuest>& Board = Boards.FindOrAdd(Region);
		// Hunts ask for what lives near this town, unless the region's hostiles are set by hand.
		FDAQuestRules RegionRules = Rules;
		if (Settings->bHostilesFromNearbySpawns && !Spawns.IsEmpty() && !Rules.RegionHostiles.Contains(Region))
		{
			FVector Centre = FVector::ZeroVector;
			int32 Homes = 0;
			for (const FDANpcRecord& Npc : Sim->GetSimulation().GetNpcs())
			{
				if (Npc.IsAlive() && Npc.HomeRegion == Region)
				{
					Centre += Npc.HomeLocation;
					++Homes;
				}
			}
			FDAQuestHostiles Nearby;
			Nearby.EnemyIds = DAQuestHostiles::Pick(Region, Homes > 0 ? Centre / Homes : FVector::ZeroVector, Homes > 0, Spawns,
				Settings->NearbyHostileRadiusCm, Settings->MaxHuntKinds, &DAQuestHostiles::IsHuntableEnemy);
			if (!Nearby.EnemyIds.IsEmpty())
			{
				RegionRules.RegionHostiles.Add(Region, MoveTemp(Nearby));
			}
		}
		FDAQuestGenInput Input(Sim->GetSimulation(), Archetypes, RegionRules);
		Input.Region = Region;
		Input.BusyGivers = Busy;
		Input.Purse = Purse.Get();
		Input.Room = Rules.MaxOffersPerRegion - Board.Num();
		Input.Catalog = UDAItemCatalogSubsystem::Get(this);
		TArray<FDAQuest> New;
		FDAQuestGenerator::Generate(Input, New);
		for (FDAQuest& Offer : New)
		{
			Offer.QuestId = NextQuestId++;
			Busy.Add(Offer.Giver);
			Board.Add(MoveTemp(Offer));
		}
		// Then what other systems ask for (village plight), in the room that is left.
		for (const TSharedPtr<IDAQuestOfferSource>& Source : OfferSources)
		{
			const int32 Room = Rules.MaxOffersPerRegion - Board.Num();
			if (!Source.IsValid() || Room <= 0)
			{
				continue;
			}
			TArray<FDAQuest> Proposed;
			Source->ProposeOffers(Region, Busy, Room, Sim->GetSimTimeSeconds(), Proposed);
			for (int32 Index = 0; Index < Proposed.Num() && Index < Room; ++Index)
			{
				FDAQuest& Asked = Proposed[Index];
				if (!Source->OwnsQuest(Asked) || Busy.Contains(Asked.Giver))
				{
					continue;
				}
				Asked.QuestId = NextQuestId++;
				Asked.Status = EDAQuestStatus::Offered;
				Busy.Add(Asked.Giver);
				Source->OnOfferPosted(Asked);
				Board.Add(MoveTemp(Asked));
			}
		}
	}
}

void UDAQuestSubsystem::GatherSpawnRegions(TArray<FDAQuestNearbySpawn>& Out) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	for (TActorIterator<ADAEnemySpawnRegion> It(World); It; ++It)
	{
		FDAQuestNearbySpawn& Spawn = Out.AddDefaulted_GetRef();
		Spawn.Location = It->GetActorLocation();
		Spawn.RegionName = It->RegionName;
		Spawn.EnemyIds = It->GetEnemyIds();
		if (Spawn.EnemyIds.IsEmpty())
		{
			Out.Pop();
		}
	}
}

// ---- Player actions ----

EDAQuestResult UDAQuestSubsystem::Accept(ADAPlayerState* Player, int64 QuestId)
{
	UDAQuestComponent* Component = Player ? Player->FindComponentByClass<UDAQuestComponent>() : nullptr;
	if (!Component)
	{
		return EDAQuestResult::NoAuthority;
	}
	FName Region;
	FDAQuest* Offer = FindOffer(QuestId, &Region);
	if (!Offer || !IsStillNeeded(*Offer))
	{
		return EDAQuestResult::UnknownQuest;
	}
	if (Component->FindServerQuest(QuestId))
	{
		return EDAQuestResult::AlreadyTaken;
	}
	if (Component->GetServerQuests().Num() >= GetRules().MaxActiveQuestsPerPlayer)
	{
		return EDAQuestResult::TooManyActive;
	}
	IDAQuestOfferSource* Source = FindSource(*Offer);
	if (Source)
	{
		const EDAQuestResult Allowed = Source->CanAccept(*Player, *Offer);
		if (Allowed != EDAQuestResult::Ok)
		{
			return Allowed;
		}
	}

	// The giver pays: reserve the reward from their purse now, so it exists when the player turns the quest in.
	if (Offer->RewardCoins > 0 && (!Purse.IsValid() || !Purse->TryTake(Offer->Giver, Offer->RewardCoins)))
	{
		return EDAQuestResult::GiverUnavailable;
	}

	FDAQuest Taken = *Offer;
	Taken.Status = EDAQuestStatus::Active;
	Taken.Progress = 0;
	Component->GetServerQuests().Add(Taken);
	if (Taken.Kind != EDAQuestKind::Hunt)
	{
		// One delivery per need, and one guide per traveller: it leaves the board. Hunts stay up for other players.
		Boards[Region].RemoveAll([QuestId](const FDAQuest& Quest) { return Quest.QuestId == QuestId; });
	}
	RebuildView(*Component);
	if (Source)
	{
		Source->OnQuestAccepted(*Player, Taken);
	}
	return EDAQuestResult::Ok;
}

EDAQuestResult UDAQuestSubsystem::Abandon(ADAPlayerState* Player, int64 QuestId)
{
	UDAQuestComponent* Component = Player ? Player->FindComponentByClass<UDAQuestComponent>() : nullptr;
	if (!Component || !Component->FindServerQuest(QuestId))
	{
		return EDAQuestResult::UnknownQuest;
	}
	const FDAQuest GivenUp = *Component->FindServerQuest(QuestId);
	StopEscort(QuestId);
	RefundEscrow(GivenUp);
	// Leaving someone on the road costs coin, paid to them. Never more than the player carries; nothing if they can't take it.
	UDAWalletComponent* Wallet = Player->GetWalletComponent();
	const int64 Penalty = Wallet ? FMath::Min(FDAQuestLogic::EscortAbandonPenalty(GetRules(), GivenUp), Wallet->GetCoins()) : 0;
	if (Penalty > 0 && Purse.IsValid() && Wallet->RemoveCoins(Penalty) && !Purse->Give(GivenUp.Giver, Penalty))
	{
		Wallet->AddCoins(Penalty);
	}
	Component->GetServerQuests().RemoveAll([QuestId](const FDAQuest& Quest) { return Quest.QuestId == QuestId; });
	RebuildView(*Component);
	NotifyEnded(Player, GivenUp, EDAQuestEnd::Abandoned);
	return EDAQuestResult::Ok;
}

EDAQuestResult UDAQuestSubsystem::TurnIn(ADAPlayerState* Player, int64 QuestId)
{
	UDAQuestComponent* Component = Player ? Player->FindComponentByClass<UDAQuestComponent>() : nullptr;
	UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	if (!Component)
	{
		return EDAQuestResult::NoAuthority;
	}
	if (!Sim || !Sim->IsSimulationRunning())
	{
		return EDAQuestResult::NoSimulation;
	}
	FDAQuest* Quest = Component->FindServerQuest(QuestId);
	if (!Quest)
	{
		return EDAQuestResult::UnknownQuest;
	}
	// Finished work is paid even if the offer would have lapsed meanwhile: the reward is already reserved.
	if (Quest->Status != EDAQuestStatus::ReadyToTurnIn && FDAQuestLogic::IsExpired(*Quest, Sim->GetSimTimeSeconds()))
	{
		return EDAQuestResult::Expired;
	}
	UDAWalletComponent* Wallet = Player->GetWalletComponent();
	if (!Wallet || Wallet->GetPurse().GetRoom() < Quest->RewardCoins)
	{
		return EDAQuestResult::CannotPayReward;
	}

	// A finished hunt is paid from the reserved reward even if the giver has died. Anything unfinished ends with them:
	// Refresh does that on its timer, and this covers the gap until it next runs.
	const FDANpcRecord* Giver = Sim->GetSimulation().FindNpc(Quest->Giver);
	if (Quest->Status != EDAQuestStatus::ReadyToTurnIn && (!Giver || !Giver->IsAlive()))
	{
		return EDAQuestResult::GiverUnavailable;
	}
	// Optional: the player must be near the giver's home, dead or not. No pawn means not there. An escort ends at the
	// other end of the road, so it never asks the player to walk back for the coin.
	const float TurnInRadius = GetDefault<UDAQuestSettings>()->TurnInRadiusCm;
	if (TurnInRadius > 0.f && Giver && Quest->Kind != EDAQuestKind::Escort)
	{
		const APawn* Pawn = Player->GetPawn();
		if (!Pawn || FVector::DistSquared(Pawn->GetActorLocation(), Giver->HomeLocation) > FMath::Square(static_cast<double>(TurnInRadius)))
		{
			return EDAQuestResult::TooFarFromGiver;
		}
	}

	if (Quest->Kind != EDAQuestKind::Deliver)
	{
		if (Quest->Status != EDAQuestStatus::ReadyToTurnIn)
		{
			return EDAQuestResult::NotReady;
		}
	}
	else
	{
		// All or nothing: check everything, then change everything.
		if (!IsStillNeeded(*Quest))
		{
			return EDAQuestResult::GiverUnavailable;
		}
		UDAInventoryComponent* Bag = Player->GetInventoryComponent();
		FDAInventory* GiverBag = Sim->GetMutableNpcInventory(Quest->Giver);
		const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this);
		if (!Bag || !GiverBag || !Catalog)
		{
			return EDAQuestResult::GiverUnavailable;
		}
		if (Bag->GetInventory().CountUnwornItem(Quest->ItemId) < Quest->ItemCount)
		{
			return EDAQuestResult::MissingItems;
		}
		if (GiverBag->CanAddItem(*Catalog, Quest->ItemId, Quest->ItemCount) != EDAInventoryResult::Success)
		{
			return EDAQuestResult::GiverUnavailable;
		}
		FDAInventory Updated = Bag->GetInventory();
		if (Updated.RemoveUnwornItem(Quest->ItemId, Quest->ItemCount) != EDAInventoryResult::Success
			|| Bag->CommitServerInventory(Updated) != EDAInventoryResult::Success)
		{
			return EDAQuestResult::MissingItems;
		}
		if (GiverBag->AddItem(*Catalog, Quest->ItemId, Quest->ItemCount) != EDAInventoryResult::Success)
		{
			// Checked above, so this is a bug; give the player their items back rather than lose them.
			UE_LOG(LogDAQuests, Error, TEXT("Quest %lld: giver bag refused a checked delivery; returning the items"), QuestId);
			FDAInventory Restored = Bag->GetInventory();
			Restored.AddItem(*Catalog, Quest->ItemId, Quest->ItemCount);
			Bag->CommitServerInventory(Restored);
			return EDAQuestResult::GiverUnavailable;
		}
	}

	// Paid last, through the wallet's own rules, out of the reward the giver reserved. Room was checked above.
	if (Quest->RewardCoins > 0 && !Wallet->AddCoins(Quest->RewardCoins))
	{
		UE_LOG(LogDAQuests, Error, TEXT("Quest %lld: wallet refused a checked payout of %lld"), QuestId, Quest->RewardCoins);
		RefundEscrow(*Quest);
	}
	UE_LOG(LogDAQuests, Log, TEXT("Quest %lld completed by %s: %lld coin"), QuestId, *GetNameSafe(Player), Quest->RewardCoins);
	const FDAQuest Completed = *Quest;
	const FName GiverFaction = Giver ? Giver->FactionId : NAME_None;
	Component->GetServerQuests().RemoveAll([QuestId](const FDAQuest& Q) { return Q.QuestId == QuestId; });
	RebuildView(*Component);
	OnQuestCompletedNative.Broadcast(*Player, Completed, GiverFaction);
	NotifyEnded(Player, Completed, EDAQuestEnd::TurnedIn);
	return EDAQuestResult::Ok;
}

void UDAQuestSubsystem::HandleEnemyKilled(const FDAEnemyKillEvent& Event)
{
	// The kill event is global: only this world's kills count.
	const ADAEnemyCharacter* Enemy = Event.Enemy.Get();
	if (!Enemy || Enemy->GetWorld() != GetWorld())
	{
		return;
	}
	for (const TWeakObjectPtr<ADAPlayerState>& Weak : Event.Participants)
	{
		UDAQuestComponent* Component = Weak.IsValid() ? Weak->FindComponentByClass<UDAQuestComponent>() : nullptr;
		if (!Component)
		{
			continue;
		}
		bool bChanged = false;
		for (FDAQuest& Quest : Component->GetServerQuests())
		{
			bChanged |= FDAQuestLogic::ApplyKill(Quest, Event.EnemyId, Event.Region, GetRules());
		}
		if (bChanged)
		{
			RebuildView(*Component);
		}
	}
}

// ---- Escorts ----

const FDAActiveEscort* UDAQuestSubsystem::FindEscort(int64 QuestId) const
{
	return Escorts.FindByPredicate([QuestId](const FDAActiveEscort& Escort) { return Escort.QuestId == QuestId; });
}

EDAQuestResult UDAQuestSubsystem::StartEscort(ADAPlayerState* Player, FDANpcId Npc)
{
	UDAQuestComponent* Component = Player ? Player->FindComponentByClass<UDAQuestComponent>() : nullptr;
	if (!Component)
	{
		return EDAQuestResult::NoAuthority;
	}
	FDAQuest* Quest = Component->GetServerQuests().FindByPredicate([Npc](const FDAQuest& Q)
	{
		return Q.Kind == EDAQuestKind::Escort && Q.Giver == Npc && Q.Status == EDAQuestStatus::Active;
	});
	if (!Quest)
	{
		return EDAQuestResult::UnknownQuest;
	}
	if (FindEscort(Quest->QuestId))
	{
		return EDAQuestResult::AlreadyTaken;
	}
	// The next refresh takes a lapsed one out of the log; this covers the gap until then.
	if (!IsStillNeeded(*Quest))
	{
		return EDAQuestResult::GiverUnavailable;
	}
	const UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	const FDANpcRecord* Record = Sim ? Sim->GetSimulation().FindNpc(Npc) : nullptr;
	const UDASimulationNpcProxySubsystem* Bodies = UDASimulationNpcProxySubsystem::Get(this);
	ADASimulationNpc* Body = Bodies ? Bodies->GetProxyActor(Npc) : nullptr;
	const bool bLeadingSomeone = Escorts.ContainsByPredicate([Player](const FDAActiveEscort& Escort) { return Escort.Player.Get() == Player; });
	if (!Record || !Body || Body->IsDead() || Body->IsEscorted() || bLeadingSomeone)
	{
		return EDAQuestResult::EscortUnavailable;
	}
	const FDAQuestRules& Rules = GetRules();
	const APawn* Pawn = Player->GetPawn();
	if (!Pawn || FVector::DistSquared(Pawn->GetActorLocation(), Body->GetActorLocation()) > FMath::Square(static_cast<double>(Rules.EscortStartRadiusCm)))
	{
		return EDAQuestResult::TooFarFromEscort;
	}

	Quest->bEscortSetOff = true;
	Body->SetEscortedBy(Player);
	FDAActiveEscort& Escort = Escorts.AddDefaulted_GetRef();
	Escort.QuestId = Quest->QuestId;
	Escort.Player = Player;
	Escort.Body = Body;
	Escort.RouteCm = FVector::Dist2D(Record->HomeLocation, Quest->DestinationLocation);
	Escort.Percent = FDAEscortLogic::ProgressPercent(Escort.RouteCm, Body->GetActorLocation(), Quest->DestinationLocation);
	Escort.StartedAt = GetWorld()->GetTimeSeconds();

	FTimerManager& Timers = GetWorld()->GetTimerManager();
	if (!Timers.IsTimerActive(EscortTimer))
	{
		const float Step = FMath::Max(0.05f, Rules.EscortStepSeconds);
		Timers.SetTimer(EscortTimer, FTimerDelegate::CreateUObject(this, &UDAQuestSubsystem::StepEscorts, Step), Step, true);
	}
	RebuildView(*Component);
	return EDAQuestResult::EscortStarted;
}

void UDAQuestSubsystem::StopEscort(int64 QuestId)
{
	const int32 Index = Escorts.IndexOfByPredicate([QuestId](const FDAActiveEscort& Escort) { return Escort.QuestId == QuestId; });
	if (Index == INDEX_NONE)
	{
		return;
	}
	ADASimulationNpc* Body = Escorts[Index].Body.Get();
	Escorts.RemoveAt(Index);
	if (Body)
	{
		Body->SetEscortedBy(nullptr);
	}
	if (Escorts.IsEmpty())
	{
		GetWorld()->GetTimerManager().ClearTimer(EscortTimer);
	}
}

void UDAQuestSubsystem::StepEscorts(float DeltaSeconds)
{
	const FDAQuestRules& Rules = GetRules();
	// By ID: an escort that ends leaves the list, and paying for it reaches other code.
	TArray<int64> Ids;
	for (const FDAActiveEscort& Escort : Escorts)
	{
		Ids.Add(Escort.QuestId);
	}
	for (const int64 QuestId : Ids)
	{
		FDAActiveEscort* Escort = Escorts.FindByPredicate([QuestId](const FDAActiveEscort& E) { return E.QuestId == QuestId; });
		if (!Escort)
		{
			continue;
		}
		ADAPlayerState* Player = Escort->Player.Get();
		UDAQuestComponent* Component = Player ? Player->FindComponentByClass<UDAQuestComponent>() : nullptr;
		const FDAQuest* Quest = Component ? Component->FindServerQuest(QuestId) : nullptr;
		if (!Quest)
		{
			StopEscort(QuestId); // The player left the game: the quest is in their save, the NPC goes home.
			continue;
		}

		ADASimulationNpc* Body = Escort->Body.Get();
		EDAEscortStep Step = EDAEscortStep::GaveUp; // No body, no walk.
		FDAEscortMove Move;
		if (Body && !Body->IsDead() && Body->IsEscorted())
		{
			const FVector NpcAt = Body->GetActorLocation();
			// A player with no pawn (dead, respawning) counts as out of reach, so the NPC waits for them.
			const APawn* Pawn = Player->GetPawn();
			const FVector PlayerAt = Pawn ? Pawn->GetActorLocation() : NpcAt + FVector(Rules.EscortLeashCm + 100.0, 0.0, 0.0);
			Step = FDAEscortLogic::Step(Escort->State, NpcAt, PlayerAt, Quest->DestinationLocation, DeltaSeconds, Rules, Move);
		}

		if (Step == EDAEscortStep::Arrived)
		{
			CompleteEscort(*Player, *Component, QuestId);
			continue;
		}
		if (Step == EDAEscortStep::GaveUp)
		{
			StopEscort(QuestId);
			// If they died on the road the quest is over; otherwise it stays, and talking to them starts it again.
			DropUnneededQuests(*Component);
			if (Component->FindServerQuest(QuestId))
			{
				Component->SendResult(QuestId, EDAQuestResult::EscortStopped);
			}
			RebuildView(*Component);
			continue;
		}

		if (Move.bMove)
		{
			Body->EscortWalkTo(Move.Target, Move.Speed);
		}
		else
		{
			Body->EscortStand();
		}
		const EDAEscortStage Stage = Step == EDAEscortStep::Waiting ? EDAEscortStage::Waiting : EDAEscortStage::Following;
		const int32 Percent = FDAEscortLogic::ProgressPercent(Escort->RouteCm, Body->GetActorLocation(), Quest->DestinationLocation);
		if (Stage != Escort->Stage || Percent != Escort->Percent)
		{
			Escort->Stage = Stage;
			Escort->Percent = Percent;
			RebuildView(*Component);
		}
	}
}

void UDAQuestSubsystem::CompleteEscort(ADAPlayerState& Player, UDAQuestComponent& Component, int64 QuestId)
{
	FDAQuest* Quest = Component.FindServerQuest(QuestId);
	const FDAActiveEscort* Escort = FindEscort(QuestId);
	if (!Quest || !Escort)
	{
		return;
	}
	ADASimulationNpc* Body = Escort->Body.Get();
	Quest->Status = EDAQuestStatus::ReadyToTurnIn;

	const FDAQuestRules& Rules = GetRules();
	if (Quest->Reason == EDAQuestReason::Refuge)
	{
		// They live here now.
		UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
		if (FDANpcRecord* Record = Sim ? Sim->GetMutableLivingNpc(Quest->Giver) : nullptr)
		{
			Record->HomeRegion = Quest->DestinationRegion;
			Record->HomeLocation = Quest->DestinationLocation;
			Record->Needs.Safety = FMath::Max(Record->Needs.Safety, Rules.RefugeArrivalSafety);
			if (Body)
			{
				Body->RefreshHome(*Record);
			}
		}
	}
	else if (Body)
	{
		Body->HoldErrands(Rules.VisitStaySeconds);
	}
	StopEscort(QuestId);

	// The news first, while the log still holds the quest and its reward. Paid on the spot; with a full purse the reward
	// waits in the log and the player turns it in later.
	Component.SendResult(QuestId, EDAQuestResult::EscortArrived);
	const EDAQuestResult Paid = TurnIn(&Player, QuestId);
	if (Paid != EDAQuestResult::Ok)
	{
		Component.SendResult(QuestId, Paid);
		RebuildView(Component);
	}
}

// ---- Dialogue ----

void UDAQuestSubsystem::HandleNpcTalk(ADAPlayerState& Player, FDANpcId Npc)
{
	// The event is global: only this world's players count. The interaction channel already checked range and liveness.
	if (Player.GetWorld() == GetWorld())
	{
		if (UDAQuestComponent* Component = EnsureComponent(&Player))
		{
			// Talking to someone the player has promised to walk is how they set off.
			const EDAQuestResult Escort = StartEscort(&Player, Npc);
			if (Escort != EDAQuestResult::UnknownQuest && Escort != EDAQuestResult::AlreadyTaken)
			{
				const FDAQuest* Quest = Component->GetServerQuests().FindByPredicate([Npc](const FDAQuest& Q)
				{
					return Q.Kind == EDAQuestKind::Escort && Q.Giver == Npc;
				});
				Component->SendResult(Quest ? Quest->QuestId : 0, Escort);
			}
			Component->RequestTalk(Npc);
		}
	}
}

bool UDAQuestSubsystem::BuildDialogue(const ADAPlayerState* Player, FDANpcId Npc, FDADialogueResult& Out) const
{
	UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	const FDANpcRecord* Record = Sim ? Sim->GetSimulation().FindNpc(Npc) : nullptr;
	if (!Player || !Record || !Record->IsAlive())
	{
		return false;
	}
	// The player's lasting person number, so the NPC talks to whoever they remember, across reconnects.
	FDADialogueContext Context(Sim->GetSimulation(), Npc, Sim->GetPlayerPerson(Player));
	// Different words each visit, but repeatable from the log: the seed is the sim hour the player asks in.
	Context.Seed = static_cast<uint64>(Sim->GetSimTimeSeconds() / 3600.0);
	if (const TArray<FDAQuest>* Board = Boards.Find(Record->HomeRegion))
	{
		for (const FDAQuest& Quest : *Board)
		{
			if (Quest.Giver == Npc)
			{
				Context.Offers.Add(Quest);
			}
		}
	}
	for (const FDAActiveEscort& Escort : Escorts)
	{
		const ADASimulationNpc* Body = Escort.Body.Get();
		if (Escort.Player.Get() == Player && Body && Body->GetNpcId() == Npc)
		{
			// The talk that set them off is answered in the same moment.
			Context.EscortTalk = GetWorld()->GetTimeSeconds() - Escort.StartedAt < 0.5 ? EDAEscortTalk::SettingOff : EDAEscortTalk::OnTheRoad;
		}
	}
	const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this);
	Context.ItemName = [Catalog](FName Item) -> FString
	{
		const UDAItemDefinition* Def = Catalog ? Catalog->FindItemDefinition(Item) : nullptr;
		return (Def && !Def->DisplayName.IsEmpty()) ? Def->DisplayName.ToString() : Item.ToString();
	};
	Context.EnemyName = [](FName Enemy) -> FString
	{
		const UDAEnemyDefinition* Def = DAEnemyPresets::FindDefinition(Enemy);
		return (Def && !Def->DisplayName.IsEmpty()) ? Def->DisplayName.ToString() : Enemy.ToString();
	};
	if (const UDAChronicleSubsystem* Chronicle = UDAChronicleSubsystem::GetServer(GetWorld()))
	{
		Context.ChronicleLines = Chronicle->GetRecentStoriesForNpc(Record->HomeRegion, Record->FactionId, 2);
	}
	FDADialogueBuilder::Build(Context, GetDefault<UDAQuestSettings>()->Dialogue, Out);
	Out.NpcTitle = Sim->GetNpcTitle(Npc).ToString();
	return true;
}

// ---- Views ----

void UDAQuestSubsystem::RebuildView(UDAQuestComponent& Component) const
{
	TArray<FDAQuestView> Views;
	for (const FDAQuest& Quest : Component.GetServerQuests())
	{
		Views.Add(MakeView(Quest));
	}
	Component.SetView(MoveTemp(Views));
}

FDAQuestView UDAQuestSubsystem::MakeView(const FDAQuest& Quest) const
{
	FDAQuestView View;
	View.QuestId = Quest.QuestId;
	View.Kind = Quest.Kind;
	View.Status = Quest.Status;
	View.Region = Quest.Region;
	View.Progress = Quest.Progress;
	View.RewardCoins = Quest.RewardCoins;

	const UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	const FDANpcRecord* Giver = Sim ? Sim->GetSimulation().FindNpc(Quest.Giver) : nullptr;
	View.GiverName = (Giver && !Giver->DisplayName.IsEmpty()) ? Giver->DisplayName : TEXT("A local");
	if (Sim)
	{
		View.SimHoursLeft = static_cast<float>(FMath::Max(0.0, Quest.ExpiresSimTime - Sim->GetSimTimeSeconds()) / 3600.0);
	}
	const FString Place = Quest.Region.IsNone() ? FString(TEXT("the area")) : FDAWorldNames::Get().RegionName(Quest.Region);

	if (Quest.Kind == EDAQuestKind::Deliver)
	{
		FString ItemName = Quest.ItemId.ToString();
		if (const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this))
		{
			if (const UDAItemDefinition* Item = Catalog->FindItemDefinition(Quest.ItemId); Item && !Item->DisplayName.IsEmpty())
			{
				ItemName = Item->DisplayName.ToString();
			}
		}
		View.Required = Quest.ItemCount;
		const FString Premise = FDAQuestPremiseCatalog::Get().PickPremise(Quest.Kind, Quest.Reason, static_cast<uint32>(Quest.QuestId));
		const FString Prefix = Premise.IsEmpty() ? FString() : Premise + TEXT(" ");
		if (Quest.Reason == EDAQuestReason::Work)
		{
			const FText Title = Sim ? Sim->GetNpcTitle(Quest.Giver) : FText::GetEmpty();
			const FString Who = Title.IsEmpty() ? View.GiverName : Title.ToString();
			View.Title = FString::Printf(TEXT("Wanted: %d x %s"), Quest.ItemCount, *ItemName);
			View.Description = FString::Printf(TEXT("%s%s has run out and cannot work. Bring %d x %s to their door."), *Prefix, *Who, Quest.ItemCount, *ItemName);
			return View;
		}
		View.Title = FString::Printf(TEXT("Food for %s"), *View.GiverName);
		View.Description = FString::Printf(TEXT("%s%s is hungry and has nothing to eat. Bring %d x %s."), *Prefix, *View.GiverName, Quest.ItemCount, *ItemName);
		return View;
	}

	if (Quest.Kind == EDAQuestKind::Escort)
	{
		const FDANpcRecord* Host = Sim ? Sim->GetSimulation().FindNpc(Quest.DestinationNpc) : nullptr;
		const FString HostName = (Host && !Host->DisplayName.IsEmpty()) ? Host->DisplayName : TEXT("someone they know");
		View.DestinationLocation = Quest.DestinationLocation;
		View.DestinationName = Quest.DestinationRegion.IsNone() ? FString(TEXT("the next town")) : FDAWorldNames::Get().RegionName(Quest.DestinationRegion);
		View.EscortedNpc = Quest.Giver;
		View.AbandonPenalty = FDAQuestLogic::EscortAbandonPenalty(GetRules(), Quest);
		const UDASimulationNpcProxySubsystem* Bodies = UDASimulationNpcProxySubsystem::Get(this);
		const ADASimulationNpc* Body = Bodies ? Bodies->GetProxyActor(Quest.Giver) : nullptr;
		View.EscortedLocation = Body ? Body->GetActorLocation() : (Giver ? Giver->HomeLocation : FVector::ZeroVector);
		if (const FDAActiveEscort* Escort = FindEscort(Quest.QuestId))
		{
			View.EscortStage = Escort->Stage;
			View.Progress = Escort->Percent;
			View.Required = 100;
		}
		if (Quest.Reason == EDAQuestReason::Refuge)
		{
			View.Title = FString::Printf(TEXT("See %s safely to %s"), *View.GiverName, *View.DestinationName);
			View.Description = FString::Printf(TEXT("%s no longer feels safe at home and is leaving for good, to live with %s in %s. Talk to them to set off, then lead the way and stay close."),
				*View.GiverName, *HostName, *View.DestinationName);
		}
		else
		{
			View.Title = FString::Printf(TEXT("Walk %s to %s"), *View.GiverName, *View.DestinationName);
			View.Description = FString::Printf(TEXT("%s wants to visit %s in %s but won't walk the road alone. Talk to them to set off, then lead the way and stay close."),
				*View.GiverName, *HostName, *View.DestinationName);
		}
		return View;
	}

	TArray<FString> Names;
	for (const FName EnemyId : Quest.TargetEnemyIds)
	{
		const UDAEnemyDefinition* Def = DAEnemyPresets::FindDefinition(EnemyId);
		Names.Add(Def && !Def->DisplayName.IsEmpty() ? Def->DisplayName.ToString() : EnemyId.ToString());
	}
	View.Required = Quest.KillsRequired;
	const FString HuntPremise = FDAQuestPremiseCatalog::Get().PickPremise(Quest.Kind, Quest.Reason, static_cast<uint32>(Quest.QuestId));
	const FString HuntPrefix = HuntPremise.IsEmpty() ? FString() : HuntPremise + TEXT(" ");
	if (Quest.Reason == EDAQuestReason::Safety)
	{
		View.Title = FString::Printf(TEXT("Make %s safer"), *Place);
		View.Description = FString::Printf(TEXT("%s%s doesn't feel safe. Defeat %d of: %s."), *HuntPrefix, *View.GiverName, Quest.KillsRequired, *FString::Join(Names, TEXT(", ")));
	}
	else
	{
		View.Title = FString::Printf(TEXT("Answer for the trouble near %s"), *Place);
		View.Description = FString::Printf(TEXT("%s%s has been talking about robbers and killers nearby. Defeat %d of: %s."), *HuntPrefix, *View.GiverName, Quest.KillsRequired, *FString::Join(Names, TEXT(", ")));
	}
	return View;
}

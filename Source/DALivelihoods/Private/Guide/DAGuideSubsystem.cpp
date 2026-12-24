// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Guide/DAGuideSubsystem.h"
#include "Battles/DABattleSoldier.h"
#include "Character/DACharacterComponent.h"
#include "Crafting/DACraftingStation.h"
#include "Crafting/DACraftingTags.h"
#include "DALivelihoods.h"
#include "DAPlayerState.h"
#include "DAQuestComponent.h"
#include "Dungeon/DADungeon.h"
#include "Enemies/DAEnemyCharacter.h"
#include "Enemies/DAEnemyDefinition.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Gathering/DAGatherNode.h"
#include "Guide/DAGuideComponent.h"
#include "Guide/DAGuideLogic.h"
#include "Guide/DAGuideSettings.h"
#include "Items/DAEquipmentComponent.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Loop/DALoopEvents.h"
#include "Market/DAMarketComponent.h"
#include "Market/DAMarketSubsystem.h"
#include "Merchant/DAMerchant.h"
#include "Persistence/DAPersistenceSubsystem.h"
#include "Settlements/DAJobBoard.h"
#include "Settlements/DASettlement.h"
#include "Shops/DAShopSubsystem.h"
#include "SimulationNpc/DASimulationNpc.h"
#include "TimerManager.h"

namespace DAGuideSubsystemPrivate
{
	const FName SectionId(TEXT("DAGuide"));
	/** 1: one byte of steps. 2: that byte, then the record of events, low byte first. */
	constexpr uint32 SectionVersion = 2;

	/** Something that attacks people on sight. */
	bool IsHostile(const ADAEnemyCharacter& Enemy)
	{
		// A battle's soldiers may be on the player's side.
		const UDAEnemyDefinition* Definition = Enemy.IsA<ADABattleSoldier>() ? nullptr : Enemy.GetDefinition();
		return Definition && (!Definition->IsAnimal() || Definition->Animal.Temperament == EDAAnimalTemperament::Aggressive);
	}

	/** Keeps the nearest of the places offered to it. */
	struct FNearestPlace
	{
		FNearestPlace(const FVector& InFrom, double MaxDistance) : From(InFrom), BestDistSq(FMath::Square(MaxDistance)) {}

		void Offer(const FVector& Place)
		{
			const double DistSq = FVector::DistSquared(From, Place);
			if (DistSq <= BestDistSq)
			{
				BestDistSq = DistSq;
				Best = Place;
			}
		}

		FVector From;
		double BestDistSq;
		TOptional<FVector> Best;
	};

	bool IsInTown(const ADASettlement* Town, const FVector& Location)
	{
		return Town && FVector::DistSquared2D(Town->GetActorLocation(), Location) <= FMath::Square(static_cast<double>(Town->GetRadius()));
	}
}

bool UDAGuideSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && World->GetNetMode() != NM_Client && Super::ShouldCreateSubsystem(Outer);
}

void UDAGuideSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	PostLoginHandle = FGameModeEvents::OnGameModePostLoginEvent().AddUObject(this, &UDAGuideSubsystem::HandlePostLogin);

	// Registered now rather than at begin play: a listen-server host logs in before the world begins play.
	UDAPersistenceSubsystem* Persistence = Collection.InitializeDependency<UDAPersistenceSubsystem>();
	if (!Persistence)
	{
		return;
	}
	TWeakObjectPtr<UDAGuideSubsystem> WeakThis(this);
	Persistence->RegisterPlayerSection(DAGuideSubsystemPrivate::SectionId, DAGuideSubsystemPrivate::SectionVersion,
		[](const APlayerState& Player, TArray<uint8>& OutData)
		{
			const UDAGuideComponent* Guide = Player.FindComponentByClass<UDAGuideComponent>();
			if (!Guide || (Guide->GetProgress() == 0 && Guide->GetEvents() == 0))
			{
				return false;
			}
			const uint16 Events = Guide->GetEvents();
			OutData = { Guide->GetProgress(), static_cast<uint8>(Events & 0xFF), static_cast<uint8>(Events >> 8) };
			return true;
		},
		[WeakThis](APlayerState& Player, uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError)
		{
			UDAGuideSubsystem* Self = WeakThis.Get();
			UDAGuideComponent* Guide = Self ? Self->EnsureComponent(&Player) : nullptr;
			if (!Guide)
			{
				OutError = TEXT("guide: the subsystem is gone");
				return false;
			}
			// Refusing a section locks the player out of trading and saving. Hints are not worth that: start them over.
			if (SavedVersion == 1 && Data.Num() == 1)
			{
				Guide->ServerRestore(Data[0], FDAGuideHints::FromProgress(Data[0]));
				return true;
			}
			if (SavedVersion != DAGuideSubsystemPrivate::SectionVersion || Data.Num() != 3)
			{
				UE_LOG(LogDALivelihoods, Warning, TEXT("Guide: progress of %s is unreadable (version %u, %d bytes); starting it over"),
					*Player.GetPlayerName(), SavedVersion, Data.Num());
				return true;
			}
			Guide->ServerRestore(Data[0], static_cast<uint16>(Data[1] | (Data[2] << 8)));
			return true;
		});
}

void UDAGuideSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	const UDAGuideSettings* Settings = GetDefault<UDAGuideSettings>();
	if (!Settings->bEnabled)
	{
		return;
	}
	TalkHandle = ADASimulationNpc::OnTalkNative.AddUObject(this, &UDAGuideSubsystem::HandleNpcTalk);
	InteractHandle = UDAInteractionComponent::OnServerInteractedNative.AddUObject(this, &UDAGuideSubsystem::HandleInteracted);
	SoldHandle = FDALoopServerEvents::OnPlayerSold().AddUObject(this, &UDAGuideSubsystem::HandleSold);
	KilledHandle = ADAEnemyCharacter::OnEnemyKilledNative.AddUObject(this, &UDAGuideSubsystem::HandleEnemyKilled);
	if (UDAMarketSubsystem* Markets = UDAMarketSubsystem::GetServer(this))
	{
		MarketHandle = Markets->OnTradeExecuted.AddUObject(this, &UDAGuideSubsystem::HandleMarketTrade);
	}
	InWorld.GetTimerManager().SetTimer(CheckTimer, this, &UDAGuideSubsystem::CheckPlayers, FMath::Max(0.2f, Settings->CheckSeconds), true);
}

void UDAGuideSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(CheckTimer);
	}
	FGameModeEvents::OnGameModePostLoginEvent().Remove(PostLoginHandle);
	ADASimulationNpc::OnTalkNative.Remove(TalkHandle);
	UDAInteractionComponent::OnServerInteractedNative.Remove(InteractHandle);
	FDALoopServerEvents::OnPlayerSold().Remove(SoldHandle);
	ADAEnemyCharacter::OnEnemyKilledNative.Remove(KilledHandle);
	if (UDAMarketSubsystem* Markets = UDAMarketSubsystem::GetServer(this))
	{
		Markets->OnTradeExecuted.Remove(MarketHandle);
	}
	Super::Deinitialize();
}

UDAGuideComponent* UDAGuideSubsystem::EnsureComponent(APlayerState* PlayerState)
{
	ADAPlayerState* Player = Cast<ADAPlayerState>(PlayerState);
	if (!Player)
	{
		return nullptr;
	}
	if (UDAGuideComponent* Existing = Player->FindComponentByClass<UDAGuideComponent>())
	{
		return Existing;
	}
	UDAGuideComponent* Guide = NewObject<UDAGuideComponent>(Player, TEXT("GuideComponent"));
	Guide->SetIsReplicated(true);
	Guide->RegisterComponent();
	Guide->ServerStart(*Player);
	return Guide;
}

void UDAGuideSubsystem::HandlePostLogin(AGameModeBase* GameMode, APlayerController* Controller)
{
	// The event is global: only this world's logins count.
	if (GameMode && GameMode->GetWorld() == GetWorld())
	{
		EnsureComponent(Controller ? Controller->PlayerState.Get() : nullptr);
	}
}

void UDAGuideSubsystem::HandleNpcTalk(ADAPlayerState& Player, FDANpcId Npc)
{
	const UDAShopSubsystem* Shops = Player.GetWorld() == GetWorld() ? UDAShopSubsystem::Get(this) : nullptr;
	if (Shops && Shops->IsShopkeeper(Npc))
	{
		if (UDAGuideComponent* Guide = Player.FindComponentByClass<UDAGuideComponent>())
		{
			Guide->ServerMarkDone(EDAGuideStep::Shopkeeper);
		}
	}
}

void UDAGuideSubsystem::HandleInteracted(ADAPlayerState& Player, AActor& Target, EDAInteractResult Result)
{
	if (Result != EDAInteractResult::Ok || Player.GetWorld() != GetWorld() || !Target.IsA<ADAGatherNode>())
	{
		return;
	}
	if (UDAGuideComponent* Guide = Player.FindComponentByClass<UDAGuideComponent>())
	{
		Guide->ServerMarkDone(EDAGuideStep::Gather);
		Guide->ServerNoteEvent(EDAGuideEvent::Harvested);
	}
}

void UDAGuideSubsystem::HandleSold(ADAPlayerState& Player)
{
	UDAGuideComponent* Guide = Player.GetWorld() == GetWorld() ? Player.FindComponentByClass<UDAGuideComponent>() : nullptr;
	if (Guide)
	{
		Guide->ServerNoteEvent(EDAGuideEvent::Sold);
	}
}

void UDAGuideSubsystem::HandleMarketTrade(FName RegionId, const FDAMarketFill& Fill)
{
	const AGameStateBase* GameState = Fill.Seller.Kind == EDATraderKind::Player && GetWorld() ? GetWorld()->GetGameState() : nullptr;
	if (!GameState)
	{
		return;
	}
	for (APlayerState* PlayerState : GameState->PlayerArray)
	{
		ADAPlayerState* Player = Cast<ADAPlayerState>(PlayerState);
		const UDAMarketComponent* Market = Player ? Player->GetMarketComponent() : nullptr;
		if (Market && Market->GetTraderId() == Fill.Seller)
		{
			HandleSold(*Player);
			return;
		}
	}
}

void UDAGuideSubsystem::HandleEnemyKilled(const FDAEnemyKillEvent& Kill)
{
	const ADAEnemyCharacter* Enemy = Kill.Enemy.Get();
	if (!Enemy || Enemy->GetWorld() != GetWorld() || !DAGuideSubsystemPrivate::IsHostile(*Enemy))
	{
		return;
	}
	for (const TWeakObjectPtr<ADAPlayerState>& Participant : Kill.Participants)
	{
		if (UDAGuideComponent* Guide = Participant.IsValid() ? Participant->FindComponentByClass<UDAGuideComponent>() : nullptr)
		{
			Guide->ServerNoteEvent(EDAGuideEvent::HostileKilled);
		}
	}
}

void UDAGuideSubsystem::CheckPlayers()
{
	const AGameStateBase* GameState = GetWorld() ? GetWorld()->GetGameState() : nullptr;
	if (!GameState)
	{
		return;
	}
	const bool bAskForHomeland = GetDefault<UDAGuideSettings>()->bAskForHomeland;
	for (APlayerState* PlayerState : GameState->PlayerArray)
	{
		ADAPlayerState* Player = Cast<ADAPlayerState>(PlayerState);
		UDAGuideComponent* Guide = EnsureComponent(Player);
		const APawn* Pawn = Guide ? Player->GetPawn() : nullptr;
		if (!Pawn)
		{
			continue;
		}
		const bool bWasGuiding = Guide->IsActive();
		if (!FDAGuideLogic::IsFinished(Guide->GetProgress(), bAskForHomeland))
		{
			CheckPlayer(*Player, *Guide);
		}
		if (bWasGuiding)
		{
			CheckEvents(*Player, *Pawn, *Guide);
		}
		Guide->ServerSetGuiding(true); // The first-time hints outlast the steps.
	}
}

void UDAGuideSubsystem::CheckPlayer(ADAPlayerState& Player, UDAGuideComponent& Guide) const
{
	using namespace DAGuideSubsystemPrivate;

	const APawn* Pawn = Player.GetPawn();
	if (!Pawn)
	{
		return;
	}

	const UDACharacterComponent* Character = Player.GetCharacterComponent();
	if (Character && Character->HasCharacter())
	{
		Guide.ServerMarkDone(EDAGuideStep::Homeland);
	}
	// Boards and dialogue both end in the quest log, and a saved log counts too.
	const UDAQuestComponent* Quests = Player.FindComponentByClass<UDAQuestComponent>();
	if (Quests && !Quests->GetServerQuests().IsEmpty())
	{
		Guide.ServerMarkDone(EDAGuideStep::Job);
	}
	if (!FDAGuideLogic::IsDone(Guide.GetProgress(), EDAGuideStep::SetOut))
	{
		const FVector Here = Pawn->GetActorLocation();
		const ADASettlement* Town = ADASettlement::FindNearest(this, Here);
		const bool bInTown = IsInTown(Town, Here);
		if (!Guide.WokeAt.IsSet())
		{
			Guide.WokeAt = Here;
			Guide.bWokeInTown = bInTown;
		}
		if (FDAGuideLogic::HasSetOut(Guide.WokeAt.GetValue(), Here, GetDefault<UDAGuideSettings>()->SetOutDistance, Guide.bWokeInTown, Town != nullptr, bInTown))
		{
			Guide.ServerMarkDone(EDAGuideStep::SetOut);
		}
	}

	const EDAGuideStep Step = Guide.GetCurrentStep();
	// Someone who woke in town is only asked to look around, so there is nothing to point at.
	const bool bPoint = Step != EDAGuideStep::SetOut || !Guide.bWokeInTown;
	Guide.ServerSetPointer(bPoint ? FindPlaceFor(Step, Player, *Pawn) : TOptional<FVector>());
	Guide.ServerSetGuiding(true);
}

void UDAGuideSubsystem::CheckEvents(const ADAPlayerState& Player, const APawn& Pawn, UDAGuideComponent& Guide) const
{
	using namespace DAGuideSubsystemPrivate;

	const UDAGuideSettings* Settings = GetDefault<UDAGuideSettings>();
	if (!Settings->bEventHints)
	{
		return;
	}
	UWorld* World = GetWorld();
	const FVector Here = Pawn.GetActorLocation();
	const FVector Eyes = Pawn.GetPawnViewLocation();
	const FVector Look = Pawn.GetViewRotation().Vector();
	auto IsNew = [&Guide](EDAGuideEvent Event) { return !FDAGuideHints::Has(Guide.GetEvents(), Event); };

	Guide.ServerNoteEvent(EDAGuideEvent::Woke);

	if (IsNew(EDAGuideEvent::ReachedTown) && IsInTown(ADASettlement::FindNearest(this, Here), Here))
	{
		Guide.ServerNoteEvent(EDAGuideEvent::ReachedTown);
	}

	if (IsNew(EDAGuideEvent::WeaponEquipped))
	{
		// New players wake with an axe in hand, which they did not choose.
		const UDAEquipmentComponent* Equipment = Player.GetEquipmentComponent();
		const FName Wielded = Equipment ? Equipment->GetWieldedWeaponItem() : NAME_None;
		if (!Guide.FirstWeapon.IsSet())
		{
			Guide.FirstWeapon = Wielded;
		}
		else if (!Wielded.IsNone() && Wielded != Guide.FirstWeapon.GetValue())
		{
			Guide.ServerNoteEvent(EDAGuideEvent::WeaponEquipped);
		}
	}

	if (IsNew(EDAGuideEvent::HostileSeen))
	{
		for (TActorIterator<ADAEnemyCharacter> It(World); It; ++It)
		{
			const FVector There = It->GetActorLocation();
			if (It->IsDead() || !FDAGuideHints::IsInView(Eyes, Look, There, Settings->HostileSightDistance, Settings->SightHalfAngle) || !IsHostile(**It))
			{
				continue;
			}
			FCollisionQueryParams Params(SCENE_QUERY_STAT(DAGuideSight), false, &Pawn);
			Params.AddIgnoredActor(*It);
			if (!World->LineTraceTestByChannel(Eyes, There, ECC_Visibility, Params))
			{
				Guide.ServerNoteEvent(EDAGuideEvent::HostileSeen);
				break;
			}
		}
	}

	if (IsNew(EDAGuideEvent::DungeonSeen))
	{
		bool bAny = false;
		bool bSeen = false;
		auto Offer = [&](const FVector& Entrance)
		{
			bAny = true;
			bSeen = bSeen || FDAGuideHints::IsInView(Eyes, Look, Entrance, Settings->DungeonSightDistance, Settings->SightHalfAngle);
		};
		for (TActorIterator<ADADungeon> It(World); It; ++It)
		{
			for (const FVector& Entrance : It->GetMarkerLocations(EDADungeonMarkerKind::Entrance))
			{
				Offer(Entrance);
			}
		}
		for (const TSoftClassPtr<AActor>& EntranceClass : Settings->DungeonEntranceClasses)
		{
			// Get, not load: if one is placed on this map, its class is in memory already.
			if (UClass* Class = EntranceClass.Get())
			{
				for (TActorIterator<AActor> It(World, Class); It; ++It)
				{
					Offer(It->GetActorLocation());
				}
			}
		}
		Guide.ServerSetUnreachable(bAny ? 0 : FDAGuideHints::Bit(EDAGuideEvent::DungeonSeen));
		if (bSeen)
		{
			Guide.ServerNoteEvent(EDAGuideEvent::DungeonSeen);
		}
	}
}

TOptional<FVector> UDAGuideSubsystem::FindPlaceFor(EDAGuideStep Step, const ADAPlayerState& Player, const APawn& Pawn) const
{
	UWorld* World = GetWorld();
	DAGuideSubsystemPrivate::FNearestPlace Nearest(Pawn.GetActorLocation(), GetDefault<UDAGuideSettings>()->MaxPointDistance);
	switch (Step)
	{
	case EDAGuideStep::SetOut:
		if (const ADASettlement* Town = ADASettlement::FindNearest(this, Pawn.GetActorLocation()))
		{
			Nearest.Offer(Town->GetActorLocation());
		}
		break;

	case EDAGuideStep::Shopkeeper:
		for (TActorIterator<ADAMerchant> It(World); It; ++It)
		{
			Nearest.Offer(It->GetActorLocation());
		}
		for (TActorIterator<ADASimulationNpc> It(World); It; ++It)
		{
			if (It->KeepsShop() && It->CanTalk() && !It->IsDead())
			{
				Nearest.Offer(It->GetActorLocation());
			}
		}
		break;

	case EDAGuideStep::Gather:
	{
		// Only what they can work with what is in their hand, so a new axe is not sent to a rock.
		const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this);
		const UDAEquipmentComponent* Equipment = Player.GetEquipmentComponent();
		const FName Wielded = Equipment ? Equipment->GetWieldedWeaponItem() : NAME_None;
		if (Catalog)
		{
			for (TActorIterator<ADAGatherNode> It(World); It; ++It)
			{
				if (It->GetChargesLeft() > 0 && FDAGatherLogic::HasTool(*Catalog, Wielded, It->GetRules().RequiredTool))
				{
					Nearest.Offer(It->GetActorLocation());
				}
			}
		}
		break;
	}

	case EDAGuideStep::Craft:
		// The first log saws into planks at a workbench; every other station needs more than a new player carries.
		for (TActorIterator<ADACraftingStation> It(World); It; ++It)
		{
			if (FDACraftingRules::StationServes(It->GetStationTag(), DACraftingTags::Station_Workbench))
			{
				Nearest.Offer(It->GetActorLocation());
			}
		}
		break;

	case EDAGuideStep::Job:
		for (TActorIterator<ADAJobBoard> It(World); It; ++It)
		{
			Nearest.Offer(It->GetActorLocation());
		}
		break;

	case EDAGuideStep::Homeland:
	case EDAGuideStep::Count:
		break;
	}
	return Nearest.Best;
}

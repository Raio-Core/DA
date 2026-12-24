// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Guide/DAGuideSubsystem.h"
#include "Character/DACharacterComponent.h"
#include "Crafting/DACraftingStation.h"
#include "Crafting/DACraftingTags.h"
#include "DALivelihoods.h"
#include "DAPlayerState.h"
#include "DAQuestComponent.h"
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
	constexpr uint32 SectionVersion = 1;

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
			if (!Guide || Guide->GetProgress() == 0)
			{
				return false;
			}
			OutData = { Guide->GetProgress() };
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
			if (SavedVersion != DAGuideSubsystemPrivate::SectionVersion || Data.Num() != 1)
			{
				UE_LOG(LogDALivelihoods, Warning, TEXT("Guide: progress of %s is unreadable (version %u, %d bytes); starting it over"),
					*Player.GetPlayerName(), SavedVersion, Data.Num());
				return true;
			}
			Guide->ServerRestore(Data[0]);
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
		if (Guide && !FDAGuideLogic::IsFinished(Guide->GetProgress(), bAskForHomeland))
		{
			CheckPlayer(*Player, *Guide);
		}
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

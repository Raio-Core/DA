// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Dungeon/DADungeonGate.h"
#include "Chat/DAChatSubsystem.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DAEncounters.h"
#include "DAPlayerState.h"
#include "Dungeon/DADungeon.h"
#include "Dungeon/DADungeonInstances.h"
#include "Dungeon/DADungeonKinds.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "DADungeonGate"

namespace DADungeonGatePrivate
{
	const TCHAR* CubePath = TEXT("/Engine/BasicShapes/Cube.Cube");
	/** Fills the hole of a DoorWall: 230 wide and 331 high. The engine cube is 100 wide with its pivot in the middle. */
	const FTransform SlabTransform(FQuat::Identity, FVector(0.0, 0.0, 165.5), FVector(0.3, 2.3, 3.31));

	void SetUpMesh(UStaticMeshComponent& Mesh)
	{
		Mesh.SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	}

	FText Explain(EDADungeonEntryResult Result, const FDADungeonPartyRules& Rules, const FDADungeonLockedOut& Locked)
	{
		switch (Result)
		{
		case EDADungeonEntryResult::NotInParty:
			return FText::Format(LOCTEXT("NotInParty", "This gate opens only to a party of at least {0}."), Rules.MinPartySize);
		case EDADungeonEntryResult::NotLeader:
			return LOCTEXT("NotLeader", "Only your party's leader can open this gate.");
		case EDADungeonEntryResult::TooFewNearby:
			return FText::Format(LOCTEXT("TooFew", "At least {0} of your party must stand at the gate."), Rules.MinPartySize);
		case EDADungeonEntryResult::TooMany:
			return FText::Format(LOCTEXT("TooMany", "No more than {0} may go in."), Rules.GetMaxInside());
		case EDADungeonEntryResult::AlreadyStarted:
			return LOCTEXT("AlreadyStarted", "Your party has gone in, and the gate is shut behind them.");
		case EDADungeonEntryResult::InUse:
			return LOCTEXT("InUse", "Another party is inside.");
		case EDADungeonEntryResult::LockedOut:
			return FText::Format(LOCTEXT("LockedOut", "{0} helped slay the master of this place not long ago and must wait {1}."),
				FText::FromString(Locked.Player), DADungeonLockout::DescribeTime(Locked.SecondsLeft));
		default:
			return LOCTEXT("Failed", "The gate will not move.");
		}
	}

	void AskServer(APawn* Interactor, AActor* Target)
	{
		if (UDAInteractionComponent* Interaction = UDAInteractionComponent::FindFor(Interactor))
		{
			Interaction->RequestInteract(Target);
		}
	}
}

EDADungeonEntryResult FDADungeonPartyRules::Check(const FDADungeonEntryRequest& Request) const
{
	if (!Request.bInParty && MinPartySize > 1)
	{
		return EDADungeonEntryResult::NotInParty;
	}
	if (Request.bOpen && !bMembersMayFollow)
	{
		return EDADungeonEntryResult::AlreadyStarted;
	}
	if (!Request.bOpen)
	{
		if (Request.bInParty && bOnlyLeaderOpens && !Request.bLeader)
		{
			return EDADungeonEntryResult::NotLeader;
		}
		if (Request.Nearby < MinPartySize)
		{
			return EDADungeonEntryResult::TooFewNearby;
		}
	}
	return Request.Inside + Request.Nearby > GetMaxInside() ? EDADungeonEntryResult::TooMany : EDADungeonEntryResult::Ok;
}

// ---- The gate in the world ----

ADADungeonGate::ADADungeonGate()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	NetDormancy = DORM_DormantAll;
	DungeonClass = ADADungeon::StaticClass();
	DungeonName = LOCTEXT("DefaultName", "the barrow");

	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(GetRootComponent());
	DADungeonGatePrivate::SetUpMesh(*Mesh);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(DADungeonGatePrivate::CubePath);
	Mesh->SetStaticMesh(CubeFinder.Object);
	Mesh->SetRelativeTransform(DADungeonGatePrivate::SlabTransform);
}

void ADADungeonGate::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyMesh(*Mesh, GateMesh, GateMeshTransform);
}

void ADADungeonGate::ApplyMesh(UStaticMeshComponent& Component, UStaticMesh* NewMesh, const FTransform& MeshTransform)
{
	Component.SetStaticMesh(NewMesh ? NewMesh : LoadObject<UStaticMesh>(nullptr, DADungeonGatePrivate::CubePath));
	Component.SetRelativeTransform(NewMesh ? MeshTransform : DADungeonGatePrivate::SlabTransform);
}

FTransform ADADungeonGate::GetFallbackReturn() const
{
	const FRotator Facing(0.0, GetActorRotation().Yaw, 0.0);
	return FTransform(Facing, GetActorLocation() + Facing.RotateVector(FVector(300.0, 0.0, 100.0)));
}

FText ADADungeonGate::GetInteractionPrompt(const APawn* Interactor) const
{
	const int32 Min = PartyRules.MinPartySize;
	const int32 Max = PartyRules.GetMaxInside();
	if (Max <= 1)
	{
		return FText::Format(LOCTEXT("EnterAlone", "Enter {0}"), DungeonName);
	}
	return Min >= Max
		? FText::Format(LOCTEXT("EnterExact", "Enter {0} (party of {1})"), DungeonName, Max)
		: FText::Format(LOCTEXT("EnterRange", "Enter {0} (party of {1} to {2})"), DungeonName, Min, Max);
}

void ADADungeonGate::OnInteractLocal(APawn* Interactor)
{
	DADungeonGatePrivate::AskServer(Interactor, this);
}

EDAInteractResult ADADungeonGate::ServerInteract(ADAPlayerState& Player, APawn& Pawn)
{
	UDADungeonInstanceSubsystem* Dungeons = UDADungeonInstanceSubsystem::Get(this);
	FDADungeonLockedOut Locked;
	const EDADungeonEntryResult Result = Dungeons ? Dungeons->Enter(*this, Player, &Locked) : EDADungeonEntryResult::Failed;
	if (Result == EDADungeonEntryResult::Ok)
	{
		return EDAInteractResult::Ok;
	}
	if (UDAChatSubsystem* Chat = GetWorld()->GetSubsystem<UDAChatSubsystem>())
	{
		Chat->SendSystemMessage(&Player, DADungeonGatePrivate::Explain(Result, PartyRules, Locked).ToString());
	}
	return EDAInteractResult::Refused;
}

// ---- The way out ----

ADADungeonExit::ADADungeonExit()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	NetDormancy = DORM_DormantAll;

	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	Blocker = CreateDefaultSubobject<UBoxComponent>(TEXT("Blocker"));
	Blocker->SetupAttachment(GetRootComponent());
	// As wide and high as a cell, so it also closes an arch.
	Blocker->SetBoxExtent(FVector(20.0, 200.0, 200.0));
	Blocker->SetRelativeLocation(FVector(0.0, 0.0, 200.0));
	Blocker->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(GetRootComponent());
	DADungeonGatePrivate::SetUpMesh(*Mesh);
}

void ADADungeonExit::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADADungeonExit, ShownMesh);
	DOREPLIFETIME(ADADungeonExit, ShownMeshTransform);
	DOREPLIFETIME(ADADungeonExit, InteractionRange);
}

ADADungeonExit* ADADungeonExit::Spawn(UWorld& World, const FTransform& Transform, const ADADungeonGate& Gate)
{
	ADADungeonExit* Exit = World.SpawnActorDeferred<ADADungeonExit>(StaticClass(), Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Exit)
	{
		Exit->ShownMesh = Gate.ExitMesh ? Gate.ExitMesh : Gate.GateMesh;
		Exit->ShownMeshTransform = Gate.ExitMesh ? Gate.ExitMeshTransform : Gate.GateMeshTransform;
		Exit->InteractionRange = Gate.InteractionRange;
		Exit->FinishSpawning(Transform);
	}
	return Exit;
}

void ADADungeonExit::BeginPlay()
{
	Super::BeginPlay();
	OnRep_Mesh();
}

void ADADungeonExit::OnRep_Mesh()
{
	ADADungeonGate::ApplyMesh(*Mesh, ShownMesh, ShownMeshTransform);
}

FText ADADungeonExit::GetInteractionPrompt(const APawn* Interactor) const
{
	return LOCTEXT("Leave", "Leave");
}

void ADADungeonExit::OnInteractLocal(APawn* Interactor)
{
	DADungeonGatePrivate::AskServer(Interactor, this);
}

EDAInteractResult ADADungeonExit::ServerInteract(ADAPlayerState& Player, APawn& Pawn)
{
	UDADungeonInstanceSubsystem* Dungeons = UDADungeonInstanceSubsystem::Get(this);
	return Dungeons && Dungeons->Leave(*this, Player, Pawn) ? EDAInteractResult::Ok : EDAInteractResult::InvalidTarget;
}

#if !UE_BUILD_SHIPPING
namespace DADungeonGateConsole
{
	void Place(const TArray<FString>& Args, UWorld* World)
	{
		const APlayerController* Player = World ? World->GetFirstPlayerController() : nullptr;
		const APawn* Pawn = Player ? Player->GetPawn() : nullptr;
		if (!Pawn || World->GetNetMode() == NM_Client)
		{
			return;
		}
		const FRotator Ahead(0.0, Pawn->GetActorRotation().Yaw, 0.0);
		const FVector Floor = Pawn->GetActorLocation() - FVector(0.0, 0.0, Pawn->GetSimpleCollisionHalfHeight());
		// Facing the player.
		const FTransform Transform(Ahead + FRotator(0.0, 180.0, 0.0), Floor + Ahead.RotateVector(FVector(300.0, 0.0, 0.0)));
		TArray<FString> Numbers;
		const TSubclassOf<ADADungeonGate> GateClass = DADungeonKinds::GateFor(DADungeonKinds::TakeKind(Args, Numbers));
		ADADungeonGate* Gate = World->SpawnActorDeferred<ADADungeonGate>(GateClass, Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (Gate)
		{
			Gate->PartyRules.MinPartySize = Numbers.Num() > 0 ? FMath::Max(1, FCString::Atoi(*Numbers[0])) : 1;
			Gate->SeedOverride = Numbers.Num() > 1 ? FCString::Atoi(*Numbers[1]) : 0;
			Gate->FinishSpawning(Transform);
		}
	}

	FAutoConsoleCommandWithWorldAndArgs PlaceCommand(TEXT("DA.Dungeon.Gate"),
		TEXT("Server: puts a dungeon gate in front of the first player. Optional: barrow, hideout or warren, smallest party (1), seed (0 = new each time)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Place));
}
#endif

#undef LOCTEXT_NAMESPACE

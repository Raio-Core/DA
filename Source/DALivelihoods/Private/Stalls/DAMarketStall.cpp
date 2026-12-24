// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Stalls/DAMarketStall.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DAPlayerState.h"
#include "Engine/StaticMesh.h"
#include "Misc/PackageName.h"
#include "Net/UnrealNetwork.h"
#include "Settlements/DASettlement.h"
#include "Stalls/DAEconomySettings.h"
#include "Stalls/DAStallSubsystem.h"
#include "UObject/ConstructorHelpers.h"

ADAMarketStall::ADAMarketStall()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	// Sleeps between changes; SetStallNumber and SetKeepers wake it.
	NetDormancy = DORM_DormantAll;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetCollisionProfileName(TEXT("BlockAll"));
	// An engine shape until ApplyMesh finds a real one, so the stall can always be seen and used.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaceholderMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (PlaceholderMesh.Succeeded())
	{
		Mesh->SetStaticMesh(PlaceholderMesh.Object);
		Mesh->SetRelativeScale3D(FVector(1.f, 2.f, 1.f));
		Mesh->SetRelativeLocation(FVector(0.f, 0.f, 50.f));
	}
}

void ADAMarketStall::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADAMarketStall, Town);
	DOREPLIFETIME(ADAMarketStall, StallNumber);
	DOREPLIFETIME(ADAMarketStall, Keepers);
}

void ADAMarketStall::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority())
	{
		FindTown();
		if (UDAStallSubsystem* Stalls = UDAStallSubsystem::Get(this))
		{
			Stalls->RegisterStall(*this);
		}
	}
	ApplyMesh();
}

void ADAMarketStall::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UDAStallSubsystem* Stalls = HasAuthority() ? UDAStallSubsystem::Get(this) : nullptr)
	{
		Stalls->UnregisterStall(*this);
	}
	Super::EndPlay(EndPlayReason);
}

bool ADAMarketStall::FindTown()
{
	if (Town.IsNone())
	{
		const ADASettlement* Settlement = ADASettlement::FindNearest(this, GetActorLocation());
		Town = Settlement ? Settlement->GetRegion() : NAME_None;
		FlushNetDormancy();
	}
	return !Town.IsNone();
}

void ADAMarketStall::SetStallNumber(int32 Number)
{
	if (HasAuthority() && StallNumber != Number)
	{
		StallNumber = Number;
		FlushNetDormancy();
		ApplyMesh();
	}
}

void ADAMarketStall::SetKeepers(const TArray<FString>& Names)
{
	if (HasAuthority() && Keepers != Names)
	{
		Keepers = Names;
		FlushNetDormancy();
		OnRep_Keepers();
	}
}

void ADAMarketStall::OnRep_StallNumber()
{
	ApplyMesh();
}

void ADAMarketStall::OnRep_Keepers()
{
	OnKeepersChanged.Broadcast();
}

void ADAMarketStall::ApplyMesh()
{
	if (!bUseSettingsMesh)
	{
		return;
	}
	TArray<TSoftObjectPtr<UStaticMesh>> Installed;
	for (const TSoftObjectPtr<UStaticMesh>& Look : GetDefault<UDAEconomySettings>()->StallMeshes)
	{
		if (!Look.IsNull() && FPackageName::DoesPackageExist(Look.ToSoftObjectPath().GetLongPackageName()))
		{
			Installed.Add(Look);
		}
	}
	UStaticMesh* Look = Installed.IsEmpty() ? nullptr : Installed[FMath::Max(0, StallNumber) % Installed.Num()].LoadSynchronous();
	if (!Look)
	{
		return;
	}
	Mesh->SetStaticMesh(Look);
	// Wherever the pack put the pivot, the stall stands centred on the actor with its feet on the ground.
	const FBox Box = Look->GetBoundingBox();
	const FVector Centre = Box.GetCenter();
	Mesh->SetRelativeScale3D(FVector::OneVector);
	Mesh->SetRelativeLocation(FVector(-Centre.X, -Centre.Y, -Box.Min.Z));
}

FText ADAMarketStall::GetInteractionPrompt(const APawn* Interactor) const
{
	if (Keepers.IsEmpty())
	{
		return NSLOCTEXT("DALivelihoods", "StallPromptEmpty", "Browse the market");
	}
	return FText::Format(NSLOCTEXT("DALivelihoods", "StallPrompt", "Browse the market ({0})"), FText::FromString(FString::Join(Keepers, TEXT(", "))));
}

void ADAMarketStall::OnInteractLocal(APawn* Interactor)
{
	if (UDAInteractionComponent* Interaction = UDAInteractionComponent::FindFor(Interactor))
	{
		Interaction->RequestInteract(this);
	}
}

EDAInteractResult ADAMarketStall::ServerInteract(ADAPlayerState& Player, APawn& Pawn)
{
	UDAStallSubsystem* Stalls = UDAStallSubsystem::Get(this);
	return Stalls && Stalls->OpenFor(Player, *this) ? EDAInteractResult::Ok : EDAInteractResult::NotAvailable;
}

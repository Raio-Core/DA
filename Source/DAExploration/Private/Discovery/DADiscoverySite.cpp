// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Discovery/DADiscoverySite.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DAExplorationSettings.h"
#include "DAPlayerState.h"
#include "Discovery/DADiscoveryComponent.h"
#include "Discovery/DADiscoveryLogic.h"
#include "Discovery/DADiscoverySubsystem.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Pawn.h"
#include "Net/UnrealNetwork.h"

#define LOCTEXT_NAMESPACE "DADiscoverySite"

namespace DADiscoverySitePrivate
{
	FText Verb(const FDADiscoveryPlace& Place)
	{
		if (Place.bDig)
		{
			return LOCTEXT("Dig", "Dig at {0}");
		}
		switch (Place.Kind)
		{
		case EDADiscoveryKind::Lookout: return LOCTEXT("Look", "Look out from {0}");
		case EDADiscoveryKind::Record:  return LOCTEXT("Read", "Read {0}");
		case EDADiscoveryKind::Keep:
		case EDADiscoveryKind::Cache:   return LOCTEXT("Search", "Search {0}");
		default:                        return LOCTEXT("Study", "Study {0}");
		}
	}
}

ADADiscoverySite::ADADiscoverySite()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetNetUpdateFrequency(1.f);
	SetNetCullDistanceSquared(FMath::Square(30000.f));

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetCollisionProfileName(TEXT("BlockAll"));
}

void ADADiscoverySite::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADADiscoverySite, SiteId);
}

void ADADiscoverySite::BeginPlay()
{
	Super::BeginPlay();
	SetNetCullDistanceSquared(FMath::Square(GetDefault<UDAExplorationSettings>()->VisibleMetres * 100.f));
	ApplyLook();
	if (HasAuthority())
	{
		if (UDADiscoverySubsystem* Discoveries = UDADiscoverySubsystem::Get(this))
		{
			Discoveries->RegisterSite(*this);
		}
	}
}

void ADADiscoverySite::OnRep_SiteId()
{
	ApplyLook();
}

void ADADiscoverySite::ApplyLook()
{
	const FDADiscoveryPlace* Place = FDADiscoveryCatalog::Get().FindPlace(SiteId);
	if (!Place)
	{
		return;
	}
	const UDAExplorationSettings* Settings = GetDefault<UDAExplorationSettings>();
	const FDADiscoveryLook* Look = Place->bBuilt ? &Settings->BuiltLook : Settings->FindLook(Place->Kind);
	if (!bKeepOwnMesh && Look)
	{
		// Needed on the server too: the marker blocks movement there.
		if (UStaticMesh* Shape = Look->Mesh.LoadSynchronous())
		{
			Mesh->SetStaticMesh(Shape);
		}
		Mesh->SetRelativeScale3D(Look->Scale);
		Mesh->SetRelativeLocation(FVector(0.0, 0.0, Look->PivotHeight));
	}
	OnSiteReady(Place->Kind);
}

FText ADADiscoverySite::GetInteractionPrompt(const APawn* Interactor) const
{
	// No journal line means this player has no reason to look twice at it (a hidden place without its riddle).
	const FDADiscoveryPlace* Place = FDADiscoveryCatalog::Get().FindPlace(SiteId);
	const UDADiscoveryComponent* Journal = UDADiscoveryComponent::FindFor(Interactor);
	const FDADiscoveryEntry* Entry = Journal ? Journal->FindEntry(SiteId) : nullptr;
	if (!Place || !Entry || !Entry->Has(DADiscoveryState::Found))
	{
		return FText::GetEmpty();
	}
	const FText Name = FText::FromString(Place->Name);
	if (Entry->Has(DADiscoveryState::Studied))
	{
		return FText::Format(LOCTEXT("Recall", "Recall {0}"), Name);
	}
	return FText::Format(DADiscoverySitePrivate::Verb(*Place), Name);
}

void ADADiscoverySite::OnInteractLocal(APawn* Interactor)
{
	UDADiscoveryComponent* Journal = UDADiscoveryComponent::FindFor(Interactor);
	const FDADiscoveryEntry* Entry = Journal ? Journal->FindEntry(SiteId) : nullptr;
	if (Entry && Entry->Has(DADiscoveryState::Studied))
	{
		Journal->OnNotice.Broadcast(EDADiscoveryNotice::OpenJournal, SiteId, 0);
	}
	else if (UDAInteractionComponent* Interaction = UDAInteractionComponent::FindFor(Interactor))
	{
		Interaction->RequestInteract(this);
	}
}

EDAInteractResult ADADiscoverySite::ServerInteract(ADAPlayerState& Player, APawn& Pawn)
{
	UDADiscoverySubsystem* Discoveries = UDADiscoverySubsystem::Get(this);
	return HasAuthority() && Discoveries ? Discoveries->ServerStudy(Player, SiteId) : EDAInteractResult::InvalidTarget;
}

#undef LOCTEXT_NAMESPACE

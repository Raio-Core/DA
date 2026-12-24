// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Forensics/DADeathMarker.h"
#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "Forensics/DADeathSiteSubsystem.h"
#include "Net/UnrealNetwork.h"

#define LOCTEXT_NAMESPACE "DADeathMarker"

ADADeathMarker::ADADeathMarker(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetNetUpdateFrequency(1.f);
	SetNetCullDistanceSquared(FMath::Square(5000.f));

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	InteractShape = CreateDefaultSubobject<USphereComponent>(TEXT("InteractShape"));
	InteractShape->SetupAttachment(RootComponent);
	InteractShape->InitSphereRadius(60.f);
	InteractShape->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractShape->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractShape->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	InteractShape->SetCanEverAffectNavigation(false);
}

void ADADeathMarker::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(ADADeathMarker, SiteKind, COND_InitialOnly);
}

void ADADeathMarker::InitializeMarker(int64 InRecordId, EDADeathSiteKind InKind)
{
	if (!HasAuthority() || bMarkerInitialized)
	{
		return;
	}
	bMarkerInitialized = true;
	RecordId = InRecordId;
	SiteKind = InKind;
}

FText ADADeathMarker::GetInteractionPrompt(const APawn* Interactor) const
{
	return SiteKind == EDADeathSiteKind::NpcGrave ? LOCTEXT("InspectGrave", "Inspect the grave")
		: LOCTEXT("InspectGround", "Inspect the bloodied ground");
}

void ADADeathMarker::OnInteractLocal(APawn* Interactor)
{
	if (UDAInteractionComponent* Interaction = UDAInteractionComponent::FindFor(Interactor))
	{
		Interaction->RequestInteract(this);
	}
}

EDAInteractResult ADADeathMarker::ServerInteract(ADAPlayerState& Player, APawn& Pawn)
{
	UDADeathSiteSubsystem* Sites = UDADeathSiteSubsystem::Get(this);
	return Sites ? Sites->ServerInspect(Player, *this) : EDAInteractResult::NotAvailable;
}

#undef LOCTEXT_NAMESPACE

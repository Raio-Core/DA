// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Information/DASurveyCairn.h"
#include "Components/StaticMeshComponent.h"
#include "DAPlayerState.h"
#include "Engine/World.h"
#include "Information/DAInformationSettings.h"
#include "Information/DAInformationSubsystem.h"
#include "Interaction/DAServerInteraction.h"
#include "Items/DAInventoryComponent.h"

ADASurveyCairn::ADASurveyCairn()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
}

FText ADASurveyCairn::GetInteractionPrompt(const APawn* Interactor) const
{
	return FText::Format(NSLOCTEXT("DALivelihoods", "CairnPrompt", "Survey from {0}"), PlaceName);
}

void ADASurveyCairn::OnInteractLocal(APawn* Interactor)
{
	if (UDAInteractionComponent* Interaction = UDAInteractionComponent::FindFor(Interactor))
	{
		Interaction->RequestInteract(this);
	}
}

EDAInteractResult ADASurveyCairn::ServerInteract(ADAPlayerState& Player, APawn& Pawn)
{
	UDAInformationSubsystem* Information = UDAInformationSubsystem::Get(this);
	const UDAInventoryComponent* Inventory = Player.GetInventoryComponent();
	if (!HasAuthority() || !Information || !Inventory)
	{
		return EDAInteractResult::InvalidTarget;
	}
	const double NowSeconds = GetWorld()->GetTimeSeconds();
	if (const double* LastUse = LastUseByPlayer.Find(&Player))
	{
		if (NowSeconds - *LastUse < PerPlayerCooldownSeconds)
		{
			return EDAInteractResult::TooFrequent;
		}
	}
	LastUseByPlayer.Add(&Player, NowSeconds);

	// No blank sheet: read the maps they carry instead of failing.
	const UDAInformationSettings* Settings = GetDefault<UDAInformationSettings>();
	if (Inventory->GetInventory().CountItem(Settings->SurveySheetItem) <= 0)
	{
		Information->ReadMapsTo(Player);
		return EDAInteractResult::Ok;
	}
	const FVector Where = GetActorLocation();
	return Information->SurveyAt(Player, FVector2D(Where.X, Where.Y), Radius, PlaceName.ToString());
}

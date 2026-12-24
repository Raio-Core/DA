// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Information/DAHearsayTeller.h"
#include "Components/StaticMeshComponent.h"
#include "DAPlayerState.h"
#include "Engine/World.h"
#include "Information/DAInformationSubsystem.h"
#include "Interaction/DAServerInteraction.h"
#include "Market/DAMarketComponent.h"

ADAHearsayTeller::ADAHearsayTeller()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
}

FText ADAHearsayTeller::GetInteractionPrompt(const APawn* Interactor) const
{
	return FText::Format(NSLOCTEXT("DALivelihoods", "HearsayPrompt", "Ask {0} for news of other markets"), TellerName);
}

void ADAHearsayTeller::OnInteractLocal(APawn* Interactor)
{
	if (UDAInteractionComponent* Interaction = UDAInteractionComponent::FindFor(Interactor))
	{
		Interaction->RequestInteract(this);
	}
}

EDAInteractResult ADAHearsayTeller::ServerInteract(ADAPlayerState& Player, APawn& Pawn)
{
	UDAInformationSubsystem* Information = UDAInformationSubsystem::Get(this);
	if (!HasAuthority() || !Information)
	{
		return EDAInteractResult::InvalidTarget;
	}
	const double NowSeconds = GetWorld()->GetTimeSeconds();
	if (const double* LastAsk = LastAskByPlayer.Find(&Player))
	{
		if (NowSeconds - *LastAsk < PerPlayerCooldownSeconds)
		{
			return EDAInteractResult::TooFrequent;
		}
	}
	FName NewsOf = Region;
	if (NewsOf.IsNone())
	{
		const UDAMarketComponent* MarketComp = Player.GetMarketComponent();
		NewsOf = MarketComp ? MarketComp->GetCurrentRegion() : NAME_None;
	}
	if (NewsOf.IsNone())
	{
		return EDAInteractResult::NotAvailable;
	}
	LastAskByPlayer.Add(&Player, NowSeconds);
	Information->TellHearsay(Player, TellerName.ToString(), NewsOf);
	return EDAInteractResult::Ok;
}

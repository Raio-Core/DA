// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Market/DAMarketRegionVolume.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "Market/DAMarketComponent.h"

namespace DAMarketRegionVolumePrivate
{
	UDAMarketComponent* FindMarketComponent(AActor* Actor)
	{
		const APawn* Pawn = Cast<APawn>(Actor);
		const APlayerState* PlayerState = Pawn ? Pawn->GetPlayerState() : nullptr;
		return PlayerState ? PlayerState->FindComponentByClass<UDAMarketComponent>() : nullptr;
	}
}

ADAMarketRegionVolume::ADAMarketRegionVolume(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

void ADAMarketRegionVolume::NotifyActorBeginOverlap(AActor* OtherActor)
{
	Super::NotifyActorBeginOverlap(OtherActor);
	if (!HasAuthority() || GetRegionId().IsNone())
	{
		return;
	}
	if (UDAMarketComponent* Market = DAMarketRegionVolumePrivate::FindMarketComponent(OtherActor))
	{
		Market->SetCurrentRegion(GetRegionId());
	}
}

void ADAMarketRegionVolume::NotifyActorEndOverlap(AActor* OtherActor)
{
	Super::NotifyActorEndOverlap(OtherActor);
	if (!HasAuthority() || GetRegionId().IsNone())
	{
		return;
	}
	if (UDAMarketComponent* Market = DAMarketRegionVolumePrivate::FindMarketComponent(OtherActor))
	{
		Market->LeaveRegion(GetRegionId());
	}
}

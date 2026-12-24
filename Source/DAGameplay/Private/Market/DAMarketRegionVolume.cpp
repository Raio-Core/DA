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
	UDAMarketComponent* Market = DAMarketRegionVolumePrivate::FindMarketComponent(OtherActor);
	if (!Market || Market->GetCurrentRegion() != GetRegionId())
	{
		return;
	}
	// A town built from several boxes, or a box inside a bigger one: crossing the seam fires this box's end overlap
	// while the pawn still stands in another region volume. Move to that one instead of dropping out of the market.
	TArray<AActor*> StillInside;
	OtherActor->GetOverlappingActors(StillInside, ADAMarketRegionVolume::StaticClass());
	for (const AActor* Actor : StillInside)
	{
		const ADAMarketRegionVolume* Other = Cast<ADAMarketRegionVolume>(Actor);
		if (Other && Other != this && !Other->GetRegionId().IsNone())
		{
			Market->SetCurrentRegion(Other->GetRegionId());
			return;
		}
	}
	Market->LeaveRegion(GetRegionId());
}

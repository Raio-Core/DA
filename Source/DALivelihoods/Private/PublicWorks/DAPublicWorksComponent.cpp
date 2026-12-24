// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "PublicWorks/DAPublicWorksComponent.h"
#include "DAPlayerState.h"
#include "Engine/World.h"
#include "PublicWorks/DAPublicWorkSite.h"
#include "PublicWorks/DAPublicWorksSettings.h"
#include "PublicWorks/DAPublicWorksSubsystem.h"

UDAPublicWorksComponent::UDAPublicWorksComponent()
{
	SetIsReplicatedByDefault(true);
	PrimaryComponentTick.bCanEverTick = false;
}

void UDAPublicWorksComponent::RequestContributeItems(ADAPublicWorkSite* Site, FName ItemId, int32 Count) { Server_ContributeItems(Site, ItemId, Count); }
void UDAPublicWorksComponent::RequestContributeCoins(ADAPublicWorkSite* Site, int64 Coins) { Server_ContributeCoins(Site, Coins); }

bool UDAPublicWorksComponent::PassRateLimit()
{
	const UWorld* World = GetWorld();
	const double Now = World ? World->GetTimeSeconds() : 0.0;
	if (Now - LastRequestTime < GetDefault<UDAPublicWorksSettings>()->RequestIntervalSeconds)
	{
		return false;
	}
	LastRequestTime = Now;
	return true;
}

void UDAPublicWorksComponent::Server_ContributeItems_Implementation(ADAPublicWorkSite* Site, FName ItemId, int32 Count)
{
	int32 Accepted = 0;
	EDAPublicWorksResult Result = EDAPublicWorksResult::TooFrequent;
	ADAPlayerState* Player = Cast<ADAPlayerState>(GetOwner());
	UDAPublicWorksSubsystem* Works = UDAPublicWorksSubsystem::Get(this);
	if (!Player || !Works)
	{
		Result = EDAPublicWorksResult::Disabled;
	}
	else if (PassRateLimit())
	{
		Result = Works->ContributeItems(*Player, Site, ItemId, Count, Accepted);
	}
	Client_Result(Site ? Site->GetWorkId() : NAME_None, ItemId, Accepted, Result);
}

void UDAPublicWorksComponent::Server_ContributeCoins_Implementation(ADAPublicWorkSite* Site, int64 Coins)
{
	int64 Accepted = 0;
	EDAPublicWorksResult Result = EDAPublicWorksResult::TooFrequent;
	ADAPlayerState* Player = Cast<ADAPlayerState>(GetOwner());
	UDAPublicWorksSubsystem* Works = UDAPublicWorksSubsystem::Get(this);
	if (!Player || !Works)
	{
		Result = EDAPublicWorksResult::Disabled;
	}
	else if (PassRateLimit())
	{
		Result = Works->ContributeCoins(*Player, Site, Coins, Accepted);
	}
	Client_Result(Site ? Site->GetWorkId() : NAME_None, NAME_None, Accepted, Result);
}

void UDAPublicWorksComponent::Client_Result_Implementation(FName WorkId, FName ItemId, int64 Accepted, EDAPublicWorksResult Result)
{
	OnContributionResult.Broadcast(WorkId, ItemId, Accepted, Result);
}

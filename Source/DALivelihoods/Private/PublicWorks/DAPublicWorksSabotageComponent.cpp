// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "PublicWorks/DAPublicWorksSabotageComponent.h"
#include "DAPlayerState.h"
#include "PublicWorks/DAPublicWorkSite.h"
#include "PublicWorks/DAPublicWorksSabotageSubsystem.h"

UDAPublicWorksSabotageComponent::UDAPublicWorksSabotageComponent()
{
	SetIsReplicatedByDefault(true);
	PrimaryComponentTick.bCanEverTick = false;
}

void UDAPublicWorksSabotageComponent::RequestSabotage(ADAPublicWorkSite* Site, EDAPublicWorkSabotageKind Kind, float Care, FName TakeItem)
{
	Server_Sabotage(Site, Kind, Care, TakeItem);
}

void UDAPublicWorksSabotageComponent::RequestCancelSabotage()
{
	Server_CancelSabotage();
}

void UDAPublicWorksSabotageComponent::SendResult(FName WorkId, EDAPublicWorkSabotageKind Kind, EDAPublicWorkSabotageResult Result,
	EDAPublicWorkSabotageDetection Detection, float Seconds)
{
	Client_Result(WorkId, Kind, Result, Detection, Seconds);
}

void UDAPublicWorksSabotageComponent::Server_Sabotage_Implementation(ADAPublicWorkSite* Site, EDAPublicWorkSabotageKind Kind, float Care, FName TakeItem)
{
	ADAPlayerState* Player = Cast<ADAPlayerState>(GetOwner());
	UDAPublicWorksSabotageSubsystem* Sabotage = UDAPublicWorksSabotageSubsystem::Get(this);
	float Seconds = 0.f;
	EDAPublicWorkSabotageResult Result = EDAPublicWorkSabotageResult::Disabled;
	if (Player && Sabotage)
	{
		// The subsystem checks everything: the kind's range, care, the pile named, reach, the law and the rate.
		Result = Sabotage->StartAttempt(*Player, Site, Kind, Care, TakeItem, Seconds);
	}
	Client_Result(Site ? Site->GetWorkId() : NAME_None, Kind, Result, EDAPublicWorkSabotageDetection::Unseen, Seconds);
}

void UDAPublicWorksSabotageComponent::Server_CancelSabotage_Implementation()
{
	ADAPlayerState* Player = Cast<ADAPlayerState>(GetOwner());
	if (UDAPublicWorksSabotageSubsystem* Sabotage = UDAPublicWorksSabotageSubsystem::Get(this); Player && Sabotage)
	{
		Sabotage->CancelAttempt(*Player);
	}
}

void UDAPublicWorksSabotageComponent::Client_Result_Implementation(FName WorkId, EDAPublicWorkSabotageKind Kind, EDAPublicWorkSabotageResult Result,
	EDAPublicWorkSabotageDetection Detection, float Seconds)
{
	OnSabotageResult.Broadcast(WorkId, Kind, Result, Detection, Seconds);
}

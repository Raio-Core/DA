// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAQuestComponent.h"
#include "DAPlayerState.h"
#include "DAQuestSubsystem.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"

namespace
{
	/** Fastest a player may send quest requests. A human cannot click faster, so this only stops scripts. */
	constexpr double MinRequestInterval = 0.2;
}

UDAQuestComponent::UDAQuestComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UDAQuestComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UDAQuestComponent, ActiveView, COND_OwnerOnly);
}

FDAQuest* UDAQuestComponent::FindServerQuest(int64 QuestId)
{
	return Quests.FindByPredicate([QuestId](const FDAQuest& Quest) { return Quest.QuestId == QuestId; });
}

void UDAQuestComponent::SetView(TArray<FDAQuestView>&& NewView)
{
	ActiveView = MoveTemp(NewView);
	OnQuestsChanged.Broadcast(); // The server's own copy (listen server host) hears it too.
}

void UDAQuestComponent::OnRep_ActiveView()
{
	OnQuestsChanged.Broadcast();
}

bool UDAQuestComponent::PassesRateLimit()
{
	const UWorld* World = GetWorld();
	const double Now = World ? World->GetTimeSeconds() : 0.0;
	if (Now - LastRequestTime < MinRequestInterval)
	{
		return false;
	}
	LastRequestTime = Now;
	return true;
}

void UDAQuestComponent::SendResult(int64 QuestId, EDAQuestResult Result)
{
	Client_ReceiveResult(QuestId, Result);
}

// ---- Client side ----

void UDAQuestComponent::RequestBoard(FName Region) { Server_RequestBoard(Region); }
void UDAQuestComponent::RequestAccept(int64 QuestId) { Server_RequestAccept(QuestId); }
void UDAQuestComponent::RequestTurnIn(int64 QuestId) { Server_RequestTurnIn(QuestId); }
void UDAQuestComponent::RequestAbandon(int64 QuestId) { Server_RequestAbandon(QuestId); }
void UDAQuestComponent::RequestTalk(FDANpcId Npc) { Server_RequestTalk(Npc); }

void UDAQuestComponent::Client_ReceiveDialogue_Implementation(const FDADialogueResult& Dialogue)
{
	OnDialogueReceived.Broadcast(Dialogue);
}

void UDAQuestComponent::Client_ReceiveBoard_Implementation(FName Region, const TArray<FDAQuestView>& Offers)
{
	OnBoardReceived.Broadcast(Region, Offers);
}

void UDAQuestComponent::Client_ReceiveResult_Implementation(int64 QuestId, EDAQuestResult Result)
{
	OnQuestResult.Broadcast(QuestId, Result);
}

// ---- Server side ----

void UDAQuestComponent::Server_RequestBoard_Implementation(FName Region)
{
	ADAPlayerState* PlayerState = Cast<ADAPlayerState>(GetOwner());
	UDAQuestSubsystem* Quests_ = UDAQuestSubsystem::Get(this);
	if (!PlayerState || !Quests_)
	{
		return;
	}
	if (!PassesRateLimit())
	{
		SendResult(0, EDAQuestResult::TooFrequent);
		return;
	}
	Client_ReceiveBoard(Region, Quests_->MakeBoardViews(Region));
}

void UDAQuestComponent::Server_RequestAccept_Implementation(int64 QuestId)
{
	ADAPlayerState* PlayerState = Cast<ADAPlayerState>(GetOwner());
	UDAQuestSubsystem* Quests_ = UDAQuestSubsystem::Get(this);
	if (!PlayerState || !Quests_)
	{
		return;
	}
	SendResult(QuestId, PassesRateLimit() ? Quests_->Accept(PlayerState, QuestId) : EDAQuestResult::TooFrequent);
}

void UDAQuestComponent::Server_RequestTurnIn_Implementation(int64 QuestId)
{
	ADAPlayerState* PlayerState = Cast<ADAPlayerState>(GetOwner());
	UDAQuestSubsystem* Quests_ = UDAQuestSubsystem::Get(this);
	if (!PlayerState || !Quests_)
	{
		return;
	}
	SendResult(QuestId, PassesRateLimit() ? Quests_->TurnIn(PlayerState, QuestId) : EDAQuestResult::TooFrequent);
}

void UDAQuestComponent::Server_RequestAbandon_Implementation(int64 QuestId)
{
	ADAPlayerState* PlayerState = Cast<ADAPlayerState>(GetOwner());
	UDAQuestSubsystem* Quests_ = UDAQuestSubsystem::Get(this);
	if (!PlayerState || !Quests_)
	{
		return;
	}
	SendResult(QuestId, PassesRateLimit() ? Quests_->Abandon(PlayerState, QuestId) : EDAQuestResult::TooFrequent);
}

void UDAQuestComponent::Server_RequestTalk_Implementation(FDANpcId Npc)
{
	ADAPlayerState* PlayerState = Cast<ADAPlayerState>(GetOwner());
	UDAQuestSubsystem* Quests_ = UDAQuestSubsystem::Get(this);
	if (!PlayerState || !Quests_)
	{
		return;
	}
	if (!PassesRateLimit())
	{
		SendResult(0, EDAQuestResult::TooFrequent);
		return;
	}
	FDADialogueResult Dialogue;
	if (Quests_->BuildDialogue(PlayerState, Npc, Dialogue))
	{
		Client_ReceiveDialogue(Dialogue);
	}
}

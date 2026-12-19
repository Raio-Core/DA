// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Chat/DAChatComponent.h"

#include "Chat/DAChatSubsystem.h"
#include "DAPlayerState.h"
#include "Misc/DateTime.h"
#include "Net/UnrealNetwork.h"

UDAChatComponent::UDAChatComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UDAChatComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UDAChatComponent, IgnoredNames, COND_OwnerOnly);
}

void UDAChatComponent::RequestSend(EDAChatChannel Channel, const FString& Text, const FString& WhisperTarget)
{
	ServerSendChat(Channel, Text, Channel == EDAChatChannel::Whisper ? WhisperTarget : FString());
}

void UDAChatComponent::RequestIgnore(const FString& PlayerName)
{
	ServerSetIgnored(PlayerName, true);
}

void UDAChatComponent::RequestUnignore(const FString& PlayerName)
{
	ServerSetIgnored(PlayerName, false);
}

void UDAChatComponent::ServerSendChat_Implementation(EDAChatChannel Channel, const FString& Text, const FString& WhisperTarget)
{
	ADAPlayerState* Owner = Cast<ADAPlayerState>(GetOwner());
	UDAChatSubsystem* Chat = UDAChatSubsystem::Get(this);
	if (!Owner || !Chat)
	{
		SendResultToOwner(Channel, EDAChatResult::ServerError);
		return;
	}
	Chat->HandleSend(Owner, Channel, Text, WhisperTarget);
}

void UDAChatComponent::ServerSetIgnored_Implementation(const FString& PlayerName, bool bIgnore)
{
	ADAPlayerState* Owner = Cast<ADAPlayerState>(GetOwner());
	UDAChatSubsystem* Chat = UDAChatSubsystem::Get(this);
	if (!Owner || !Chat)
	{
		SendResultToOwner(EDAChatChannel::System, EDAChatResult::ServerError);
		return;
	}
	Chat->HandleIgnore(Owner, PlayerName, bIgnore);
}

void UDAChatComponent::DeliverToOwner(const FDAChatMessage& Message)
{
	ClientReceiveChat(Message);
}

void UDAChatComponent::SendResultToOwner(EDAChatChannel Channel, EDAChatResult Result)
{
	ClientChatResult(Channel, Result);
}

void UDAChatComponent::SetIgnoredNames(const TArray<FString>& Names)
{
	IgnoredNames = Names;
	// A listen server's own player gets no OnRep.
	OnIgnoreListChanged.Broadcast();
}

void UDAChatComponent::ClientReceiveChat_Implementation(const FDAChatMessage& Message)
{
	if (Message.Channel == EDAChatChannel::Whisper && !Message.bOutgoing && !Message.SenderName.IsEmpty())
	{
		LastWhisperFrom = Message.SenderName;
	}
	AddToHistory(Message);
}

void UDAChatComponent::ClientChatResult_Implementation(EDAChatChannel Channel, EDAChatResult Result)
{
	OnChatResult.Broadcast(Channel, Result);
}

void UDAChatComponent::OnRep_IgnoredNames()
{
	OnIgnoreListChanged.Broadcast();
}

void UDAChatComponent::AddLocalNotice(const FString& Text)
{
	FDAChatMessage Message;
	Message.Channel = EDAChatChannel::System;
	Message.Text = Text;
	Message.SentAt = FDateTime::UtcNow().ToUnixTimestamp();
	AddToHistory(Message);
}

void UDAChatComponent::AddToHistory(const FDAChatMessage& Message)
{
	History.Add(Message);
	const int32 Excess = History.Num() - FMath::Max(10, MaxHistory);
	if (Excess > 0)
	{
		History.RemoveAt(0, Excess);
	}
	OnChatMessage.Broadcast(Message);
}

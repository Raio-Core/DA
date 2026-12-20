// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Parties/DAPartyComponent.h"
#include "DAGameplay.h"
#include "DAPlayerState.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "Parties/DAPartySubsystem.h"

namespace DAPartyComponentPrivate
{
	/** Longer than any valid player id; anything past it is refused before it reaches the rules. */
	constexpr int32 MaxClientStringLength = 128;

	bool IsAcceptableKey(const FString& Key)
	{
		return !Key.IsEmpty() && Key.Len() <= MaxClientStringLength;
	}
}

UDAPartyComponent::UDAPartyComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UDAPartyComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	// Everyone: enough to tell a partymate on a nameplate.
	DOREPLIFETIME(UDAPartyComponent, PartyId);
	// Owner only: the roster and their invites.
	DOREPLIFETIME_CONDITION(UDAPartyComponent, bIsLeader, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UDAPartyComponent, Members, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UDAPartyComponent, Invites, COND_OwnerOnly);
}

void UDAPartyComponent::SetServerState(const FDAPartyId& InPartyId, bool bInIsLeader, const TArray<FDAPartyMemberView>& InMembers,
	const TArray<FDAPartyInviteView>& InInvites)
{
	const AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority())
	{
		return;
	}
	if (PartyId == InPartyId.Value && bIsLeader == bInIsLeader && Members == InMembers && Invites == InInvites)
	{
		return;
	}
	PartyId = InPartyId.Value;
	bIsLeader = bInIsLeader;
	Members = InMembers;
	Invites = InInvites;
	// Listen servers get no OnRep.
	OnPartyViewChanged.Broadcast();
}

void UDAPartyComponent::OnRep_View()
{
	OnPartyViewChanged.Broadcast();
}

// ---- Requests ----

void UDAPartyComponent::RequestInvite(APlayerState* Target) { ServerInvite(Target); }
void UDAPartyComponent::RequestRespondToInvite(const FString& InviterKey, bool bAccept) { ServerRespondToInvite(InviterKey, bAccept); }
void UDAPartyComponent::RequestLeave() { ServerLeave(); }
void UDAPartyComponent::RequestKick(const FString& MemberKey) { ServerKick(MemberKey); }
void UDAPartyComponent::RequestTransferLeadership(const FString& MemberKey) { ServerTransferLeadership(MemberKey); }
void UDAPartyComponent::RequestDisband() { ServerDisband(); }

// ---- Server side of the requests ----

bool UDAPartyComponent::PassRateLimit()
{
	const UWorld* World = GetWorld();
	const double Now = World ? World->GetTimeSeconds() : 0.0;
	if (LastRequestTime >= 0.0 && Now - LastRequestTime < MinSecondsBetweenRequests)
	{
		return false;
	}
	LastRequestTime = Now;
	return true;
}

void UDAPartyComponent::Reply(EDAPartyAction Action, EDAPartyResult Result)
{
	if (Result != EDAPartyResult::Ok)
	{
		UE_LOG(LogDAGameplay, Verbose, TEXT("%s: party %s refused (%s)"), *GetNameSafe(GetOwner()), *UEnum::GetValueAsString(Action),
			*UEnum::GetValueAsString(Result));
	}
	ClientPartyResult(Action, Result);
}

// Every handler: rate limit, find the subsystem and the owning player state, then let the subsystem decide.
#define DA_PARTY_PRELUDE(Action) \
	if (!PassRateLimit()) { Reply(Action, EDAPartyResult::RateLimited); return; } \
	UDAPartySubsystem* Parties = UDAPartySubsystem::Get(this); \
	ADAPlayerState* Self = Cast<ADAPlayerState>(GetOwner()); \
	if (!Parties || !Self) { Reply(Action, EDAPartyResult::ServerError); return; }

void UDAPartyComponent::ServerInvite_Implementation(APlayerState* Target)
{
	DA_PARTY_PRELUDE(EDAPartyAction::Invite);
	// A made-up or stale reference arrives as null.
	Reply(EDAPartyAction::Invite, Parties->Invite(Self, Cast<ADAPlayerState>(Target)));
}

void UDAPartyComponent::ServerRespondToInvite_Implementation(const FString& InviterKey, bool bAccept)
{
	DA_PARTY_PRELUDE(EDAPartyAction::RespondToInvite);
	if (!DAPartyComponentPrivate::IsAcceptableKey(InviterKey))
	{
		Reply(EDAPartyAction::RespondToInvite, EDAPartyResult::InvalidPlayer);
		return;
	}
	Reply(EDAPartyAction::RespondToInvite, Parties->RespondToInvite(Self, FDAPlayerKey(InviterKey), bAccept));
}

void UDAPartyComponent::ServerLeave_Implementation()
{
	DA_PARTY_PRELUDE(EDAPartyAction::Leave);
	Reply(EDAPartyAction::Leave, Parties->Leave(Self));
}

void UDAPartyComponent::ServerKick_Implementation(const FString& MemberKey)
{
	DA_PARTY_PRELUDE(EDAPartyAction::Kick);
	if (!DAPartyComponentPrivate::IsAcceptableKey(MemberKey))
	{
		Reply(EDAPartyAction::Kick, EDAPartyResult::InvalidPlayer);
		return;
	}
	Reply(EDAPartyAction::Kick, Parties->Kick(Self, FDAPlayerKey(MemberKey)));
}

void UDAPartyComponent::ServerTransferLeadership_Implementation(const FString& MemberKey)
{
	DA_PARTY_PRELUDE(EDAPartyAction::TransferLeadership);
	if (!DAPartyComponentPrivate::IsAcceptableKey(MemberKey))
	{
		Reply(EDAPartyAction::TransferLeadership, EDAPartyResult::InvalidPlayer);
		return;
	}
	Reply(EDAPartyAction::TransferLeadership, Parties->TransferLeadership(Self, FDAPlayerKey(MemberKey)));
}

void UDAPartyComponent::ServerDisband_Implementation()
{
	DA_PARTY_PRELUDE(EDAPartyAction::Disband);
	Reply(EDAPartyAction::Disband, Parties->Disband(Self));
}

#undef DA_PARTY_PRELUDE

void UDAPartyComponent::ClientPartyResult_Implementation(EDAPartyAction Action, EDAPartyResult Result)
{
	OnPartyResult.Broadcast(Action, Result);
}

// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Parties/DAPartyTypes.h"
#include "DAPartyComponent.generated.h"

class APlayerState;

/** Which request a result answers, for the UI. */
UENUM(BlueprintType)
enum class EDAPartyAction : uint8
{
	Invite,
	RespondToInvite,
	Leave,
	Kick,
	TransferLeadership,
	Disband,
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FDAOnPartyViewChanged);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDAOnPartyResult, EDAPartyAction, Action, EDAPartyResult, Result);

/**
 * A player's party and their way to ask for party actions. Lives on ADAPlayerState, which the player's connection
 * owns, so the Server RPCs can be sent.
 *
 * Everyone sees the party id (nameplates can tint partymates). Only the owner sees the member list and their invites.
 * The RPCs carry intent only: a player to invite, an inviter's id to answer, a member's id. UDAPartySubsystem checks
 * every one against its own roster and rules; nothing here is trusted. Only the subsystem writes the replicated state.
 */
UCLASS(ClassGroup = (DarkAge), meta = (BlueprintSpawnableComponent))
class DAGAMEPLAY_API UDAPartyComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDAPartyComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// ---- What everyone sees ----

	UFUNCTION(BlueprintPure, Category = "Party")
	bool IsInParty() const { return PartyId > 0; }

	UFUNCTION(BlueprintPure, Category = "Party")
	int64 GetPartyId() const { return PartyId; }

	// ---- What only the owner sees ----

	/** In join order, this player included. Empty when not in a party. */
	UFUNCTION(BlueprintPure, Category = "Party")
	const TArray<FDAPartyMemberView>& GetMembers() const { return Members; }

	UFUNCTION(BlueprintPure, Category = "Party")
	const TArray<FDAPartyInviteView>& GetInvites() const { return Invites; }

	UFUNCTION(BlueprintPure, Category = "Party")
	bool IsLeader() const { return bIsLeader; }

	// ---- Requests (owning client) ----

	UFUNCTION(BlueprintCallable, Category = "Party|Requests")
	void RequestInvite(APlayerState* Target);

	UFUNCTION(BlueprintCallable, Category = "Party|Requests")
	void RequestRespondToInvite(const FString& InviterKey, bool bAccept);

	UFUNCTION(BlueprintCallable, Category = "Party|Requests")
	void RequestLeave();

	UFUNCTION(BlueprintCallable, Category = "Party|Requests")
	void RequestKick(const FString& MemberKey);

	UFUNCTION(BlueprintCallable, Category = "Party|Requests")
	void RequestTransferLeadership(const FString& MemberKey);

	UFUNCTION(BlueprintCallable, Category = "Party|Requests")
	void RequestDisband();

	// ---- Events ----

	/** Fires on every machine that sees the party id change, and on the owner for the lists. */
	UPROPERTY(BlueprintAssignable, Category = "Party")
	FDAOnPartyViewChanged OnPartyViewChanged;

	/** The server's answer to one of this client's requests. Owning client. */
	UPROPERTY(BlueprintAssignable, Category = "Party")
	FDAOnPartyResult OnPartyResult;

	// ---- Server ----

	/** Server only: written by UDAPartySubsystem. */
	void SetServerState(const FDAPartyId& InPartyId, bool bInIsLeader, const TArray<FDAPartyMemberView>& InMembers,
		const TArray<FDAPartyInviteView>& InInvites);

protected:
	/** Requests closer together than this are refused, so a client cannot flood the server. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Party|Tuning", meta = (ClampMin = "0.0", Units = "s"))
	float MinSecondsBetweenRequests = 0.25f;

private:
	UFUNCTION(Server, Reliable) void ServerInvite(APlayerState* Target);
	UFUNCTION(Server, Reliable) void ServerRespondToInvite(const FString& InviterKey, bool bAccept);
	UFUNCTION(Server, Reliable) void ServerLeave();
	UFUNCTION(Server, Reliable) void ServerKick(const FString& MemberKey);
	UFUNCTION(Server, Reliable) void ServerTransferLeadership(const FString& MemberKey);
	UFUNCTION(Server, Reliable) void ServerDisband();

	/** Unreliable so a client spamming bad requests cannot fill its own reliable buffer from our side. */
	UFUNCTION(Client, Unreliable) void ClientPartyResult(EDAPartyAction Action, EDAPartyResult Result);

	bool PassRateLimit();
	void Reply(EDAPartyAction Action, EDAPartyResult Result);

	UFUNCTION()
	void OnRep_View();

	UPROPERTY(ReplicatedUsing = OnRep_View)
	int64 PartyId = 0;

	UPROPERTY(ReplicatedUsing = OnRep_View)
	bool bIsLeader = false;

	UPROPERTY(ReplicatedUsing = OnRep_View)
	TArray<FDAPartyMemberView> Members;

	UPROPERTY(ReplicatedUsing = OnRep_View)
	TArray<FDAPartyInviteView> Invites;

	double LastRequestTime = -1.0;
};

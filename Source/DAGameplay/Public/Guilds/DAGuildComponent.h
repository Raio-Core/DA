// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Guilds/DAGuildTypes.h"
#include "Territory/DATerritoryTypes.h"
#include "DAGuildComponent.generated.h"

class ADATerritoryVolume;
class APlayerState;

/** Which request a result answers, for the UI. */
UENUM(BlueprintType)
enum class EDAGuildAction : uint8
{
	Create,
	Invite,
	RespondToInvite,
	Leave,
	Kick,
	SetRank,
	TransferLeadership,
	Disband,
	Deposit,
	Withdraw,
};

UENUM(BlueprintType)
enum class EDATerritoryAction : uint8
{
	Claim,
	Release,
	DeclareSiege,
	SetSiegeWindow,
};

/** One guildmate as the owning client sees them. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAGuildMemberView
{
	GENERATED_BODY()

	/** Stable player id; what Kick, SetRank and TransferLeadership take. */
	UPROPERTY(BlueprintReadOnly, Category = "Guild")
	FString PlayerKey;

	/** Last name the server saw them use, or empty if they haven't been online since the server started. */
	UPROPERTY(BlueprintReadOnly, Category = "Guild")
	FString DisplayName;

	UPROPERTY(BlueprintReadOnly, Category = "Guild")
	EDAGuildRank Rank = EDAGuildRank::Recruit;

	UPROPERTY(BlueprintReadOnly, Category = "Guild")
	bool bOnline = false;

	bool operator==(const FDAGuildMemberView& Other) const
	{
		return PlayerKey == Other.PlayerKey && DisplayName == Other.DisplayName && Rank == Other.Rank && bOnline == Other.bOnline;
	}
};

/** An open invite to this player. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAGuildInviteView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Guild")
	int64 GuildId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Guild")
	FString GuildName;

	UPROPERTY(BlueprintReadOnly, Category = "Guild")
	FString GuildTag;

	/** UTC unix seconds. */
	UPROPERTY(BlueprintReadOnly, Category = "Guild")
	int64 ExpiresAt = 0;

	bool operator==(const FDAGuildInviteView& Other) const
	{
		return GuildId == Other.GuildId && GuildName == Other.GuildName && GuildTag == Other.GuildTag && ExpiresAt == Other.ExpiresAt;
	}
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FDAOnGuildViewChanged);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDAOnGuildResult, EDAGuildAction, Action, EDAGuildResult, Result);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDAOnTerritoryResult, EDATerritoryAction, Action, EDATerritoryResult, Result);

/**
 * A player's guild membership and their way to ask for guild and territory actions. Lives on ADAPlayerState, which
 * the player's connection owns, so the Server RPCs can be sent.
 *
 * Everyone sees the guild id, name, tag and rank (nameplates). Only the owner sees the member list and their invites.
 * The RPCs carry intent only: a name and tag to found a guild, a player to invite, a member's id, a territory volume,
 * a coin amount. UDAGuildSubsystem checks every one against its own roster and rules; nothing here is trusted.
 * Only the subsystem writes the replicated state.
 */
UCLASS(ClassGroup = (DarkAge), meta = (BlueprintSpawnableComponent))
class DAGAMEPLAY_API UDAGuildComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDAGuildComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// ---- What everyone sees ----

	UFUNCTION(BlueprintPure, Category = "Guild")
	bool IsInGuild() const { return GuildId > 0; }

	UFUNCTION(BlueprintPure, Category = "Guild")
	int64 GetGuildId() const { return GuildId; }

	UFUNCTION(BlueprintPure, Category = "Guild")
	const FString& GetGuildName() const { return GuildName; }

	UFUNCTION(BlueprintPure, Category = "Guild")
	const FString& GetGuildTag() const { return GuildTag; }

	UFUNCTION(BlueprintPure, Category = "Guild")
	EDAGuildRank GetRank() const { return Rank; }

	// ---- What only the owner sees ----

	UFUNCTION(BlueprintPure, Category = "Guild")
	const TArray<FDAGuildMemberView>& GetMembers() const { return Members; }

	UFUNCTION(BlueprintPure, Category = "Guild")
	const TArray<FDAGuildInviteView>& GetInvites() const { return Invites; }

	/** Coins in the guild treasury. Owner only, and only kept current while they are in a guild. */
	UFUNCTION(BlueprintPure, Category = "Guild")
	int64 GetTreasury() const { return Treasury; }

	// ---- Requests (owning client) ----

	UFUNCTION(BlueprintCallable, Category = "Guild|Requests")
	void RequestCreateGuild(const FString& Name, const FString& Tag);

	UFUNCTION(BlueprintCallable, Category = "Guild|Requests")
	void RequestInvite(APlayerState* Target);

	UFUNCTION(BlueprintCallable, Category = "Guild|Requests")
	void RequestRespondToInvite(int64 InGuildId, bool bAccept);

	UFUNCTION(BlueprintCallable, Category = "Guild|Requests")
	void RequestLeave();

	UFUNCTION(BlueprintCallable, Category = "Guild|Requests")
	void RequestKick(const FString& MemberKey);

	UFUNCTION(BlueprintCallable, Category = "Guild|Requests")
	void RequestSetRank(const FString& MemberKey, EDAGuildRank NewRank);

	UFUNCTION(BlueprintCallable, Category = "Guild|Requests")
	void RequestTransferLeadership(const FString& MemberKey);

	UFUNCTION(BlueprintCallable, Category = "Guild|Requests")
	void RequestDisband();

	UFUNCTION(BlueprintCallable, Category = "Guild|Requests")
	void RequestDeposit(int64 Coins);

	UFUNCTION(BlueprintCallable, Category = "Guild|Requests")
	void RequestWithdraw(int64 Coins);

	/** The player's body must be standing inside the territory. */
	UFUNCTION(BlueprintCallable, Category = "Guild|Requests")
	void RequestClaimTerritory(ADATerritoryVolume* Territory);

	UFUNCTION(BlueprintCallable, Category = "Guild|Requests")
	void RequestReleaseTerritory(ADATerritoryVolume* Territory);

	UFUNCTION(BlueprintCallable, Category = "Guild|Requests")
	void RequestDeclareSiege(ADATerritoryVolume* Territory);

	/** HourOfWeek is UTC, Monday 00:00 = 0, up to 167. */
	UFUNCTION(BlueprintCallable, Category = "Guild|Requests")
	void RequestSetSiegeWindow(ADATerritoryVolume* Territory, int32 HourOfWeek);

	// ---- Events ----

	/** Fires on every machine that sees a change to the guild id, name, tag or rank, and on the owner for the lists. */
	UPROPERTY(BlueprintAssignable, Category = "Guild")
	FDAOnGuildViewChanged OnGuildViewChanged;

	/** The server's answer to one of this client's guild requests. Owning client. */
	UPROPERTY(BlueprintAssignable, Category = "Guild")
	FDAOnGuildResult OnGuildResult;

	/** The server's answer to one of this client's territory requests. Owning client. */
	UPROPERTY(BlueprintAssignable, Category = "Guild")
	FDAOnTerritoryResult OnTerritoryResult;

	// ---- Server ----

	/** Server only: written by UDAGuildSubsystem. */
	void SetServerState(const FDAGuildId& InGuildId, const FString& InName, const FString& InTag, EDAGuildRank InRank,
		const TArray<FDAGuildMemberView>& InMembers, const TArray<FDAGuildInviteView>& InInvites, int64 InTreasury);

protected:
	/** Requests closer together than this are refused, so a client cannot flood the server. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Guild|Tuning", meta = (ClampMin = "0.0", Units = "s"))
	float MinSecondsBetweenRequests = 0.25f;

private:
	UFUNCTION(Server, Reliable) void ServerCreateGuild(const FString& Name, const FString& Tag);
	UFUNCTION(Server, Reliable) void ServerInvite(APlayerState* Target);
	UFUNCTION(Server, Reliable) void ServerRespondToInvite(int64 InGuildId, bool bAccept);
	UFUNCTION(Server, Reliable) void ServerLeave();
	UFUNCTION(Server, Reliable) void ServerKick(const FString& MemberKey);
	UFUNCTION(Server, Reliable) void ServerSetRank(const FString& MemberKey, EDAGuildRank NewRank);
	UFUNCTION(Server, Reliable) void ServerTransferLeadership(const FString& MemberKey);
	UFUNCTION(Server, Reliable) void ServerDisband();
	UFUNCTION(Server, Reliable) void ServerDeposit(int64 Coins);
	UFUNCTION(Server, Reliable) void ServerWithdraw(int64 Coins);
	UFUNCTION(Server, Reliable) void ServerClaimTerritory(ADATerritoryVolume* Territory);
	UFUNCTION(Server, Reliable) void ServerReleaseTerritory(ADATerritoryVolume* Territory);
	UFUNCTION(Server, Reliable) void ServerDeclareSiege(ADATerritoryVolume* Territory);
	UFUNCTION(Server, Reliable) void ServerSetSiegeWindow(ADATerritoryVolume* Territory, int32 HourOfWeek);

	/** Unreliable so a client spamming bad requests cannot fill its own reliable buffer from our side. */
	UFUNCTION(Client, Unreliable) void ClientGuildResult(EDAGuildAction Action, EDAGuildResult Result);
	UFUNCTION(Client, Unreliable) void ClientTerritoryResult(EDATerritoryAction Action, EDATerritoryResult Result);

	/** Server: false (and the client told) when requests come too fast. */
	bool PassRateLimit();
	void ReplyGuild(EDAGuildAction Action, EDAGuildResult Result);
	void ReplyTerritory(EDATerritoryAction Action, EDATerritoryResult Result);

	UFUNCTION()
	void OnRep_Public();

	UFUNCTION()
	void OnRep_OwnerView();

	UPROPERTY(ReplicatedUsing = OnRep_Public)
	int64 GuildId = 0;

	UPROPERTY(ReplicatedUsing = OnRep_Public)
	FString GuildName;

	UPROPERTY(ReplicatedUsing = OnRep_Public)
	FString GuildTag;

	UPROPERTY(ReplicatedUsing = OnRep_Public)
	EDAGuildRank Rank = EDAGuildRank::Recruit;

	UPROPERTY(ReplicatedUsing = OnRep_OwnerView)
	TArray<FDAGuildMemberView> Members;

	UPROPERTY(ReplicatedUsing = OnRep_OwnerView)
	TArray<FDAGuildInviteView> Invites;

	UPROPERTY(ReplicatedUsing = OnRep_OwnerView)
	int64 Treasury = 0;

	double LastRequestTime = -1.0;
};

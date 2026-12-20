// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Infamy/DAInfamyTypes.h"
#include "Zones/DAZoneRiskTypes.h"
#include "DAPartyTypes.generated.h"

/**
 * Server-assigned party identity. Parties are short-lived groups (not saved), so ids only need to be unique for the
 * life of the server process. Clients never pick one.
 */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAPartyId
{
	GENERATED_BODY()

	FDAPartyId() = default;
	explicit FDAPartyId(int64 InValue) : Value(InValue) {}

	/** 0 = no party. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Party")
	int64 Value = 0;

	bool IsValid() const { return Value > 0; }
	bool operator==(const FDAPartyId& Other) const { return Value == Other.Value; }
	bool operator!=(const FDAPartyId& Other) const { return Value != Other.Value; }
	friend uint32 GetTypeHash(const FDAPartyId& Id) { return GetTypeHash(Id.Value); }
	FString ToString() const { return FString::Printf(TEXT("P%lld"), Value); }
};

/** Why a party request did or did not happen. Every refusal leaves the roster untouched. */
UENUM(BlueprintType)
enum class EDAPartyResult : uint8
{
	Ok,
	/** A player key is empty or names nobody the server knows. */
	InvalidPlayer,
	CannotTargetSelf,
	/** The acting player is not in a party. */
	NotInParty,
	/** Only the leader may do this (or, for invites, members when the rules allow it). */
	NotLeader,
	/** The target is not in the acting player's party. */
	NotAMember,
	/** The invited player is already in a party. */
	TargetInParty,
	/** The answering player is already in a party; leave it first. */
	AlreadyInParty,
	/** The party is at the size cap. */
	PartyFull,
	/** No open invite from that player (never sent, expired, declined, or no longer valid). */
	NoInvite,
	/** The invited player already has as many open invites as the rules allow. */
	TooManyInvites,
	/** Requests are arriving faster than the server accepts them. */
	RateLimited,
	/** No party subsystem, or the request came from somewhere other than the server. */
	ServerError,
};

/** Something that happened to a party, after it happened. For views, chat system lines and logs. */
UENUM(BlueprintType)
enum class EDAPartyEventType : uint8
{
	/** Player invited Other (Other is the inviter). */
	InviteSent,
	/** Player declined Other's invite. */
	InviteDeclined,
	/** Player's invite from Other ran out. */
	InviteExpired,
	/** A party was formed with Player as leader. */
	Formed,
	/** Player joined. */
	Joined,
	/** Player left. */
	Left,
	/** Player was removed by Other (the leader). */
	Kicked,
	/** Player was removed for being offline too long. */
	RemovedOffline,
	/** Player is the new leader; Other was the old one (may be empty if they left). */
	LeaderChanged,
	/** The party ended. Player is the last member, if any. */
	Disbanded,
};

USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAPartyEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Party")
	EDAPartyEventType Type = EDAPartyEventType::Joined;

	UPROPERTY(BlueprintReadOnly, Category = "Party")
	FDAPartyId Party;

	UPROPERTY(BlueprintReadOnly, Category = "Party")
	FDAPlayerKey Player;

	UPROPERTY(BlueprintReadOnly, Category = "Party")
	FDAPlayerKey Other;
};

/** Party tuning. Plain data with a Validate, so the rules can be tested without a world. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAPartyRules
{
	GENERATED_BODY()

	/** Most players in one party, the leader included. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Party", meta = (ClampMin = "2", ClampMax = "40"))
	int32 MaxMembers = 5;

	/** How long an invite stays open. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Party", meta = (ClampMin = "5", Units = "s"))
	float InviteLifetimeSeconds = 60.f;

	/** Most open invites one player can have waiting, so nobody can be flooded. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Party", meta = (ClampMin = "1", ClampMax = "50"))
	int32 MaxOpenInvitesPerPlayer = 5;

	/** When false only the leader invites; when true any member can. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Party")
	bool bMembersCanInvite = false;

	/** Party members can hurt each other everywhere. Off by default. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Party|Friendly fire")
	bool bAllowFriendlyFire = false;

	/** Zone tiers where party members can hurt each other even when bAllowFriendlyFire is off (for example Full). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Party|Friendly fire")
	TArray<EDAZoneRiskTier> FriendlyFireZoneTiers;

	/**
	 * Party members within this distance of a creature's death, alive, share the kill credit (quests, coin split,
	 * carcass rights) with the players who fought it. 0 turns shared credit off.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Party|Credit", meta = (ClampMin = "0", Units = "cm"))
	float KillCreditRange = 6000.f;

	/** The killer's party members share the killer's exclusive loot window on a player's remains. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Party|Credit")
	bool bShareKillerLootWindow = true;

	/**
	 * After two players stop being in a party together, infamy still treats them as associated for this long, so a
	 * party can't hand a bounty to a member by leaving, killing and regrouping. 0 turns it off.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Party|Infamy", meta = (ClampMin = "0", Units = "s"))
	float AssociationGraceSeconds = 600.f;

	/** A member offline this long is removed. 0 keeps offline members until they leave or are kicked. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Party", meta = (ClampMin = "0", Units = "s"))
	float OfflineRemovalSeconds = 300.f;

	/** A leader offline this long hands leadership to the longest-serving online member. 0 never hands over. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Party", meta = (ClampMin = "0", Units = "s"))
	float LeaderHandoverSeconds = 60.f;

	/** True when party members may hurt each other in Tier under these rules. */
	bool AllowsFriendlyFireIn(EDAZoneRiskTier Tier) const { return bAllowFriendlyFire || FriendlyFireZoneTiers.Contains(Tier); }

	/** False (with a reason) for values the rules can't run on. Bad assets fall back to the built-in defaults. */
	bool Validate(FString& OutError) const;
};

/** Party tuning designers edit. */
UCLASS(BlueprintType, Const)
class DAGAMEPLAY_API UDAPartyRulesAsset : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Party", meta = (ShowOnlyInnerProperties))
	FDAPartyRules Rules;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};

/** One party member as the owning client sees them. Health comes from the member's own replicated attributes. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAPartyMemberView
{
	GENERATED_BODY()

	/** Stable player id; what Kick and TransferLeadership take, and how the frame finds their player state. */
	UPROPERTY(BlueprintReadOnly, Category = "Party")
	FString PlayerKey;

	UPROPERTY(BlueprintReadOnly, Category = "Party")
	FString DisplayName;

	UPROPERTY(BlueprintReadOnly, Category = "Party")
	bool bLeader = false;

	UPROPERTY(BlueprintReadOnly, Category = "Party")
	bool bOnline = false;

	bool operator==(const FDAPartyMemberView& Other) const
	{
		return PlayerKey == Other.PlayerKey && DisplayName == Other.DisplayName && bLeader == Other.bLeader && bOnline == Other.bOnline;
	}
};

/** An open invite to this player. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAPartyInviteView
{
	GENERATED_BODY()

	/** What RequestRespondToInvite takes. */
	UPROPERTY(BlueprintReadOnly, Category = "Party")
	FString InviterKey;

	UPROPERTY(BlueprintReadOnly, Category = "Party")
	FString InviterName;

	/** Server world seconds (compare with the game state's server time). */
	UPROPERTY(BlueprintReadOnly, Category = "Party")
	double ExpiresAtServerTime = 0.0;

	bool operator==(const FDAPartyInviteView& Other) const
	{
		return InviterKey == Other.InviterKey && InviterName == Other.InviterName && ExpiresAtServerTime == Other.ExpiresAtServerTime;
	}
};

/** One member of a party, server side. */
struct DAGAMEPLAY_API FDAPartyMember
{
	FDAPlayerKey Player;
	/** Server world seconds; the longest-serving member takes over when a leader goes. */
	double JoinedAt = 0.0;
	/** Server world seconds they went offline, or negative while online. */
	double OfflineSince = -1.0;

	bool IsOnline() const { return OfflineSince < 0.0; }
};

struct DAGAMEPLAY_API FDAParty
{
	FDAPartyId Id;
	FDAPlayerKey Leader;
	/** In join order. */
	TArray<FDAPartyMember> Members;

	const FDAPartyMember* FindMember(const FDAPlayerKey& Player) const
	{
		return Members.FindByPredicate([&Player](const FDAPartyMember& Member) { return Member.Player == Player; });
	}
	FDAPartyMember* FindMember(const FDAPlayerKey& Player)
	{
		return Members.FindByPredicate([&Player](const FDAPartyMember& Member) { return Member.Player == Player; });
	}
};

/**
 * An open invite. It names the inviter, not a party: a solo inviter forms a party when it is accepted, and an
 * inviter who is in a party brings the invitee into whatever party they are in at that moment (checked again then).
 */
struct DAGAMEPLAY_API FDAPartyInvite
{
	FDAPlayerKey Inviter;
	FDAPlayerKey Invitee;
	double ExpiresAt = 0.0;
};

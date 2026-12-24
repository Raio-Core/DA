// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Infamy/DAInfamyTypes.h"
#include "DAGuildTypes.generated.h"

/**
 * Server-assigned guild identity. Never chosen or sent by a client except to name a guild the server already knows
 * (an invite to answer), and then it is checked against the roster.
 */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAGuildId
{
	GENERATED_BODY()

	FDAGuildId() = default;
	explicit FDAGuildId(int64 InValue) : Value(InValue) {}

	/** 0 = no guild. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Guild")
	int64 Value = 0;

	bool IsValid() const { return Value > 0; }
	bool operator==(const FDAGuildId& Other) const { return Value == Other.Value; }
	bool operator!=(const FDAGuildId& Other) const { return Value != Other.Value; }
	friend uint32 GetTypeHash(const FDAGuildId& Id) { return GetTypeHash(Id.Value); }
	FString ToString() const { return FString::Printf(TEXT("G%lld"), Value); }
};

/** Guild rank. Order matters: a higher value outranks a lower one. */
UENUM(BlueprintType)
enum class EDAGuildRank : uint8
{
	Recruit UMETA(DisplayName = "Recruit"),
	Member UMETA(DisplayName = "Member"),
	Officer UMETA(DisplayName = "Officer"),
	Leader UMETA(DisplayName = "Leader"),
};

/** What a guild action came to. Everything but Ok changed nothing. */
UENUM(BlueprintType)
enum class EDAGuildResult : uint8
{
	Ok,
	InvalidPlayer,
	AlreadyInGuild,
	NotInGuild,
	NoSuchGuild,
	NameInvalid,
	NameTaken,
	TagInvalid,
	TagTaken,
	RankTooLow,
	TargetNotInGuild,
	TargetOutranks,
	GuildFull,
	NoInvite,
	InviteExpired,
	AlreadyInvited,
	TooManyInvites,
	JoinCooldown,
	LeaderMustTransfer,
	InvalidRank,
	InvalidAmount,
	NotEnoughTreasury,
	NoCoinBank,
	CoinTransferFailed,
	SiegeLocked,
	RateLimited,
	ServerError,
	/** The player's own save isn't loaded or isn't kept (load failed, second login, session-only ID): no coin moves. */
	SaveNotReady,
	/** The guild still holds coin: the leader withdraws it before the guild can disband, so no coin vanishes. */
	TreasuryNotEmpty,
};

/** Every tunable number for guilds, as plain data so the rules are testable without a world. Placeholders until playtests. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAGuildRules
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Names", meta = (ClampMin = "1", UIMin = "1"))
	int32 MinNameLength = 3;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Names", meta = (ClampMin = "1", UIMin = "1"))
	int32 MaxNameLength = 24;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Names", meta = (ClampMin = "1", UIMin = "1"))
	int32 MinTagLength = 2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Names", meta = (ClampMin = "1", UIMin = "1"))
	int32 MaxTagLength = 4;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Membership", meta = (ClampMin = "1", UIMin = "1"))
	int32 MaxMembers = 200;

	/** Seconds an invite stays open. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Membership", meta = (ClampMin = "1", UIMin = "1", Units = "s"))
	int64 InviteLifetimeSeconds = 600;

	/** Open invites one guild may have at once, so a guild can't spam the server. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Membership", meta = (ClampMin = "1", UIMin = "1"))
	int32 MaxOpenInvitesPerGuild = 20;

	/**
	 * Seconds after leaving or being removed from a guild before a player may join or found another. Stops players
	 * hopping sides around a siege.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Membership", meta = (ClampMin = "0", UIMin = "0", Units = "s"))
	int64 JoinCooldownSeconds = 24 * 3600;

	// ---- Who may do what (lowest rank that may) ----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Permissions")
	EDAGuildRank InviteRank = EDAGuildRank::Officer;

	/** Remove a member. Always only members of a lower rank than the one removing them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Permissions")
	EDAGuildRank KickRank = EDAGuildRank::Officer;

	/** Change a member's rank. Only below your own rank, and never to your own rank or above. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Permissions")
	EDAGuildRank SetRankRank = EDAGuildRank::Officer;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Permissions")
	EDAGuildRank WithdrawRank = EDAGuildRank::Leader;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Permissions")
	EDAGuildRank ClaimTerritoryRank = EDAGuildRank::Officer;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Permissions")
	EDAGuildRank ReleaseTerritoryRank = EDAGuildRank::Leader;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Permissions")
	EDAGuildRank DeclareSiegeRank = EDAGuildRank::Officer;

	/** Choose the weekly window a held territory can be sieged in. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Permissions")
	EDAGuildRank SetSiegeWindowRank = EDAGuildRank::Leader;

	/** False with a reason when the numbers can't work. */
	bool Validate(FString& OutError) const;
};

/** Guild tuning designers edit. */
UCLASS(BlueprintType, Const)
class DAGAMEPLAY_API UDAGuildRulesAsset : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Guild", meta = (ShowOnlyInnerProperties))
	FDAGuildRules Rules;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};

/** One member of a guild. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAGuildMember
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Guild")
	FDAPlayerKey Player;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Guild")
	EDAGuildRank Rank = EDAGuildRank::Recruit;

	/** UTC unix seconds. Decides whether the member may fight in a siege declared before or after they joined. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Guild")
	int64 JoinedAt = 0;
};

/** One guild, as the server keeps it. Plain data. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAGuild
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Guild")
	FDAGuildId Id;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Guild")
	FString Name;

	/** Short tag shown on nameplates ("ASH"). Stored upper case. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Guild")
	FString Tag;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Guild")
	int64 CreatedAt = 0;

	/** Coins the guild owns. Claims, upkeep and siege declarations are paid from here. Never negative. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Guild")
	int64 Treasury = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Guild")
	TArray<FDAGuildMember> Members;

	const FDAGuildMember* FindMember(const FDAPlayerKey& Player) const;
	FDAGuildMember* FindMember(const FDAPlayerKey& Player);
	const FDAGuildMember* GetLeader() const;
	int32 NumMembers() const { return Members.Num(); }
};

/** An open invite. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAGuildInvite
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Guild")
	FDAGuildId Guild;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Guild")
	FDAPlayerKey Invitee;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Guild")
	FDAPlayerKey InvitedBy;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Guild")
	int64 ExpiresAt = 0;
};

/**
 * Moves coins between a player's own coins and a guild treasury. The server uses FDAWalletGuildBank (player
 * wallets); tests use a fake. DAGuildTreasury drives it so a failed step is always undone.
 */
class DAGAMEPLAY_API IDAGuildCoinBank
{
public:
	virtual ~IDAGuildCoinBank() = default;

	/** Takes Amount from Player's own coins. All or nothing. */
	virtual bool TakeFromPlayer(const FDAPlayerKey& Player, int64 Amount) = 0;

	/** Gives Amount to Player. False if it could not be paid (offline with no store); the treasury keeps it then. */
	virtual bool GiveToPlayer(const FDAPlayerKey& Player, int64 Amount) = 0;
};

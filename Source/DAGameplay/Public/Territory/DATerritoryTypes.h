// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Guilds/DAGuildTypes.h"
#include "Zones/DAZoneRiskTypes.h"
#include "DATerritoryTypes.generated.h"

/** What a territory or siege action came to. Everything but Ok changed nothing. */
UENUM(BlueprintType)
enum class EDATerritoryResult : uint8
{
	Ok,
	UnknownTerritory,
	SafeZone,
	AlreadyOwned,
	Unowned,
	NotOwner,
	OwnGuild,
	NotInGuild,
	RankTooLow,
	NotEnoughMembers,
	TooManyTerritories,
	NotEnoughTreasury,
	SiegePending,
	Protected,
	TooManySieges,
	RedeclareCooldown,
	InvalidWindow,
	WindowCooldown,
	NoSuchSiege,
	SiegeNotActive,
	BadObjectiveData,
	NotInTerritory,
	RateLimited,
	ServerError,
	/** The guild has no Keep here that is big enough to claim with. */
	NoKeep,
};

/** Where a siege is in its life. */
UENUM(BlueprintType)
enum class EDASiegePhase : uint8
{
	/** Declared; waiting for its window. */
	Scheduled,
	/** Inside its window; objectives can be taken. */
	Active,
	AttackersWon,
	DefendersWon,
	/** Called off before it ended (a guild or the territory went away). */
	Cancelled,
};

/** How often a territory's siege window comes round. */
UENUM(BlueprintType)
enum class EDASiegeWindowCycle : uint8
{
	/** Every day at the owner's hour. Only the hour of the day of a window's hour of the week counts. */
	Daily,
	/** Once a week. */
	Weekly,
};

UENUM(BlueprintType)
enum class EDASiegeSide : uint8
{
	None,
	Attacker,
	Defender,
};

/**
 * Tuning for every territory and siege, as plain data. Placeholder numbers until playtests.
 * Times are seconds; siege windows are in UTC hours of the week, Monday 00:00 UTC = 0 (NA evenings are 00-06 UTC).
 */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDATerritoryRules
{
	GENERATED_BODY()

	// ---- Claims ----

	/** Heartland is crown land: no claims there unless this is on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Claims")
	bool bAllowSafeZoneClaims = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Claims", meta = (ClampMin = "1", UIMin = "1"))
	int32 MinMembersToClaim = 3;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Claims", meta = (ClampMin = "1", UIMin = "1"))
	int32 MaxTerritoriesPerGuild = 3;

	/** A fresh claim can't be sieged for this long. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Claims", meta = (ClampMin = "0", UIMin = "0", Units = "s"))
	int64 ClaimProtectionSeconds = 24 * 3600;

	// ---- Upkeep ----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Upkeep", meta = (ClampMin = "60", UIMin = "60", Units = "s"))
	int64 UpkeepIntervalSeconds = 24 * 3600;

	/** Upkeep missed this many times in a row and the territory is released. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Upkeep", meta = (ClampMin = "1", UIMin = "1"))
	int32 MaxMissedUpkeep = 3;

	// ---- Declaring ----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Declaring", meta = (ClampMin = "1", UIMin = "1"))
	int32 MinMembersToDeclare = 5;

	/** Sieges a guild may have declared at once (scheduled or running). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Declaring", meta = (ClampMin = "1", UIMin = "1"))
	int32 MaxSiegesPerAttacker = 1;

	/** A siege starts at the territory's first window that opens at least this long after it is declared. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Declaring", meta = (ClampMin = "0", UIMin = "0", Units = "s"))
	int64 MinNoticeSeconds = 24 * 3600;

	/** After a failed siege, the same attacker can't declare on the same territory again for this long. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Declaring", meta = (ClampMin = "0", UIMin = "0", Units = "s"))
	int64 RedeclareCooldownSeconds = 7 * 24 * 3600;

	// ---- Windows ----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Windows")
	EDASiegeWindowCycle WindowCycle = EDASiegeWindowCycle::Daily;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Windows", meta = (ClampMin = "600", UIMin = "600", Units = "s"))
	int64 WindowDurationSeconds = 3 * 3600;

	/** How often an owner may move their window. A move never changes a siege already scheduled. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Windows", meta = (ClampMin = "0", UIMin = "0", Units = "s"))
	int64 WindowChangeCooldownSeconds = 7 * 24 * 3600;

	// ---- Fighting ----

	/** Seconds attackers alone on an objective need to take it from the defenders. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fighting", meta = (ClampMin = "1.0", UIMin = "1.0", Units = "s"))
	float CaptureSeconds = 120.f;

	/** How fast defenders alone push an objective back, relative to the attackers' capture speed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fighting", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float DefenderRecaptureMultiplier = 1.f;

	/** Attackers win when they hold every objective at once for this long. Otherwise defenders win at window end. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fighting", meta = (ClampMin = "0.0", UIMin = "0.0", Units = "s"))
	float HoldAllSecondsToWin = 60.f;

	/** The longest step one objective update may cover, so a server hitch can't hand out a capture. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fighting", meta = (ClampMin = "0.1", UIMin = "0.1", Units = "s"))
	float MaxObjectiveStepSeconds = 5.f;

	// ---- After a siege ----

	/** A captured territory can't be sieged for this long. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "After", meta = (ClampMin = "0", UIMin = "0", Units = "s"))
	int64 CaptureProtectionSeconds = 72 * 3600;

	/** A successfully defended territory can't be sieged for this long. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "After", meta = (ClampMin = "0", UIMin = "0", Units = "s"))
	int64 DefenceProtectionSeconds = 48 * 3600;

	bool Validate(FString& OutError) const;
};

/** Territory and siege tuning designers edit. */
UCLASS(BlueprintType, Const)
class DAGAMEPLAY_API UDATerritoryRulesAsset : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Territory", meta = (ShowOnlyInnerProperties))
	FDATerritoryRules Rules;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};

/** One claimable territory as plain data. Built from a UDATerritoryDefinition and the zone it sits in. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDATerritoryDefinitionData
{
	GENERATED_BODY()

	/** Stable ID for saves and logs ("Ashford_Keep"). Must be unique per world. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Territory")
	FName TerritoryId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Territory")
	FText DisplayName;

	/** Filled in by the server from the zone risk volumes at the territory's centre. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Territory")
	EDAZoneRiskTier ZoneTier = EDAZoneRiskTier::Partial;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Territory", meta = (ClampMin = "0", UIMin = "0"))
	int64 ClaimCost = 1000;

	/** Taken from the owner's treasury every upkeep interval. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Territory", meta = (ClampMin = "0", UIMin = "0"))
	int64 UpkeepCost = 100;

	/** Taken from the attacker's treasury when they declare. Spent once the siege is fought; refunded if called off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Territory", meta = (ClampMin = "0", UIMin = "0"))
	int64 DeclarationCost = 500;

	/** Capture points in a siege here. Place one ADASiegeObjective per index (0..N-1). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Territory", meta = (ClampMin = "1", ClampMax = "8", UIMin = "1", UIMax = "8"))
	int32 NumObjectives = 3;

	/** Weekly window a new owner starts with, UTC hour of week (Monday 00:00 = 0). 122 = Saturday 02:00 UTC. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Territory", meta = (ClampMin = "0", ClampMax = "167", UIMin = "0", UIMax = "167"))
	int32 DefaultWindowHourOfWeek = 122;

	/** The regional market this territory covers, for a future owner's tax share. None = no market. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Territory")
	FName MarketRegionId;

	/** Towns (their region ids) that pay tax to the owner. Empty = every settlement that stands on the territory. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Territory")
	TArray<FName> TaxedTowns;
};

/** A claimable territory designers edit. Territory volumes point at one. */
UCLASS(BlueprintType, Const)
class DAGAMEPLAY_API UDATerritoryDefinition : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Territory", meta = (ShowOnlyInnerProperties))
	FDATerritoryDefinitionData Data;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};

/** Who holds a territory now. Plain data. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDATerritoryState
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Territory")
	FDATerritoryDefinitionData Definition;

	/** Invalid when nobody holds it. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Territory")
	FDAGuildId Owner;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Territory")
	int64 HeldSince = 0;

	/** No siege can be declared before this (UTC unix seconds). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Territory")
	int64 ProtectedUntil = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Territory")
	int64 NextUpkeepAt = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Territory")
	int32 MissedUpkeep = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Territory")
	int32 WindowHourOfWeek = 0;

	/** When the window was last moved; 0 = the owner may move it now. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Territory")
	int64 WindowChangedAt = 0;

	/** The scheduled or running siege here, 0 when none. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Territory")
	int64 SiegeId = 0;

	bool IsOwned() const { return Owner.IsValid(); }
};

/** One capture point in a running siege. Progress 0 = held by the defenders, 1 = taken by the attackers. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDASiegeObjectiveState
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Siege")
	float Progress = 0.f;

	/** Flips to Attacker when progress reaches 1 and back to Defender only when it returns to 0. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Siege")
	EDASiegeSide Holder = EDASiegeSide::Defender;
};

/** Eligible fighters standing on one objective this step, counted by the server. */
struct DAGAMEPLAY_API FDASiegePresence
{
	int32 Attackers = 0;
	int32 Defenders = 0;
};

/** One siege. Plain data. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDASiege
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Siege")
	int64 Id = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Siege")
	FName TerritoryId;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Siege")
	FDAGuildId Attacker;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Siege")
	FDAGuildId Defender;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Siege")
	FDAPlayerKey DeclaredBy;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Siege")
	int64 DeclaredAt = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Siege")
	int64 StartsAt = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Siege")
	int64 EndsAt = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Siege")
	EDASiegePhase Phase = EDASiegePhase::Scheduled;

	/** The declaration cost held for a refund if the siege is called off. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Siege")
	int64 EscrowedCost = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Siege")
	TArray<FDASiegeObjectiveState> Objectives;

	/** Seconds the attackers have held every objective at once, without a break. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Siege")
	float AllHeldSeconds = 0.f;

	bool IsOpen() const { return Phase == EDASiegePhase::Scheduled || Phase == EDASiegePhase::Active; }
	bool Involves(const FDAGuildId& Guild) const { return Guild.IsValid() && (Attacker == Guild || Defender == Guild); }
};

UENUM(BlueprintType)
enum class EDATerritoryEventType : uint8
{
	Claimed,
	Released,
	UpkeepPaid,
	UpkeepMissed,
	LostToUpkeep,
	WindowChanged,
	SiegeDeclared,
	SiegeStarted,
	ObjectiveTaken,
	ObjectiveRetaken,
	SiegeWonByAttackers,
	SiegeWonByDefenders,
	SiegeCancelled,
	/** The attackers broke the Keep. SiegeWonByAttackers follows. */
	KeepBroken,
	TaxCollected,
};

/** Something the territory map changed, for logs, replication and UI. Coins are the amount that moved, if any. */
struct DAGAMEPLAY_API FDATerritoryEvent
{
	EDATerritoryEventType Type = EDATerritoryEventType::Claimed;
	FName TerritoryId;
	int64 SiegeId = 0;
	FDAGuildId Guild;
	FDAGuildId OtherGuild;
	int64 Coins = 0;
	int32 ObjectiveIndex = INDEX_NONE;
};

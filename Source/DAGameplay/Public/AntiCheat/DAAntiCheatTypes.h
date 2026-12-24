// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAAntiCheatTypes.generated.h"

class AActor;

/** How far the anti-cheat may go. */
UENUM(BlueprintType)
enum class EDAAntiCheatMode : uint8
{
	/** No checks run. */
	Off,
	/** Checks run and write reports, but never change what happens. For tuning on real play. */
	Observe,
	/** Checks may also refuse or correct what they were asked about. */
	Enforce,
};

/** What a check says about the thing it was asked about. */
UENUM(BlueprintType)
enum class EDACheatVerdict : uint8
{
	/** Nothing wrong. */
	Allow,
	/** Let it happen, but it was reported. */
	Suspicious,
	/** Refuse it: the caller drops the request, or puts the player back where the server had them. */
	Reject,
};

/** Which check wrote a report. */
UENUM(BlueprintType)
enum class EDACheatCheck : uint8
{
	MoveSpeed,
	MoveTeleport,
	MoveFellThroughWorld,
	MoveOffNavMesh,
	HitReach,
	HitAngle,
	HitSwingRate,
	HitDamageCeiling,
	HitImpossibleCrit,
	EconomyDuplicateItem,
	EconomyDuplicateCoin,
	EconomyOrderSanity,
	EconomyUnpaidCraft,
	RequestRate,
	RequestReplay,
	Anomaly,
	/** Passed on by a third-party anti-cheat (IDAAntiCheatProvider). */
	ThirdParty,
};

/** What the statistics layer keeps a rolling score of. */
UENUM(BlueprintType)
enum class EDAAnomalyMetric : uint8
{
	PvPWinRate,
	/** Shots that hit. The game has no hit zones, so this stands in for a headshot rate. */
	RangedHitRate,
	ParryRate,
	GatherRate,
	CraftQualityLuck,
	SkillGainRate,
};

/** One thing a check noticed. Evidence for a person to review; writing one never punishes anybody. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDACheatReport
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "AntiCheat")
	EDACheatCheck Check = EDACheatCheck::MoveSpeed;

	UPROPERTY(BlueprintReadOnly, Category = "AntiCheat")
	EDACheatVerdict Verdict = EDACheatVerdict::Suspicious;

	/** The player's stable key (FDATraderId's key), so a report outlives the session. Never sent to clients. */
	UPROPERTY(NotReplicated, BlueprintReadOnly, Category = "AntiCheat")
	FString PlayerKey;

	/** What was measured, and the most the check allows, in the check's own unit. */
	UPROPERTY(BlueprintReadOnly, Category = "AntiCheat")
	double Measured = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "AntiCheat")
	double Allowed = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "AntiCheat")
	FVector Location = FVector::ZeroVector;

	/** Server world time. */
	UPROPERTY(BlueprintReadOnly, Category = "AntiCheat")
	double ServerSeconds = 0.0;

	/** The item, weapon, region or metric involved, if any. */
	UPROPERTY(BlueprintReadOnly, Category = "AntiCheat")
	FName Subject;
};

/** The newest reports, in fixed memory: once full, each new report replaces the oldest. */
class DAGAMEPLAY_API FDACheatReportRing
{
public:
	/** Empties the ring and makes room for this many reports (at least one). */
	void Reset(int32 InCapacity);

	/** Does nothing before Reset. */
	void Push(const FDACheatReport& Report);

	int32 Num() const { return Reports.Num(); }
	int32 GetCapacity() const { return Capacity; }

	/** Every report since Reset, including those already replaced. */
	int64 GetTotalPushed() const { return TotalPushed; }

	/** Up to MaxCount reports, newest first. */
	TArray<FDACheatReport> GetNewest(int32 MaxCount) const;

private:
	TArray<FDACheatReport> Reports;
	int32 Capacity = 0;
	/** Where the next report goes once the ring is full: the oldest one's place. */
	int32 NextIndex = 0;
	int64 TotalPushed = 0;
};

/** One server tick of a player's movement, all of it the server's own numbers. */
struct FDAMovementSample
{
	const AActor* Player = nullptr;
	FVector From = FVector::ZeroVector;
	FVector To = FVector::ZeroVector;
	/** Server time between From and To. */
	float ServerDeltaSeconds = 0.f;
	/** Movement time the client claimed over the same span. */
	float ClientDeltaSeconds = 0.f;
	/** The movement component's limit for this tick (cm/s). */
	float MaxSpeed = 0.f;
	/** The server moved the player itself: respawn, dungeon door, vault, admin. */
	bool bServerMoved = false;
};

/** One hit about to be applied by FDACombatHits::ServerApply. */
struct FDAHitSample
{
	const AActor* Attacker = nullptr;
	const AActor* Target = nullptr;
	/** Item ID of the weapon, or None when unarmed. */
	FName WeaponId;
	/** Before the guard, crits and armour, as passed to ServerApply. */
	float Damage = 0.f;
	float WeaponBaseDamage = 0.f;
	float WeaponReach = 0.f;
	float SwingSeconds = 0.f;
	bool bCritical = false;
	/** 0 to 100. A critical at 0 cannot happen, unless d20 rolls are on: a natural 20 always is one. */
	float CritChance = 0.f;
	double ServerSeconds = 0.0;
};

enum class EDATransactionKind : uint8
{
	BagChange,
	MarketOrder,
	MarketCollect,
	Craft,
	Trade,
	Bank,
	SkillGain,
};

/** One change to what a player owns or has earned. */
struct FDATransactionSample
{
	const AActor* Player = nullptr;
	EDATransactionKind Kind = EDATransactionKind::BagChange;
	/** The item, recipe or skill. */
	FName Subject;
	/** One marked copy (FDAItemProvenance::InstanceId). Invalid for stackable goods, which carry no mark. */
	FGuid InstanceId;
	/** Items, coins or XP gained. Negative when given up. */
	int64 Quantity = 0;
	int64 Coins = 0;
	double ServerSeconds = 0.0;
};

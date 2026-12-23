// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Items/DAWeaponTypes.h"
#include "DACombatTuning.generated.h"

class UAnimMontage;
class UDACombatTuningDataAsset;
class USoundBase;

/** How one armour class changes the dodge. Each number multiplies the matching one in Combat|Dodge; 1 = unchanged. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDADodgeScale
{
	GENERATED_BODY()

	FDADodgeScale() = default;
	FDADodgeScale(float InDistance, float InStaminaCost) : Distance(InDistance), StaminaCost(InStaminaCost) {}

	/** How far the roll carries. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dodge", meta = (ClampMin = "0.0"))
	float Distance = 1.f;

	/** What it costs. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dodge", meta = (ClampMin = "0.0"))
	float StaminaCost = 1.f;

	/** How long the invulnerability window stays open. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dodge", meta = (ClampMin = "0.0"))
	float InvulnerabilitySeconds = 1.f;

	/** How long until the next dodge. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dodge", meta = (ClampMin = "0.0"))
	float CooldownSeconds = 1.f;
};

/** The dodge by heaviest worn armour class: light gear rolls as set, mail and plate roll shorter and pay more. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDADodgeArmourScales
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dodge")
	FDADodgeScale Unarmoured;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dodge")
	FDADodgeScale Cloth;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dodge")
	FDADodgeScale Leather = FDADodgeScale(0.95f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dodge")
	FDADodgeScale Mail = FDADodgeScale(0.85f, 1.2f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dodge")
	FDADodgeScale Plate = FDADodgeScale(0.7f, 1.35f);

	const FDADodgeScale& Get(EDAArmourClass Armour) const;
};

/**
 * Designer-tunable Stage 1 Combat System parameters.
 * The numbers every fight uses are in Project Settings > Game > DarkAge Combat. A UDACombatTuningDataAsset set on one
 * ability or character replaces them for that class only. Code reads them through Get().
 */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDACombatTuningSettings
{
	GENERATED_BODY()

	/** The numbers to fight with: Override's if one is set, otherwise the project's (Project Settings > Game > DarkAge Combat). */
	static const FDACombatTuningSettings& Get(const UDACombatTuningDataAsset* Override = nullptr);

	/** Opening window (seconds) after raising block that counts as a timed parry. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Block & Parry", meta = (ClampMin = "0.05", ClampMax = "1.0", Units = "s"))
	float ParryWindowSeconds = 0.22f;

	/** After a parry window opens, raising the guard again this soon only blocks. Stops tapping block from parrying everything. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Block & Parry", meta = (ClampMin = "0.0", Units = "s"))
	float ParryRetrySeconds = 0.8f;

	/** Width of the arc in front of the defender that a raised guard covers. Hits from outside it land as if there were no guard. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Block & Parry", meta = (ClampMin = "10.0", ClampMax = "360.0", Units = "deg"))
	float GuardArcDegrees = 120.f;

	/** Seconds a melee attacker reels after being parried. 0 = a parry only wears posture down. Enemies scale it with ParryStaggerScale. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Parry Stagger", meta = (ClampMin = "0.0", ClampMax = "10.0", Units = "s"))
	float ParryStaggerSeconds = 1.f;

	/**
	 * An attacker further than this from whoever parried only loses posture: no stagger, no riposte. Keeps enemy archers,
	 * slingers and long charges, whose attacks share the melee path, from reeling across the field. 0 = no limit.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Parry Stagger", meta = (ClampMin = "0.0", Units = "cm"))
	float ParryStaggerMaxDistance = 400.f;

	/** What the parried attacker can't do while reeling. Anything locked that is already under way is cut short. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Parry Stagger")
	bool bParryStaggerLocksAttacks = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Parry Stagger")
	bool bParryStaggerLocksGuard = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Parry Stagger")
	bool bParryStaggerLocksDodge = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Parry Stagger")
	bool bParryStaggerLocksHealing = true;

	/** Movement speed multiplier for a player reeling from a parry. Enemies stand still while their attacks are locked. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Parry Stagger", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ParryStaggerMoveSpeedMultiplier = 0.3f;

	/** Played by a parried player, and stopped when the stagger ends. Enemies have their own slot on their definition. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Parry Stagger")
	TSoftObjectPtr<UAnimMontage> ParryStaggerMontage;

	/** Heard where the parried attacker stands. An enemy definition can replace it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Parry Stagger")
	TSoftObjectPtr<USoundBase> ParryStaggerSound;

	/** Seconds after a parry in which a melee hit on the attacker counts as a riposte. 0 = no ripostes. May outlast the stagger. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Riposte", meta = (ClampMin = "0.0", ClampMax = "10.0", Units = "s"))
	float RiposteWindowSeconds = 1.f;

	/** Damage multiplier of a riposte. Against a broken posture the higher of the two multipliers counts, never both. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Riposte", meta = (ClampMin = "1.0"))
	float RiposteDamageMultiplier = 1.5f;

	/** Only whoever parried gets the riposte. Off = anyone's melee hit does. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Riposte")
	bool bRiposteOnlyByParrier = true;

	/** The first riposte to land closes the window. Off = every hit inside it gets the bonus. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Riposte")
	bool bRiposteEndsOnHit = true;

	/** Fraction of incoming HP damage absorbed by a regular block (0.75 = 75% blocked). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Block & Parry", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float BlockDamageMitigation = 0.75f;

	/** Stamina drained from the defender per blocked hit. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Block & Parry", meta = (ClampMin = "0.0"))
	float BlockStaminaCostPerHit = 12.f;

	/** Posture damage dealt to a blocking defender by a light attack. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Posture", meta = (ClampMin = "0.0"))
	float PostureDamageFromLight = 15.f;

	/** Posture damage dealt to a blocking defender by a heavy attack. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Posture", meta = (ClampMin = "0.0"))
	float PostureDamageFromHeavy = 35.f;

	/** Share of the posture damage above that a hit deals when it lands on someone not guarding. 0 = only blocked hits wear posture down. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Posture", meta = (ClampMin = "0.0", ClampMax = "2.0"))
	float UnguardedPostureFraction = 0.5f;

	/** Damage multiplier against someone whose posture is broken: the short critical window. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Posture", meta = (ClampMin = "1.0"))
	float PostureBrokenDamageMultiplier = 1.5f;

	/** Posture damage reflected onto the attacker when the defender lands a timed parry. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Posture", meta = (ClampMin = "0.0"))
	float ParryAttackerPostureDamage = 45.f;

	/** Stun duration (seconds) when posture reaches zero. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Posture", meta = (ClampMin = "0.2", Units = "s"))
	float PostureBreakDurationSeconds = 2.5f;

	/** Posture regenerated per second once delay expires. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Posture", meta = (ClampMin = "0.0"))
	float PostureRegenPerSecond = 12.f;

	/** Seconds after taking posture damage before posture starts regenerating. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Posture", meta = (ClampMin = "0.0", Units = "s"))
	float PostureRegenDelaySeconds = 2.0f;

	/** Movement speed multipliers while guarding, stunned by a posture break, and downed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Movement", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float BlockingMoveSpeedMultiplier = 0.55f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Movement", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float PostureBrokenMoveSpeedMultiplier = 0.2f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Movement", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DownedMoveSpeedMultiplier = 0.35f;

	/** Ground a dodge covers, before the armour scale. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Dodge", meta = (ClampMin = "0.0", Units = "cm"))
	float DodgeDistance = 500.f;

	/** Seconds the roll lasts. Nothing else can be started until it ends. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Dodge", meta = (ClampMin = "0.05", ClampMax = "3.0", Units = "s"))
	float DodgeDurationSeconds = 0.4f;

	/** Seconds into the roll before hits start to miss. 0 = from the first instant. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Dodge", meta = (ClampMin = "0.0", Units = "s"))
	float DodgeInvulnerabilityStartSeconds = 0.f;

	/** How long hits do nothing. Always over when the roll is. 0 = a dodge only moves you. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Dodge", meta = (ClampMin = "0.0", Units = "s"))
	float DodgeInvulnerabilitySeconds = 0.2f;

	/** Stamina a dodge costs, before the armour scale. With less than that it does not start. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Dodge", meta = (ClampMin = "0.0"))
	float DodgeStaminaCost = 25.f;

	/** Seconds before dodging again, counted from the start of the roll. 0 = as soon as the roll is over. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Dodge", meta = (ClampMin = "0.0", Units = "s"))
	float DodgeCooldownSeconds = 0.8f;

	/** Count the cooldown from the end of the roll instead. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Dodge")
	bool bDodgeCooldownStartsAfterRoll = false;

	/** The server lets a remote player dodge this much early, so uneven lag does not refuse a dodge their own screen allowed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Dodge", meta = (ClampMin = "0.0", ClampMax = "0.5", Units = "s"))
	float DodgeCooldownLagGraceSeconds = 0.1f;

	/** Fastest a character still moves when the roll ends. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Dodge", meta = (ClampMin = "0.0", Units = "cm/s"))
	float DodgeExitSpeed = 300.f;

	/** Allow dodging while jumping or falling. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Dodge")
	bool bDodgeInAir = false;

	/** Distance, cost, invulnerability and cooldown by the heaviest armour worn. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Dodge")
	FDADodgeArmourScales DodgeArmourScales;

	/** Played by whoever dodges. Use an in-place clip: the roll itself moves the character. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Dodge")
	TSoftObjectPtr<UAnimMontage> DodgeMontage;

	/** Speed the montage up or down so it lasts exactly as long as the roll. Off = its own speed, cut off when the roll ends. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Dodge")
	bool bFitDodgeMontageToRoll = true;

	/** Heard where the dodge starts. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Dodge")
	TSoftObjectPtr<USoundBase> DodgeSound;

	/** Damage multiplier for heavy melee attacks relative to the weapon's light BaseDamage. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Heavy", meta = (ClampMin = "1.0"))
	float HeavyAttackDamageMultiplier = 1.65f;

	/** Stamina cost multiplier for heavy melee attacks. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Heavy", meta = (ClampMin = "1.0"))
	float HeavyAttackStaminaMultiplier = 1.75f;

	/** Hit delay / swing duration multiplier for heavy melee attacks. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Heavy", meta = (ClampMin = "1.0"))
	float HeavyAttackDurationMultiplier = 1.35f;

	/** Seconds a player stays in State.Downed before bleeding out or respawning at a shrine. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Downed", meta = (ClampMin = "1.0", Units = "s"))
	float DownedDurationSeconds = 20.f;

	/** Fraction of MaxHealth restored when revived from State.Downed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Downed", meta = (ClampMin = "0.05", ClampMax = "1.0"))
	float ReviveHealthFraction = 0.35f;

	/** Seconds a helper must stay beside a downed player to get them up. The bleedout waits meanwhile. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Downed", meta = (ClampMin = "0.5", Units = "s"))
	float ReviveDurationSeconds = 4.f;

	/** The helper may drift this far from the downed player before the revive is broken off. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Downed", meta = (ClampMin = "100.0", Units = "cm"))
	float ReviveMaxDistance = 350.f;

	/** A player's heavy melee attack finishes off a downed player. Off = the downed can only bleed out or be helped up. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Downed")
	bool bHeavyAttackExecutes = true;

	/** Total HP restored over a bandage/remedy channel. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Healing", meta = (ClampMin = "1.0"))
	float BandageTotalHeal = 45.f;

	/** Total duration (seconds) of a bandage/remedy heal-over-time channel. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Healing", meta = (ClampMin = "0.5", Units = "s"))
	float BandageDurationSeconds = 4.5f;

	/** Interval (seconds) between heal ticks during a bandage/remedy channel. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Healing", meta = (ClampMin = "0.1", Units = "s"))
	float BandageTickIntervalSeconds = 0.5f;

	/** Required out-of-combat time (seconds) before bandages/remedies can be applied. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Healing", meta = (ClampMin = "0.0", Units = "s"))
	float BandageOutOfCombatDelaySeconds = 4.0f;
};

UCLASS(BlueprintType)
class DAGAMEPLAY_API UDACombatTuningDataAsset : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat", meta = (ShowOnlyInnerProperties))
	FDACombatTuningSettings Settings;
};

/** Outcome of resolving an incoming hit against a defender's Block / Parry / Posture state. */
struct DAGAMEPLAY_API FDADefenseResolution
{
	bool bParried = false;
	bool bBlocked = false;
	bool bPostureBroken = false;
	float FinalHealthDamage = 0.f;
	float DefenderPostureDamage = 0.f;
	float DefenderStaminaCost = 0.f;
	float AttackerPostureDamage = 0.f;
};

/** One dodge, worked out from the tuning and the armour worn. */
struct DAGAMEPLAY_API FDADodgePlan
{
	float Distance = 0.f;
	float DurationSeconds = 0.f;
	/** The invulnerability window, in seconds from the start of the roll. Start == End means there is none. */
	float InvulnerabilityStart = 0.f;
	float InvulnerabilityEnd = 0.f;
	float StaminaCost = 0.f;
	/** From the start of the roll. */
	float CooldownSeconds = 0.f;

	bool HasInvulnerability() const { return InvulnerabilityEnd > InvulnerabilityStart; }
};

/** Pure, deterministic combat math helpers for Stage 1 (testable without a UWorld). */
struct DAGAMEPLAY_API FDACombatRules
{
	/**
	 * What one hit does to a defender. bDefenderParrying and bDefenderBlocking must already account for facing
	 * (IsInGuardArc). bDefenderPostureBroken: already stunned, so the guard is down, posture can't break twice and the
	 * critical multiplier applies. bRiposte: the defender was just parried by this attacker.
	 */
	static FDADefenseResolution ResolveDefense(
		float IncomingDamage,
		bool bDefenderInvulnerable,
		bool bDefenderParrying,
		bool bDefenderBlocking,
		bool bHeavyAttack,
		float DefenderCurrentPosture,
		float DefenderCurrentStamina,
		const FDACombatTuningSettings& Tuning,
		bool bDefenderPostureBroken = false,
		bool bRiposte = false);

	/** True if a hit coming from AttackOrigin meets a guard facing DefenderForward. Height is ignored. */
	static bool IsInGuardArc(
		const FVector& DefenderLocation,
		const FVector& DefenderForward,
		const FVector& AttackOrigin,
		float ArcDegrees);

	/** True if raising the guard now may open a parry window. */
	static bool CanOpenParryWindow(
		double Now,
		double LastParryWindowTime,
		const FDACombatTuningSettings& Tuning);

	static FDAWeaponStats ComputeHeavyStats(
		const FDAWeaponStats& LightStats,
		const FDACombatTuningSettings& Tuning);

	static float ComputePostureRegen(
		float CurrentPosture,
		float MaxPosture,
		float RegenPerSecond,
		float RegenDelaySeconds,
		float SecondsSinceDamage,
		float DeltaSeconds);

	static float ComputeReviveHealth(
		float MaxHealth,
		const FDACombatTuningSettings& Tuning);

	static bool CanBandageHeal(
		float CurrentHealth,
		float MaxHealth,
		float SecondsSinceCombat,
		bool bBusyInCombat,
		const FDACombatTuningSettings& Tuning);

	static float ComputeBandageTickHeal(
		float CurrentHealth,
		float MaxHealth,
		float TotalHeal,
		float DurationSeconds,
		float TickIntervalSeconds);

	/** Returns > 0 score for valid lock-on candidates inside [0, MaxRange] and Dot >= MinCosHalfAngle; -1 otherwise. */
	static float ScoreLockOnCandidate(
		float Distance,
		float ForwardDot,
		float MaxRange,
		float MinCosHalfAngle);

	/** Movement speed multiplier by heaviest worn armour class (Light=1.0, Leather=0.96, Mail=0.88, Plate=0.82). */
	static float GetArmourMoveSpeedMultiplier(EDAArmourClass Armour);

	/** The dodge someone in this armour makes. */
	static FDADodgePlan ComputeDodge(EDAArmourClass Armour, const FDACombatTuningSettings& Tuning);

	/** Seconds left of a cooldown that started at StartTime. */
	static float ComputeCooldownRemaining(double Now, double StartTime, float CooldownSeconds);
};

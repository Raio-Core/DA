// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Combat/DADodgeTuning.h"
#include "Engine/DataAsset.h"
#include "Items/DAWeaponTypes.h"
#include "DACombatTuning.generated.h"

class UAnimMontage;
class UDACombatTuningDataAsset;
class USoundBase;

/** Durability a shield loses to one blocked light hit, by the weapon that struck it. 0 = that weapon never wears shields. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAShieldWear
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shield Wear", meta = (ClampMin = "0.0"))
	float Unarmed = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shield Wear", meta = (ClampMin = "0.0"))
	float Dagger = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shield Wear", meta = (ClampMin = "0.0"))
	float Sword = 4.f;

	/** Axes hook and split shields: the answer to someone who never lowers theirs. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shield Wear", meta = (ClampMin = "0.0"))
	float Axe = 8.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shield Wear", meta = (ClampMin = "0.0"))
	float Spear = 4.f;

	/** Arrows and other shots. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shield Wear", meta = (ClampMin = "0.0"))
	float Bow = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shield Wear", meta = (ClampMin = "0.0"))
	float Staff = 5.f;

	/** Hits with no weapon class: every enemy and animal attack. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shield Wear", meta = (ClampMin = "0.0"))
	float Other = 4.f;

	float Get(const TOptional<EDAWeaponKind>& Kind) const;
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

	/** Stamina drained every second a guard is held up. 0 = holding is free and only hits cost stamina. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Block & Parry", meta = (ClampMin = "0.0"))
	float GuardStaminaDrainPerSecond = 5.f;

	/** Holding the guard until stamina runs out breaks it. Off = it just drops, and only a blocked hit can break it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Block & Parry")
	bool bHoldingToExhaustionBreaksGuard = true;

	/** Stamina needed to raise the guard, so nobody lifts one that would break at once. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Block & Parry", meta = (ClampMin = "0.0"))
	float MinStaminaToGuard = 10.f;

	/** Stamina drained from the defender per blocked hit. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Block & Parry", meta = (ClampMin = "0.0"))
	float BlockStaminaCostPerHit = 12.f;

	/** Fraction of incoming HP damage absorbed by blocking with an unbroken shield. BlockDamageMitigation is for guarding without one. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Shield", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ShieldDamageMitigation = 0.9f;

	/** Shields lose durability when they block. Off = shields never wear or break. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Shield")
	bool bShieldsWear = true;

	/** Durability lost per blocked hit, by the attacker's weapon class. How much a shield has is MaxDurability on its item (0 = never breaks). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Shield", meta = (EditCondition = "bShieldsWear"))
	FDAShieldWear ShieldWearPerHit;

	/** Heavy attacks wear a shield this many times as much. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Shield", meta = (EditCondition = "bShieldsWear", ClampMin = "0.0"))
	float HeavyShieldWearMultiplier = 2.f;

	/** Seconds a defender reels when their stamina or their shield gives out. 0 = the guard only drops. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Guard Break", meta = (ClampMin = "0.0", ClampMax = "10.0", Units = "s"))
	float GuardBreakStaggerSeconds = 1.2f;

	/** Fraction of the hit that breaks the guard still absorbed. 0 = it lands in full. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Guard Break", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float GuardBreakDamageMitigation = 0.f;

	/** What the defender can't do while reeling from a broken guard. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Guard Break")
	bool bGuardBreakLocksAttacks = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Guard Break")
	bool bGuardBreakLocksGuard = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Guard Break")
	bool bGuardBreakLocksDodge = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Guard Break")
	bool bGuardBreakLocksHealing = true;

	/** Movement speed multiplier while reeling from a broken guard. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Guard Break", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float GuardBreakMoveSpeedMultiplier = 0.3f;

	/** Played by a player whose guard broke, and stopped when the stagger ends. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Guard Break")
	TSoftObjectPtr<UAnimMontage> GuardBreakMontage;

	/** Heard where the defender stands when their guard breaks. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Guard Break")
	TSoftObjectPtr<USoundBase> GuardBreakSound;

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

	/** Turn the body to face the roll, so a forward-roll clip fits every direction, and what it does when the roll ends. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Dodge")
	EDADodgeFacing DodgeFacing = EDADodgeFacing::HoldRollDirection;

	/** Seconds the body takes to turn into the roll, and to turn back. 0 = at once. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Dodge",
		meta = (ClampMin = "0.0", ClampMax = "1.0", Units = "s", EditCondition = "DodgeFacing != EDADodgeFacing::NoTurn"))
	float DodgeTurnSeconds = 0.1f;

	/**
	 * Turn in first person too. Off by default: that camera sits on the head, so it would swing round with the body.
	 * The body turns back to the view after the roll, whatever DodgeFacing says.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Dodge",
		meta = (EditCondition = "DodgeFacing != EDADodgeFacing::NoTurn"))
	bool bDodgeTurnsInFirstPerson = false;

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

/** The shield behind a raised guard, and what the incoming hit would take off it. Default = guarding without one. */
struct DAGAMEPLAY_API FDAShieldState
{
	bool bCarried = false;
	/** MaxDurability 0 on the item: never wears, never breaks. */
	bool bIndestructible = false;
	int32 Durability = 0;
	/** From FDACombatRules::ComputeShieldWear. */
	int32 WearFromHit = 0;

	/** A broken shield protects no better than no shield. */
	bool IsUsable() const { return bCarried && (bIndestructible || Durability > 0); }
};

/** Outcome of resolving an incoming hit against a defender's Block / Parry / Posture state. */
struct DAGAMEPLAY_API FDADefenseResolution
{
	bool bParried = false;
	bool bBlocked = false;
	bool bPostureBroken = false;
	/** Stamina or the shield gave out while posture held: the brief stagger, not the posture stun. */
	bool bGuardBroken = false;
	/** This hit took the shield's last durability. */
	bool bShieldBroken = false;
	/** Durability to take off the shield. */
	int32 ShieldWear = 0;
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
	 * (IsInGuardArc). Shield only matters while blocking. bDefenderPostureBroken: already stunned, so the guard is down, posture can't break twice and the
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
		bool bRiposte = false,
		const FDAShieldState& Shield = FDAShieldState());

	/** Whole points of durability one blocked hit takes off a shield. AttackerWeapon unset = an enemy's or animal's attack. */
	static int32 ComputeShieldWear(
		const TOptional<EDAWeaponKind>& AttackerWeapon,
		bool bHeavyAttack,
		const FDACombatTuningSettings& Tuning);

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

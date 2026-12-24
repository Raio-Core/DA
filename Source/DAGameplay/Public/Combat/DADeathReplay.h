// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Combat/DACombatHit.h"
#include "Combat/DADamageBreakdown.h"
#include "Engine/NetSerialization.h"
#include "Items/DAWeaponTypes.h"
#include "Zones/DAZoneRiskTypes.h"
#include "DADeathReplay.generated.h"

/** Which deaths are played back to the dead in one kind of zone. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDADeathReplayTierRule
{
	GENERATED_BODY()

	/** Killed by an enemy or the world. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tier")
	bool bAgainstEnemies = true;

	/** Killed by another player. Each player also has to ask for these in Settings > Interface. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tier")
	bool bAgainstPlayers = true;
};

/** Project Settings > Game > DarkAge Combat > Death Replay. Only the server reads these. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDADeathReplaySettings
{
	GENERATED_BODY()

	static const FDADeathReplaySettings& Get();

	/** Off = nothing is recorded or sent. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Recording")
	bool bEnabled = true;

	/** How much of the fight is kept. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Recording", meta = (ClampMin = "1.0", ClampMax = "30.0", Units = "s"))
	float BufferSeconds = 10.f;

	/** Time between two recorded positions. Shorter is smoother and costs memory and bandwidth. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Recording", meta = (ClampMin = "0.05", ClampMax = "1.0", Units = "s"))
	float SampleSeconds = 0.1f;

	/** Most bodies in one replay, the dead player included. Whoever struck last comes first. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sending", meta = (ClampMin = "1", ClampMax = "32"))
	int32 MaxBodies = 8;

	/** Most blows in one replay; the newest are kept. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sending", meta = (ClampMin = "1", ClampMax = "100"))
	int32 MaxHits = 40;

	/**
	 * Tell the dead how strong another player's blow was before their own armour and guard: weapon and skill, critical
	 * bonus, attack roll. Off keeps the replay from spying on builds. Enemies' numbers are always told.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sending")
	bool bTellPlayerAttackersNumbers = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Zones")
	FDADeathReplayTierRule Heartland;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Zones")
	FDADeathReplayTierRule Borderland;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Zones")
	FDADeathReplayTierRule Wilds;

	bool Allows(EDAZoneRiskTier Tier, bool bKilledByPlayer) const;
};

/** What a body was doing. */
UENUM()
enum class EDAReplayPose : uint8
{
	None,
	Attacking,
	Guarding,
	Dodging,
};

/** What a deathward (PR 191) did at this death. */
UENUM()
enum class EDAReplayDeathward : uint8
{
	NotCarried,
	Held,
	Failed,
};

/** Where a body was at one moment, packed small: a replay holds hundreds. */
USTRUCT()
struct DAGAMEPLAY_API FDAReplayStep
{
	GENERATED_BODY()

	/** Milliseconds since the replay's start. */
	UPROPERTY()
	uint16 TimeMs = 0;

	/** Centimetres from FDADeathReplay::Centre. Reaches 327 m each way. */
	UPROPERTY()
	int16 X = 0;
	UPROPERTY()
	int16 Y = 0;

	/** FRotator::CompressAxisToByte. */
	UPROPERTY()
	uint8 Yaw = 0;

	UPROPERTY()
	EDAReplayPose Pose = EDAReplayPose::None;
};

USTRUCT()
struct DAGAMEPLAY_API FDAReplayBody
{
	GENERATED_BODY()

	UPROPERTY()
	FText Name;

	/** Oldest first. */
	UPROPERTY()
	TArray<FDAReplayStep> Steps;
};

/** One blow at the dead player, and what it did to them. */
USTRUCT()
struct DAGAMEPLAY_API FDAReplayHit
{
	GENERATED_BODY()

	/** Milliseconds since the replay's start. */
	UPROPERTY()
	uint16 TimeMs = 0;

	/** An EDACombatHitOutcome. */
	UPROPERTY()
	uint8 Outcome = 0;
	EDACombatHitOutcome GetOutcome() const { return static_cast<EDACombatHitOutcome>(Outcome); }

	/** Centimetres from FDADeathReplay::Centre. If the attacker was out of sight, From only gives the direction. */
	UPROPERTY()
	FVector2f From = FVector2f::ZeroVector;
	UPROPERTY()
	FVector2f To = FVector2f::ZeroVector;

	/** Empty = the player's machine never knew who it was. */
	UPROPERTY()
	FText AttackerName;

	/** Enemies' attacks have names. Players' go by Weapon. */
	UPROPERTY()
	FText AttackName;

	UPROPERTY()
	bool bHasWeapon = false;
	UPROPERTY()
	EDAWeaponKind Weapon = EDAWeaponKind::Unarmed;

	UPROPERTY()
	bool bHeavy = false;
	UPROPERTY()
	bool bCritical = false;
	/** From outside the arc a guard covers. */
	UPROPERTY()
	bool bPastGuardArc = false;

	/** The heaviest armour the dead player wore. */
	UPROPERTY()
	EDAArmourClass Armour = EDAArmourClass::None;

	UPROPERTY()
	FDADamageBreakdown Maths;

	/** What got through all of Maths. */
	UPROPERTY()
	float Damage = 0.f;
	/** How much of Damage the Shield attribute soaked up before health. */
	UPROPERTY()
	float Absorbed = 0.f;

	UPROPERTY()
	float HealthBefore = 0.f;
	UPROPERTY()
	float HealthAfter = 0.f;
	UPROPERTY()
	float StaminaBefore = 0.f;
	UPROPERTY()
	float StaminaAfter = 0.f;
};

/** The last seconds before a player went down, as sent to them. */
USTRUCT()
struct DAGAMEPLAY_API FDADeathReplay
{
	GENERATED_BODY()

	/** Where they went down. */
	UPROPERTY()
	FVector_NetQuantize Centre = FVector::ZeroVector;

	/** From the start of the record to the moment they went down. */
	UPROPERTY()
	float Seconds = 0.f;

	UPROPERTY()
	bool bKilledByPlayer = false;

	UPROPERTY()
	EDAReplayDeathward Deathward = EDAReplayDeathward::NotCarried;

	/** The dead player first. */
	UPROPERTY()
	TArray<FDAReplayBody> Bodies;

	/** Oldest first. */
	UPROPERTY()
	TArray<FDAReplayHit> Hits;
};

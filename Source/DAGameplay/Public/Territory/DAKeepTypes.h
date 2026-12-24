// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Guilds/DAGuildTypes.h"
#include "Items/DAItemTypes.h"
#include "Items/DAWeaponTypes.h"
#include "DAKeepTypes.generated.h"

/** How strong a Keep is, by how much of it has been built. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAKeepTier
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Keep")
	FText DisplayName;

	/** Building pieces needed. The lowest tier is also the least a Keep needs before its guild can claim the region. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Keep", meta = (ClampMin = "1"))
	int32 MinPieces = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Keep", meta = (ClampMin = "1"))
	int32 Health = 1000;
};

/**
 * Guild Keeps: what claims a region, and what a siege has to break. Numbers are starting guesses until playtests.
 * Edited in Project Settings > Game > DarkAge Guilds. A Keep is a structure in the DABuilding module (UDAKeepSubsystem);
 * these are only its rules, so they can be tested without a world.
 */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAKeepRules
{
	GENERATED_BODY()

	FDAKeepRules();

	/** The project's rules (Project Settings > Game > DarkAge Guilds). */
	static const FDAKeepRules& Get();

	/** Off = regions are claimed without a Keep, Keeps can't be damaged, and only capture points decide a siege. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Keep")
	bool bKeepsEnabled = true;

	/** On = attackers also win by holding every capture point, as they do in a region that has no Keep. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Keep")
	bool bCapturePointsAlsoWin = false;

	/** Any order. Adding pieces raises a Keep to the best tier it reaches. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Keep")
	TArray<FDAKeepTier> Tiers;

	/** Lowest rank that may place and take down pieces. Staking a Keep takes the rank that may claim territory. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Keep")
	EDAGuildRank BuildRank = EDAGuildRank::Member;

	/** No pieces are placed or taken down while a siege is being fought there. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Keep")
	bool bNoBuildingDuringSiege = true;

	/** Real hours a Keep may stand on land its guild has not claimed before it falls in. 0 = for ever. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Keep", meta = (ClampMin = "0", Units = "h"))
	double HoursToClaim = 48.0;

	/** Real hours the ruin of a Keep blocks its ground. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Keep", meta = (ClampMin = "0", Units = "h"))
	double RuinHours = 24.0;

	// ---- Damage (only in the siege window, only by the attacking guild) ----

	/** Living attackers who must be in the region before the Keep takes any damage. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage", meta = (ClampMin = "1"))
	int32 MinAttackers = 5;

	/** Share of a weapon's damage that the walls take, by its kind. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage", meta = (ClampMin = "0.0"))
	float SlashMultiplier = 0.1f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage", meta = (ClampMin = "0.0"))
	float PierceMultiplier = 0.05f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage", meta = (ClampMin = "0.0"))
	float BluntMultiplier = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage", meta = (ClampMin = "0.0"))
	float ArcaneMultiplier = 0.2f;

	/** On top of the above, for heavy attacks. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage", meta = (ClampMin = "0.0"))
	float HeavyMultiplier = 1.5f;

	/** A captured Keep changes hands with at least this much of its health, so the winners have something to hold. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage", meta = (ClampMin = "1.0", ClampMax = "100.0", Units = "Percent"))
	float CapturedHealthPercent = 25.f;

	// ---- Repair (any member of the owning guild) ----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair", meta = (ClampMin = "0.0"))
	float RepairHealth = 200.f;

	/** Between two repairs by one player. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair", meta = (ClampMin = "0.0", Units = "s"))
	float RepairSeconds = 5.f;

	/** Share of RepairHealth restored while the siege is being fought. 0 = no repairs then. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair", meta = (ClampMin = "0.0"))
	float SiegeRepairMultiplier = 0.1f;

	/** Furthest a player may stand from the Keep's plot, cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair", meta = (ClampMin = "0.0", Units = "cm"))
	double RepairReach = 300.0;

	/** Taken from the player's bags for each repair. Empty = free. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair")
	TArray<FDAItemAmount> RepairMaterials;

	/** The best tier this many pieces reach, or null below the lowest. */
	const FDAKeepTier* FindTier(int32 NumPieces) const;

	/** Never less than 1. A Keep short of the lowest tier has that tier's health. */
	float GetMaxHealth(int32 NumPieces) const;

	/** What a hit takes off a Keep. Unset type = no weapon kind, counted as a slash. */
	float GetDamage(float WeaponDamage, const TOptional<EDADamageType>& Type, bool bHeavy) const;
};

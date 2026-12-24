// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Items/DAItemTypes.h"
#include "DARepair.generated.h"

struct FDAItemProvenance;

/** Why a repair did or did not happen. Nothing is spent unless it is Success. */
UENUM(BlueprintType)
enum class EDARepairResult : uint8
{
	Success,
	/** Repairs are switched off in the project settings. */
	Disabled,
	/** The slot is empty, or its item has no wear. */
	NothingToRepair,
	/** The item has no repair materials and no recipe to take them from. */
	NotRepairable,
	/** Not next to the right crafting station. */
	MissingStation,
	/** The repairer's skill is below the required level. */
	SkillTooLow,
	/** The bags do not hold the materials. */
	MissingMaterials,
	/** Already repairing or crafting. */
	Busy,
	/** The item was moved, taken off or struck while it was being worked on. */
	Interrupted,
};

/**
 * What repairing worn gear costs, how long it takes and how skill changes both.
 * Project Settings > Game > DarkAge Combat > Repair. Server and clients must ship the same values: the window shows
 * the cost from them. The server decides.
 */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDARepairTuning
{
	GENERATED_BODY()

	FDARepairTuning();

	static const FDARepairTuning& Get();

	/** Off = worn gear cannot be repaired, and the crafting window does not offer it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair")
	bool bEnabled = true;

	/** The crafting station repairs are done at. Empty = anywhere. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair", meta = (Categories = "Station"))
	FGameplayTag Station;

	/** Skill that makes repairs cheaper and quicker. None = skill plays no part. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Skill")
	FName RepairSkill = TEXT("Skill_Smithing");

	/** Lowest skill level that may repair. 0 or 1 = anyone. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Skill", meta = (ClampMin = "0"))
	int32 RequiredSkillLevel = 1;

	/** Skill level at which the "at mastery" multipliers are reached. Higher levels change nothing more. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Skill", meta = (ClampMin = "2"))
	int32 MasteryLevel = 100;

	/** A finished repair trains the skill, by how long the work is for an untrained hand. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Skill")
	bool bTrainsSkill = true;

	/** Part of the item's recipe that repairing it from broken to new costs. An item's own RepairMaterials replace this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Cost", meta = (ClampMin = "0.0", UIMax = "1.0"))
	float MaterialShare = 0.5f;

	/** Materials multiplier with no skill. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Cost", meta = (ClampMin = "0.0"))
	float MaterialsUntrained = 1.5f;

	/** Materials multiplier at mastery. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Cost", meta = (ClampMin = "0.0"))
	float MaterialsAtMastery = 0.75f;

	/** Even the smallest repair uses one of the item's main material. Off = small repairs can round down to free. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Cost")
	bool bAlwaysCostsSomething = true;

	/** Time every repair takes, before the skill multiplier. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Time", meta = (ClampMin = "0.0", Units = "s"))
	float BaseSeconds = 2.f;

	/** Added per point of durability restored. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Time", meta = (ClampMin = "0.0", Units = "s"))
	float SecondsPerPoint = 0.06f;

	/** Time multiplier with no skill. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Time", meta = (ClampMin = "0.0"))
	float TimeUntrained = 1.25f;

	/** Time multiplier at mastery. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Time", meta = (ClampMin = "0.0"))
	float TimeAtMastery = 0.6f;
};

/** What one repair would take. */
struct DAGAMEPLAY_API FDARepairQuote
{
	TArray<FDAItemAmount> Materials;
	/** Durability points restored. A repair always restores all of them. */
	int32 Points = 0;
	/** How long this repairer needs. */
	float Seconds = 0.f;
	/** The same work without the skill multiplier. Decides what it teaches. */
	float BaseSeconds = 0.f;
};

/** Pure repair rules, testable without a world. */
struct DAGAMEPLAY_API FDARepairRules
{
	/**
	 * What it takes to make ItemId, worn by Wear, as new. Success, Disabled, NothingToRepair or NotRepairable; where the
	 * repairer stands and what they carry is for the caller (UDAEquipmentComponent::CheckRepair).
	 * Mark is the item's maker's mark if it has one: better made gear has more durability to restore, and a full repair
	 * costs the same materials whatever the quality.
	 */
	static EDARepairResult Quote(const FDAItemCatalog& Catalog, FName ItemId, int32 Wear, int32 SkillLevel, const FDARepairTuning& Tuning, FDARepairQuote& Out,
		const FDAItemProvenance* Mark = nullptr);

	/** A multiplier between its untrained value (level 1 or less) and its mastery value (MasteryLevel or more). */
	static float SkillMultiplier(int32 SkillLevel, int32 MasteryLevel, float Untrained, float AtMastery);
};

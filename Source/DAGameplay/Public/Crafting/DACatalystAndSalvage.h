// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DACatalystAndSalvage.generated.h"

UENUM(BlueprintType)
enum class EDACatalystSourceKind : uint8
{
	BeastTrophy,
	RootrotCore,
	OutlawSalvage,
	BarrowRelicShard,
};

/**
 * Rare harvestable monster part, Rootrot core, or relic shard used by crafters to temper
 * player-forged weapons and armour (replacing direct finished-gear drops).
 */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDACraftCatalyst
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crafting|Catalyst")
	FName CatalystId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crafting|Catalyst")
	EDACatalystSourceKind SourceKind = EDACatalystSourceKind::BeastTrophy;

	/** Bonus added to the crafter's d20 craft quality roll (+1..+6). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crafting|Catalyst", meta = (ClampMin = "0", ClampMax = "6"))
	int32 QualityBonus = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crafting|Catalyst")
	FName TraitTag = NAME_None;

	/** Name of the hunter or delver who harvested the catalyst. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crafting|Catalyst")
	FString HarvestedBy;
};

/** Raw material yield from breaking down ruined/salvaged outlaw gear at a forge or tannery. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDASalvageYield
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Crafting|Salvage")
	FName RawMaterialId = NAME_None;

	UPROPERTY(BlueprintReadOnly, Category = "Crafting|Salvage")
	int32 Quantity = 0;
};

/** Outcome of tempering a craft with a rare monster/barrow catalyst. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDACatalystCraftOutcome
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Crafting|Catalyst")
	int32 RollTotal = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Crafting|Catalyst")
	bool bMasterwork = false;

	UPROPERTY(BlueprintReadOnly, Category = "Crafting|Catalyst")
	FName AppliedTraitTag = NAME_None;

	UPROPERTY(BlueprintReadOnly, Category = "Crafting|Catalyst")
	FString ProvenanceLabel;
};

/** Pure deterministic rules for monster catalysts and outlaw gear salvage. */
struct DAGAMEPLAY_API FDACatalystAndSalvageLogic
{
	static bool RollMonsterCatalystDrop(EDACatalystSourceKind SourceKind, int32 EnemyTier, int32 HunterSkillMod,
		const FString& HunterName, FRandomStream& Stream, FDACraftCatalyst& OutCatalyst);

	static FDASalvageYield SalvageBrokenGear(FName RawMaterialId, int32 BaseScrapCount,
		int32 SmelterSkillMod, FRandomStream& Stream);

	static FDACatalystCraftOutcome CraftWithCatalyst(int32 CrafterSkillMod, const FDACraftCatalyst& Catalyst,
		int32 RecipeDC, const FString& CrafterName, FRandomStream& Stream);
};

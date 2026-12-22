// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAFableRenownAndCraftQuality.generated.h"

UENUM(BlueprintType)
enum class EDACraftQualityTier : uint8
{
	Crude,
	Standard,
	Fine,
	Masterwork,
};

/** Fable-inspired alignment, renown, and earned title record for a player. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAFableReputation
{
	GENERATED_BODY()

	/** -100 (dreaded villain) to +100 (beloved hero). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Renown", meta = (ClampMin = "-100.0", ClampMax = "100.0"))
	float Morality = 0.f;

	/** 0 (unknown) to 1000 (living legend). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Renown", meta = (ClampMin = "0.0", ClampMax = "1000.0"))
	float Renown = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Renown")
	FName TopDeedTag = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Renown")
	FString EarnedTitle = TEXT("Unknown Wanderer");
};

/** Result of a D&D d20 craft quality roll. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDACraftQualityResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Crafting|Quality")
	EDACraftQualityTier Tier = EDACraftQualityTier::Standard;

	UPROPERTY(BlueprintReadOnly, Category = "Crafting|Quality")
	int32 RollTotal = 10;

	UPROPERTY(BlueprintReadOnly, Category = "Crafting|Quality")
	float StatAndValueMultiplier = 1.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Crafting|Quality")
	FString MakersStamp;
};

/** Pure deterministic Fable-style renown reactivity & D&D craft quality rules. */
struct DAGAMEPLAY_API FDAFableRenownAndCraftLogic
{
	static void RecordDeed(FDAFableReputation& Rep, float MoralityDelta, float RenownGain, FName DeedTag = NAME_None);
	static FString ComputeEarnedTitle(const FDAFableReputation& Rep);
	static float ComputeMerchantPriceMultiplier(const FDAFableReputation& Rep);

	static FDACraftQualityResult RollCraftQuality(int32 CrafterSkillMod, int32 RecipeDC,
		const FString& CrafterName, FRandomStream& Stream);
};

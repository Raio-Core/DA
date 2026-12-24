// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "World/DAFableRenownAndCraftQuality.h"
#include "DAQualityEffects.generated.h"

struct FDAItemProvenance;

/** One stat's multiplier for each quality tier. 1 = the item's own value, unchanged. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAQualityCurve
{
	GENERATED_BODY()

	/** What any setting is held to when it is read, so a typo in an ini cannot make a value zero, negative or endless. */
	static constexpr float MinMultiplier = 0.05f;
	static constexpr float MaxMultiplier = 20.f;

	FDAQualityCurve() = default;
	FDAQualityCurve(float InCrude, float InStandard, float InFine, float InMasterwork)
		: Crude(InCrude), Standard(InStandard), Fine(InFine), Masterwork(InMasterwork) {}

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quality", meta = (ClampMin = "0.05", ClampMax = "20.0", UIMax = "3.0"))
	float Crude = 1.f;

	/** Shown to players as "Sound". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quality", meta = (ClampMin = "0.05", ClampMax = "20.0", UIMax = "3.0"))
	float Standard = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quality", meta = (ClampMin = "0.05", ClampMax = "20.0", UIMax = "3.0"))
	float Fine = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quality", meta = (ClampMin = "0.05", ClampMax = "20.0", UIMax = "3.0"))
	float Masterwork = 1.f;

	float For(EDACraftQualityTier Tier) const;
};

/**
 * What the quality of crafted gear changes. Edited in a UDAQualityEffectsTable picked in Project Settings > DarkAge Crafting >
 * Quality Table, or in Quality Effects there while no table is picked.
 *
 * An item with no maker's mark, or one made with quality rolls switched off, counts as 1 everywhere: it is exactly what
 * its item definition says. Nothing is stored on the item but its tier, so a change here applies to gear already made.
 * Server and clients must ship the same values: the server decides, the windows show durability and prices from them.
 */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAQualityEffects
{
	GENERATED_BODY()

	/** The values in use: the Quality Table's, or the ones in Project Settings without one. Game thread only. */
	static const FDAQualityEffects& Get();

	/** Off = quality is only a word on the tooltip. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quality Effects")
	bool bEnabled = true;

	/** Damage of the weapon in hand, melee and ranged, before armour. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quality Effects")
	FDAQualityCurve WeaponDamage = FDAQualityCurve(0.9f, 1.f, 1.1f, 1.2f);

	/** How well worn armour holds. Weapon damage is divided by the average over the five body slots, an empty one counting as 1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quality Effects")
	FDAQualityCurve ArmourResistance = FDAQualityCurve(0.9f, 1.f, 1.1f, 1.2f);

	/** Durability of anything that wears, shields first of all. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quality Effects")
	FDAQualityCurve Durability = FDAQualityCurve(0.8f, 1.f, 1.25f, 1.5f);

	/** How fast the tool in hand gathers: the wait between two strikes is divided by this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quality Effects")
	FDAQualityCurve GatherSpeed = FDAQualityCurve(0.85f, 1.f, 1.15f, 1.3f);

	/** What merchants and town shops pay and ask for the item, as a multiple of their price for a plain one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quality Effects")
	FDAQualityCurve Price = FDAQualityCurve(0.6f, 1.f, 1.5f, 2.5f);

	/** Curve's value for an item with this mark; 1 for an unmarked or unrated one, and when switched off. */
	float Multiplier(const FDAQualityCurve& Curve, const FDAItemProvenance& Mark) const;

	/** Durability this copy has when as new. 0 (never wears) stays 0; anything else is at least 1. */
	int32 MaxDurability(int32 BaseDurability, const FDAItemProvenance& Mark) const;

	/** What a trader pays for this copy: rounded down, so quality never lets a round trip mint coin. 0 (not bought) stays 0. */
	int64 PriceToPay(int64 BasePrice, const FDAItemProvenance& Mark) const;

	/** What a trader asks for this copy: rounded up. 0 (not sold) stays 0. */
	int64 PriceToAsk(int64 BasePrice, const FDAItemProvenance& Mark) const;
};

/**
 * The quality multipliers as an asset: one row per stat, one column per tier. Make one with Miscellaneous > Data Asset
 * anywhere under Content/DarkAge (it is always cooked from there) and pick it in Project Settings > DarkAge Crafting >
 * Quality Table. Edits apply at once, in a running game too.
 */
UCLASS(BlueprintType, meta = (DisplayName = "DarkAge Quality Effects Table"))
class DAGAMEPLAY_API UDAQualityEffectsTable : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quality Effects", meta = (ShowOnlyInnerProperties))
	FDAQualityEffects Effects;
};

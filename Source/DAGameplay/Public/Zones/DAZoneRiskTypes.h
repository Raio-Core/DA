// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "DAZoneRiskTypes.generated.h"

/**
 * How dangerous a place is, which decides what a player loses on death there.
 * Order matters: a higher value is riskier, and overlapping zones with equal priority resolve to the riskier one.
 */
UENUM(BlueprintType)
enum class EDAZoneRiskTier : uint8
{
	/** Heartland: nothing drops on death. */
	Safe UMETA(DisplayName = "Safe (heartland)"),
	/** Borderland: a tunable share of carried items and worn gear drops. */
	Partial UMETA(DisplayName = "Partial loot (borderland)"),
	/** Wilds: everything drops except what is in the three Tether slots. */
	Full UMETA(DisplayName = "Full loot (wilds)"),
};

/**
 * Death-drop tuning for one zone. Plain data, so the drop rules can be tested without a world.
 *
 * The tier is the hard rule and the shares only fine-tune the borderland:
 *  - Safe: nothing drops, whatever the shares say.
 *  - Partial: InventoryDropShare and EquipmentDropShare decide how much drops.
 *  - Full: everything drops, whatever the shares say.
 * In every tier, Tether slots never drop and items carrying an ExemptItemTags tag never drop.
 */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDADeathDropRules
{
	GENERATED_BODY()

	/** Basis points in a whole share (100%). Shares are turned into basis points so drop maths is exact integer maths. */
	static constexpr int32 FullShareBasisPoints = 10000;

	/**
	 * Partial tier: share of carried items that drop, counted per item rather than per stack
	 * (0.5 with 10 arrows and 1 sword drops 5 or 6 of the 11 items). 0 = keep the bag, 1 = drop it all.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Death Drops", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
	float InventoryDropShare = 0.f;

	/** Partial tier: share of worn gear outside the Tether slots that drops. 0 = keep all gear, 1 = drop it all. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Death Drops", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
	float EquipmentDropShare = 0.f;

	/** Items with any of these tags never drop in any tier (quest items, soulbound items). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Death Drops")
	FGameplayTagContainer ExemptItemTags;

	/** Seconds after death during which only the victim and the killer may loot the remains. 0 = anyone at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot Container", meta = (ClampMin = "0.0", UIMin = "0.0", Units = "s"))
	float ExclusiveLootSeconds = 0.f;

	/** Seconds the remains stay in the world. When they go, anything still inside is gone too. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot Container", meta = (ClampMin = "10.0", UIMin = "10.0", Units = "s"))
	float ContainerLifetimeSeconds = 600.f;

	/** Share (0..1) to basis points, clamped. NaN and negatives give 0. */
	static int32 ShareToBasisPoints(float Share);

	/** Basis points of the inventory that drop in Tier: 0 for Safe, all for Full, InventoryDropShare for Partial. */
	int32 GetInventoryDropBasisPoints(EDAZoneRiskTier Tier) const;

	/** Basis points of unprotected worn gear that drop in Tier: 0 for Safe, all for Full, EquipmentDropShare for Partial. */
	int32 GetEquipmentDropBasisPoints(EDAZoneRiskTier Tier) const;

	/** Built-in tuning for a tier, used when a zone has no profile asset. Placeholder numbers until playtests. */
	static FDADeathDropRules MakeDefault(EDAZoneRiskTier Tier);
};

/** Tunable risk profile for one kind of zone. Volumes point at one; several volumes can share it. */
UCLASS(BlueprintType, Const)
class DAGAMEPLAY_API UDAZoneRiskProfile : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Zone Risk")
	EDAZoneRiskTier Tier = EDAZoneRiskTier::Partial;

	/** Shown to players when they enter ("Borderland: you will lose some of what you carry"). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Zone Risk")
	FText DisplayName;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Zone Risk", meta = (ShowOnlyInnerProperties))
	FDADeathDropRules Rules;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};

/** The risk at a place: which tier applies and its tuning. What the zone lookup returns. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAZoneRiskInfo
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Zone Risk")
	EDAZoneRiskTier Tier = EDAZoneRiskTier::Safe;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Zone Risk")
	FDADeathDropRules Rules;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Zone Risk")
	FText DisplayName;

	/** True when no zone volume covered the place and the world default was used. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Zone Risk")
	bool bIsDefault = true;
};

/** One zone that covers a point, for picking which one applies. */
struct DAGAMEPLAY_API FDAZoneCandidate
{
	EDAZoneRiskTier Tier = EDAZoneRiskTier::Safe;
	int32 Priority = 0;
};

/** Pure rules for overlapping zones, so they can be tested without a world. */
struct DAGAMEPLAY_API FDAZoneResolver
{
	/**
	 * Index of the zone that applies: highest Priority wins; on a tie the riskier tier wins; on a full tie the
	 * earlier candidate wins. INDEX_NONE when there are none (the caller then uses the world default).
	 */
	static int32 PickZone(TConstArrayView<FDAZoneCandidate> Candidates);
};

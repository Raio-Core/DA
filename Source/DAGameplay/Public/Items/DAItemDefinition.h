// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "DAItemDefinition.generated.h"

class UTexture2D;

/**
 * One kind of item. Players and NPCs share these definitions; nothing about an item lives on an actor.
 *
 * Identity: the item's ID is its Asset Manager primary asset name (the asset's name), e.g. "Item_IronIngot".
 * Inventories, saves and the server simulation store that ID, never an object pointer.
 * Once an item ships, do not rename its asset. If you must, add a PrimaryAssetIdRedirects entry
 * under [/Script/Engine.AssetManagerSettings] so old IDs keep resolving.
 */
UCLASS(BlueprintType, Const)
class DAGAMEPLAY_API UDAItemDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Primary asset type registered in DefaultGame.ini. */
	static const FPrimaryAssetType ItemAssetType;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

	/** The stable ID stored in inventories and saves. */
	UFUNCTION(BlueprintPure, Category = "Item")
	FName GetItemId() const { return GetFName(); }

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Item|Display")
	FText DisplayName;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Item|Display", meta = (MultiLine = "true"))
	FText Description;

	/** Soft so a dedicated server never loads UI textures. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Item|Display")
	TSoftObjectPtr<UTexture2D> Icon;

	/** Most items of this kind one inventory slot can hold. 1 = does not stack. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Item|Rules", meta = (ClampMin = "1", UIMin = "1"))
	int32 MaxStack = 1;

	/** Weight of a single item. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Item|Rules", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float Weight = 0.f;

	/** Free-form classification (Item.Material.Ore, Item.Gear.Weapon, ...). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Item|Rules")
	FGameplayTagContainer ItemTags;

	/** Can be placed in one of the three Tether slots, which never drop on death. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Item|Rules")
	bool bTetherEligible = false;
};

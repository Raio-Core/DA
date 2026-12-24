// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Farming/DAFarmTypes.h"
#include "DAFarmMarkers.generated.h"

class UBoxComponent;

/** How many of one animal a pen starts with in a fresh world. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAPenStock
{
	GENERATED_BODY()

	/** An animal kind from the farm settings (Chicken, Pig, Goat). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farming")
	FName Kind = TEXT("Chicken");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farming", meta = (ClampMin = "0", UIMax = "30"))
	int32 Count = 4;

	/** Start them grown (laying, ready for market) rather than as young. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farming")
	bool bStartGrown = true;
};

/**
 * Base for placed farm sites. The box shows the site's extent in the editor; meshes (fences, furrows, a coop) are
 * yours to add in a Blueprint child. On the server the marker registers its site with UDAFarmSubsystem by SiteKey,
 * so a restart reattaches the saved crop or animals to the same marker. The marker holds no state of its own.
 */
UCLASS(Abstract, NotBlueprintable)
class DALIVELIHOODS_API ADAFarmSiteMarker : public AActor
{
	GENERATED_BODY()

public:
	ADAFarmSiteMarker();

	/** The stable key saves use. Made once when the marker is placed; duplicating a marker makes a new one. */
	UFUNCTION(BlueprintPure, Category = "Farming")
	FName GetSiteKey() const;

	/** The region this site belongs to: Region if set, otherwise the nearest settlement's. */
	FName ResolveRegion() const;

	EDAFarmOwnership GetOwnership() const { return Ownership; }

#if WITH_EDITOR
	virtual void PostDuplicate(EDuplicateMode::Type DuplicateMode) override;
#endif
	virtual void OnConstruction(const FTransform& Transform) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void RegisterSite() PURE_VIRTUAL(ADAFarmSiteMarker::RegisterSite, );

	UPROPERTY(VisibleAnywhere, Category = "Farming")
	TObjectPtr<UBoxComponent> Area;

	/** Village: worked by the region's farmers and labourers. Household: bound to the nearest NPC home and worked by that family. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farming")
	EDAFarmOwnership Ownership = EDAFarmOwnership::Village;

	/** Region NPCs here call home. Leave empty to use the nearest ADASettlement's region. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farming")
	FName Region;

	/** Saved with the level; never edit by hand. */
	UPROPERTY(VisibleAnywhere, Category = "Farming", AdvancedDisplay)
	FGuid SiteGuid;
};

/** A field strip or a vegetable patch. Place one per strip; the crop is sown, tended and harvested by NPCs. */
UCLASS(Blueprintable, meta = (DisplayName = "DA Farm Plot"))
class DALIVELIHOODS_API ADAFarmPlotMarker : public ADAFarmSiteMarker
{
	GENERATED_BODY()

public:
	ADAFarmPlotMarker();

protected:
	virtual void RegisterSite() override;

	/** A crop ID from the farm settings: Crop_Wheat, Crop_Turnip, Crop_Cabbage. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farming")
	FName CropId = TEXT("Crop_Wheat");

	/** A fresh world starts this plot already sown, so the first harvest is not a full season away. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farming")
	bool bStartSown = true;
};

/** A chicken run, pig sty or goat fold. Animals live in it as data; NPCs feed them, collect produce and slaughter. */
UCLASS(Blueprintable, meta = (DisplayName = "DA Animal Pen"))
class DALIVELIHOODS_API ADAAnimalPenMarker : public ADAFarmSiteMarker
{
	GENERATED_BODY()

public:
	ADAAnimalPenMarker();

protected:
	virtual void RegisterSite() override;

	/** Animals in a fresh world. Ignored once the world has a save for this pen. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farming")
	TArray<FDAPenStock> StartingStock;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farming", meta = (ClampMin = "1", UIMax = "40", ClampMax = "512"))
	int32 Capacity = 8;

	/** Feed points in the trough in a fresh world, per animal. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farming", meta = (ClampMin = "0.0"))
	float StartingFeedPerAnimal = 2.f;
};

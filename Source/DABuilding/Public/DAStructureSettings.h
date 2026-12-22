// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAStructureLedger.h"
#include "DAStructureShape.h"
#include "Engine/DeveloperSettings.h"
#include "DAStructureSettings.generated.h"

class UMaterialInterface;

/** How one part of the plain house is painted. */
USTRUCT()
struct DABUILDING_API FDAShapePaint
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "House")
	EDAShapeLook Look = EDAShapeLook::Timber;

	/** Used as it is. Empty = a flat colour. */
	UPROPERTY(EditAnywhere, Category = "House")
	TSoftObjectPtr<UMaterialInterface> Material;

	UPROPERTY(EditAnywhere, Category = "House")
	FLinearColor Color = FLinearColor::White;
};

/** Project Settings > Game > DarkAge Building. The server reads the rules at begin play. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DarkAge Building"))
class DABUILDING_API UDAStructureSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UDAStructureSettings();

	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	UPROPERTY(Config, EditAnywhere, Category = "Limits", meta = (ShowOnlyInnerProperties))
	FDAStructureLimits Limits;

	UPROPERTY(Config, EditAnywhere, Category = "Pieces", meta = (ShowOnlyInnerProperties))
	FDAPartRules Parts;

	/** Shape of the plain house. Server and clients must agree on it, because collision is built on both. */
	UPROPERTY(Config, EditAnywhere, Category = "House", meta = (ShowOnlyInnerProperties))
	FDAHouseShapeRules House;

	UPROPERTY(Config, EditAnywhere, Category = "House")
	TArray<FDAShapePaint> Paints;

	/** Players this close are told about a structure, cm. */
	UPROPERTY(Config, EditAnywhere, Category = "Network", meta = (ClampMin = "1000"))
	float VisibleDistance = 60000.f;

	/** World seconds per real second, used only until the simulation hands its clock over (SetWorldClock). */
	UPROPERTY(Config, EditAnywhere, Category = "Time", meta = (ClampMin = "0.01"))
	double FallbackTimeRatio = 4.0;
};

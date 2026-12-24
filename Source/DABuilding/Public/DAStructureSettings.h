// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DABuildTypes.h"
#include "DAPartShape.h"
#include "DAStructureLedger.h"
#include "DAStructureShape.h"
#include "Engine/DeveloperSettings.h"
#include "DAStructureSettings.generated.h"

class UMaterialInterface;
class UStaticMesh;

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

/** The mesh drawn for one kind of piece. */
USTRUCT()
struct DABUILDING_API FDAKitMesh
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Kit")
	EDAPartKind Kind = EDAPartKind::Wall;

	UPROPERTY(EditAnywhere, Category = "Kit")
	EDAPartMaterial Material = EDAPartMaterial::Timber;

	/** Its front, or the low side of a slope, must be +Y. The pivot does not matter. */
	UPROPERTY(EditAnywhere, Category = "Kit")
	TSoftObjectPtr<UStaticMesh> Mesh;

	UPROPERTY(EditAnywhere, Category = "Kit")
	EDAKitFit Fit = EDAKitFit::Piece;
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

	/**
	 * Meshes for pieces, the first entry that fits. A piece with no entry, or whose mesh is not on this machine, is drawn as
	 * plain boxes. Looks only: collision is always the boxes, so players with and without the kit walk on the same thing.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Pieces")
	TArray<FDAKitMesh> Kit;

	/** What players may build by hand, where, and what it costs them to keep. */
	UPROPERTY(Config, EditAnywhere, Category = "Player building", meta = (ShowOnlyInnerProperties))
	FDAPlayerBuildRules Players;

	/** Colour of the outline when a piece or plot may go there, and when it may not. */
	UPROPERTY(Config, EditAnywhere, Category = "Preview")
	FLinearColor PreviewGoodColor = FLinearColor(0.1f, 0.8f, 0.2f);

	UPROPERTY(Config, EditAnywhere, Category = "Preview")
	FLinearColor PreviewBadColor = FLinearColor(0.9f, 0.08f, 0.05f);

	/** Cm. */
	UPROPERTY(Config, EditAnywhere, Category = "Preview", meta = (ClampMin = "0.5"))
	double PreviewLineWidth = 4.0;

	/** Optional: a see-through material with a vector parameter called Color, to fill the outline. Empty = outline only. */
	UPROPERTY(Config, EditAnywhere, Category = "Preview")
	TSoftObjectPtr<UMaterialInterface> PreviewMaterial;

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

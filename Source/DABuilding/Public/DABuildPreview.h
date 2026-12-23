// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAStructureShape.h"
#include "DAStructureTypes.h"
#include "GameFramework/Actor.h"
#include "DABuildPreview.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;

/**
 * The outline a builder sees before placing something, green or red. Exists on the builder's own machine only. Drawn as thin
 * beams along every edge, so it can be seen through without any art; looks are in Project Settings > DarkAge Building > Preview.
 */
UCLASS(NotPlaceable, NotBlueprintable, Transient)
class DABUILDING_API ADABuildPreview : public AActor
{
	GENERATED_BODY()

public:
	ADABuildPreview();

	void ShowPiece(const FTransform& Structure, const FDAStructurePart& Part, bool bGood);
	void ShowPlot(const FTransform& Plot, const FVector2D& HalfExtent, bool bGood);
	void Hide();

	/** Twelve beams along the edges of a box. Transforms are for a cube 100 cm wide. Adds to OutBeams. */
	static void AddBeams(const FDAShapeBox& Box, const FTransform& Place, double Thickness, TArray<FTransform>& OutBeams);

protected:
	virtual void BeginPlay() override;

private:
	void Draw(const TArray<FDAShapeBox>& Boxes, const FTransform& Place, bool bGood);

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> Beams;

	/** The boxes themselves, only when a see-through material is set. */
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> Faces;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> BeamPaint;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> FacePaint;
};

// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Art/DAPlaceholderArtSettings.h"

/** The sums behind placeholder swaps, kept free of the world so tests can run them. */
struct FDAPlaceholderArtRules
{
	/** True for the engine shapes and the template's prototype meshes, the only meshes that ever get swapped. */
	static bool IsPlaceholderMeshPath(const FString& AssetPath);

	/** MatchValue anywhere in the exported text, case ignored. An empty MatchValue matches anything. */
	static bool ValueMatches(const FString& ExportedValue, const FString& MatchValue);

	/**
	 * How specific a row is for an actor, higher wins. ClassDepth counts the steps from AActor down to the row's class.
	 * A row with a property match always beats one without.
	 */
	static int32 Specificity(int32 ClassDepth, bool bHasPropertyMatch);

	/**
	 * Where the pack mesh goes, relative to the shape's own component, before that component's scale. ShapeBox and
	 * MeshBox are the two meshes' local bounds; ShapeScale is the shape component's scale in the world.
	 * Returned scale is the mesh's scale in the world; location is in centimetres along the shape's axes.
	 */
	static FTransform ComputeDressTransform(const FBox& ShapeBox, const FVector& ShapeScale, const FBox& MeshBox, const FDAPlaceholderArt& Art);

	/** Where a part goes, in the same space as ComputeDressTransform: its own transform, lifted onto the shape's floor. */
	static FTransform ComputePartTransform(const FBox& ShapeBox, const FVector& ShapeScale, const FDAPlaceholderPart& Part);

	/** ComputeDressTransform or ComputePartTransform turned into a relative transform for a child of the shape component. */
	static FTransform ToRelative(const FTransform& Dress, const FVector& ShapeScale);
};

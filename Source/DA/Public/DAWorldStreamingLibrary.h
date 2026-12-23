// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "DAWorldStreamingLibrary.generated.h"

class AActor;
class ADAInstancedScatter;
class UWorld;

/** Which chunk a spot belongs to, and how chunk actors are labelled: "SR_dress_trees" becomes "SR_dress_trees_cell_-3_4". */
struct DA_API FDASceneryCells
{
	static FIntPoint CellAt(const FVector& Location, double CellSize);
	static FVector CellCenter(const FIntPoint& Cell, double CellSize);

	static FString CellLabel(const FString& Label, const FIntPoint& Cell);
	static bool IsCellLabel(const FString& Label);

	/** The label without its chunk part. */
	static FString BaseLabel(const FString& Label);

	/** Whether the label, without its chunk part, ends with "_<group>" for one of the groups. */
	static bool IsInAnyGroup(const FString& Label, const TArray<FName>& Groups);
};

/**
 * Editor steps that make a level stream, called by scripts/editor/world_level.py and partition_world.py. They follow
 * UDAWorldStreamingSettings and do nothing outside the editor.
 *
 * Only scenery (ADAInstancedScatter) streams. Ground, lights, people, spawn regions and player starts stay loaded, because
 * game systems look them up at begin play and nobody may fall through ground that has not arrived yet.
 */
UCLASS()
class DA_API UDAWorldStreamingLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Whether the level uses World Partition. */
	UFUNCTION(BlueprintCallable, Category = "DarkAge|World Streaming", meta = (DevelopmentOnly))
	static bool IsPartitioned(const UWorld* World);

	/** How many mesh groups of this scenery have lost their mesh, usually because an art pack is not on this machine. */
	UFUNCTION(BlueprintCallable, Category = "DarkAge|World Streaming", meta = (DevelopmentOnly))
	static int32 CountMissingMeshes(const ADAInstancedScatter* Scatter);

	/**
	 * Replaces one scenery actor with one per chunk, holding the same instances. Mesh groups without a mesh are lost.
	 * Returns how many chunk actors were made; 0 leaves the actor as it was (already cut up, empty, or always loaded).
	 */
	UFUNCTION(BlueprintCallable, Category = "DarkAge|World Streaming", meta = (DevelopmentOnly))
	static int32 SplitScenery(ADAInstancedScatter* Scatter);

	/** Sets whether the actor streams and which distant layer it uses. Returns whether anything changed. */
	UFUNCTION(BlueprintCallable, Category = "DarkAge|World Streaming", meta = (DevelopmentOnly))
	static bool ApplyStreamingRule(AActor* Actor);

	/** Writes the chunk sizes, ranges and distant layers into the level, making missing layer assets in LayerFolder. */
	UFUNCTION(BlueprintCallable, Category = "DarkAge|World Streaming", meta = (DevelopmentOnly))
	static bool ApplyGrid(UWorld* World, const FString& LayerFolder);

	/** What is still wrong with the level's streaming, in words. Looks at loaded actors only. Empty means fine. */
	UFUNCTION(BlueprintCallable, Category = "DarkAge|World Streaming", meta = (DevelopmentOnly))
	static TArray<FString> FindProblems(UWorld* World);
};

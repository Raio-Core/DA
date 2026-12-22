// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Dungeon/DADungeonPlanner.h"
#include "Dungeon/DADungeonTypes.h"
#include "GameFramework/Actor.h"
#include "DADungeon.generated.h"

class UInstancedStaticMeshComponent;
class UPointLightComponent;

/**
 * A barrow built from the dungeon kit. Drop it in a level and either let it lay itself out from a seed, or switch bGenerate
 * off and list the rooms and doors by hand (one room is fine). The server may also spawn one while the game runs.
 * Only the layout is sent; server and clients each build the same meshes and collision from it.
 * The middle of the actor is the lowest X and Y corner of cell 0,0, at floor height.
 */
UCLASS()
class DAENCOUNTERS_API ADADungeon : public AActor
{
	GENERATED_BODY()

public:
	ADADungeon();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void OnConstruction(const FTransform& Transform) override;

	/** Server: spawns a generated barrow. */
	static ADADungeon* SpawnGenerated(UWorld& World, const FTransform& Transform, int32 InSeed, const FDADungeonRules& InRules);

	/** Server: replaces the layout. A layout FDADungeonKit::Validate refuses changes nothing. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Dungeon")
	EDADungeonLayoutResult SetLayout(const FDADungeonLayout& NewLayout);

	const FDADungeonLayout& GetLayout() const { return Layout; }

	/** World positions on the floor, for spawners, chests, bosses and gates. */
	UFUNCTION(BlueprintPure, Category = "Dungeon")
	TArray<FVector> GetMarkerLocations(EDADungeonMarkerKind Kind) const;

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void OnRep_Layout();

	void Rebuild();
	void Clear();
	void AddTorchLight(const FVector& Location);

	/** Off = the rooms listed in Layout. */
	UPROPERTY(EditAnywhere, Category = "Dungeon")
	bool bGenerate = true;

	UPROPERTY(EditAnywhere, Category = "Dungeon", meta = (EditCondition = "bGenerate"))
	int32 Seed = 1;

	UPROPERTY(EditAnywhere, Category = "Dungeon", meta = (EditCondition = "bGenerate"))
	FDADungeonRules Rules;

	UPROPERTY(EditAnywhere, ReplicatedUsing = OnRep_Layout, Category = "Dungeon", meta = (EditCondition = "!bGenerate"))
	FDADungeonLayout Layout;

	/** One per EDADungeonPiece. */
	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> PieceMeshes;

	/** Grey boxes for pieces whose mesh is not on this machine: solid ones, and ones to walk through. */
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> SolidBoxes;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> LooseBoxes;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UPointLightComponent>> TorchLights;

	bool bBuilt = false;
};

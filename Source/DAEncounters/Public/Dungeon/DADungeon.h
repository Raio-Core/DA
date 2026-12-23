// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Dungeon/DADungeonMap.h"
#include "Dungeon/DADungeonPlanner.h"
#include "Dungeon/DADungeonSettings.h"
#include "Dungeon/DADungeonTypes.h"
#include "GameFramework/Actor.h"
#include "Templates/SubclassOf.h"
#include "DADungeon.generated.h"

class UDADungeonGarrison;
class UInstancedStaticMeshComponent;
class UPointLightComponent;
class UStaticMesh;

/**
 * A dungeon built from one of the dungeon kits: a barrow unless Kit or a subclass (DADungeonKinds.h) says otherwise. Drop it in a level and either let it lay itself out from a seed, or switch
 * bAutoLayout off and list the rooms and doors by hand (one room is fine). The server may also spawn one while the game runs.
 * Only the layout and dressing are sent; server and clients each build the same meshes and collision from them.
 * The middle of the actor is the lowest X and Y corner of cell 0,0, at floor height.
 */
UCLASS()
class DAENCOUNTERS_API ADADungeon : public AActor
{
	GENERATED_BODY()

public:
	ADADungeon();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PostRepNotifies() override;
	virtual void OnConstruction(const FTransform& Transform) override;

	/** Server: spawns a generated barrow. */
	static ADADungeon* SpawnGenerated(UWorld& World, const FTransform& Transform, int32 InSeed, const FDADungeonRules& InRules);

	/**
	 * Server: spawns a dungeon of a class, usually a Blueprint, with that class's own rules, dressing and meshes. InSeed is
	 * for classes with bAutoLayout on; a hand-built one keeps its rooms. bBossAway leaves the boss out.
	 */
	static ADADungeon* SpawnFromClass(UWorld& World, TSubclassOf<ADADungeon> DungeonClass, const FTransform& Transform, int32 InSeed, bool bBossAway = false);

	/** Server: replaces the layout and switches bAutoLayout off. A layout FDADungeonKit::Validate refuses changes nothing. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Dungeon")
	EDADungeonLayoutResult SetLayout(const FDADungeonLayout& NewLayout);

	/** Server: lays the dungeon out again from a seed, with its own Rules, and switches bAutoLayout on. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Dungeon")
	void Regenerate(int32 NewSeed);

	/** Button in the details panel: tries another seed. Does nothing for a hand-built dungeon. */
	UFUNCTION(CallInEditor, Category = "Dungeon")
	void TryAnotherSeed();

	const FDADungeonLayout& GetLayout() const { return Layout; }

	EDADungeonKitType GetKit() const { return Kit; }
	const FDADungeonRules& GetRules() const { return Rules; }
	const FDADungeonDressing& GetDressing() const { return Dressing; }

	/** World positions on the floor, for spawners, chests, bosses and gates. */
	UFUNCTION(BlueprintPure, Category = "Dungeon")
	TArray<FVector> GetMarkerLocations(EDADungeonMarkerKind Kind) const;

	/** Whether a world position is within the box around all rooms, give or take a metre. */
	UFUNCTION(BlueprintPure, Category = "Dungeon")
	bool IsInside(const FVector& WorldLocation) const;

	/** Index into the layout's rooms, or -1 outside all of them. Server only. */
	UFUNCTION(BlueprintPure, Category = "Dungeon")
	int32 GetRoomAt(const FVector& WorldLocation) const;

	/** The way on foot between two places inside, in world space. Server only. False if there is none. */
	bool FindWay(const FVector& From, const FVector& To, FDADungeonStep& OutStep) const;

	/** Who lives here. Never null. */
	UFUNCTION(BlueprintPure, Category = "Dungeon")
	UDADungeonGarrison* GetGarrison() const { return Garrison; }

protected:
	virtual void BeginPlay() override;

	/**
	 * What it is built of. This changes only the look and the walls: rules, dressing and garrison stay as they are. For a whole
	 * hideout or warren place a DA Bandit Hideout or DA Rootrot Warren instead, or make a Blueprint of one.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_Build, Category = "Dungeon")
	EDADungeonKitType Kit = EDADungeonKitType::Barrow;

	/**
	 * On: the dungeon lays itself out from Seed and Rules.
	 * Off: it is built by hand from the rooms and doors in Layout. Switching off keeps the last automatic layout to edit.
	 * Each dungeon has its own switch; a Blueprint of this class can carry its own defaults.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dungeon")
	bool bAutoLayout = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dungeon", meta = (EditCondition = "bAutoLayout", EditConditionHides))
	int32 Seed = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dungeon", meta = (EditCondition = "bAutoLayout", EditConditionHides))
	FDADungeonRules Rules;

	/** Greyed out while the layout is automatic, which overwrites it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_Build, Category = "Dungeon", meta = (EditCondition = "!bAutoLayout"))
	FDADungeonLayout Layout;

	/** Used by automatic and hand-built layouts alike. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_Build, Category = "Dungeon")
	FDADungeonDressing Dressing;

	/** Other meshes for this dungeon only. Pieces not listed use Project Settings > DarkAge Dungeons. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_Build, Category = "Dungeon", meta = (TitleProperty = "Piece"))
	TArray<FDADungeonMesh> MeshOverrides;

	/** The enemies, the boss and what they drop, for this dungeon only. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dungeon")
	TObjectPtr<UDADungeonGarrison> Garrison;

private:
	UFUNCTION()
	void OnRep_Build();

	void Rebuild();
	void Clear();
	/** The override for this dungeon, or else the kit's. Null if there is none. */
	const FDADungeonMesh* FindPiece(EDADungeonPiece Piece) const;
	void AddTorchLight(const FVector& Location);

	/** One per EDADungeonPiece. */
	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> PieceMeshes;

	/** Grey boxes for pieces whose mesh is not on this machine: solid ones, and ones to walk through. */
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> SolidBoxes;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> LooseBoxes;

	/** Never seen: what players bump into for pieces with bBoxCollision whose mesh is here. */
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> HiddenBoxes;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UPointLightComponent>> TorchLights;

	/** Server only: enemies are thought for there. */
	FDADungeonMap Map;

	bool bBuilt = false;
	bool bRebuildAfterNotifies = false;
};

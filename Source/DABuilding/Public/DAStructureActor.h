// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAPartList.h"
#include "DAStructureShape.h"
#include "GameFramework/Actor.h"
#include "DAStructureActor.generated.h"

class UInstancedStaticMeshComponent;
class UStaticMesh;
struct FStreamableHandle;

/** What one structure costs the machine it is on. */
struct FDAStructureDrawStats
{
	int32 Shown = 0;
	/** Shown pieces drawn as plain boxes. */
	int32 WithoutMesh = 0;
	int32 Boxes = 0;
	int32 MeshCopies = 0;
	double Milliseconds = 0.0;
};

/**
 * One structure in the world. The server spawns it and sends its looks and, if it has any, its list of pieces; server and
 * clients each build the same boxes from them for collision. Clients draw pieces with the medieval house kit where they have
 * it, and as those boxes where they do not. Sleeps on the network until something changes. Never saved and never placed by
 * hand: the record in UDAStructureSubsystem is the truth.
 */
UCLASS(NotPlaceable, NotBlueprintable, Transient)
class DABUILDING_API ADAStructureActor : public AActor
{
	GENERATED_BODY()

public:
	ADAStructureActor();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server only. NewParts is null if the pieces are the same as before. Does nothing if the looks are too. */
	void SetStructure(const FDAStructureLooks& NewLooks, const TArray<FDAStructurePart>* NewParts);
	const FDAStructureLooks& GetLooks() const { return Looks; }

	int32 GetNumPartsReceived() const { return Parts.Num(); }
	const FDAStructureDrawStats& GetDrawStats() const { return DrawStats; }

private:
	UFUNCTION()
	void OnRep_Looks();

	UFUNCTION()
	void OnRep_PartChunks();

	void Rebuild();
	/** Starts loading the kit once. Rebuilds when it arrives, if anything was drawn without it. */
	void LoadKit();
	void OnKitLoaded();
	UInstancedStaticMeshComponent* FindOrAddKitMesh(UStaticMesh* Mesh);
	void PaintMeshes();

	UPROPERTY(ReplicatedUsing = OnRep_Looks)
	FDAStructureLooks Looks;

	UPROPERTY(ReplicatedUsing = OnRep_PartChunks)
	TArray<FDAPartChunk> PartChunks;

	/** PartChunks unpacked, in the order they go up. */
	TArray<FDAStructurePart> Parts;

	/** Plain boxes, seen and solid. One per EDAShapeLook. */
	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Meshes;

	/** Solid but unseen boxes under the pieces that a kit mesh is drawn for. */
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> Solid;

	/** Seen but not solid. */
	UPROPERTY(Transient)
	TMap<TObjectPtr<UStaticMesh>, TObjectPtr<UInstancedStaticMeshComponent>> KitMeshes;

	TSharedPtr<FStreamableHandle> KitLoad;
	FDAStructureDrawStats DrawStats;
	bool bKitAsked = false;
	/** Something was drawn as boxes because its mesh was still loading. */
	bool bWaitingForKit = false;
	bool bPainted = false;
};

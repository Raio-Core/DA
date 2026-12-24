// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "Combat/DASiegeTarget.h"
#include "CoreMinimal.h"
#include "DAPartList.h"
#include "DAPieceCopies.h"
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
	/** The last change, not the whole building. */
	double Milliseconds = 0.0;
};

/**
 * One structure in the world. The server spawns it and sends its looks and, if it has any, its list of pieces; server and
 * clients each build the same boxes from them for collision. Clients draw pieces with the medieval house kit where they have
 * it, and as those boxes where they do not. Sleeps on the network until something changes. Never saved and never placed by
 * hand: the record in UDAStructureSubsystem is the truth.
 */
UCLASS(NotPlaceable, NotBlueprintable, Transient)
class DABUILDING_API ADAStructureActor : public AActor, public IDASiegeTarget
{
	GENERATED_BODY()

public:
	ADAStructureActor();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Only a guild's Keep in a siege takes any: see UDAKeepSubsystem. */
	virtual bool ServerTakeSiegeHit(AActor* Attacker, const FDACombatHit& Hit) override;

	/** Server only. NewParts is null if the pieces are the same as before. Does nothing if the looks are too. */
	void SetStructure(const FDAStructureLooks& NewLooks, const TArray<FDAStructurePart>* NewParts);
	const FDAStructureLooks& GetLooks() const { return Looks; }

	int32 GetNumPartsReceived() const { return Parts.Num(); }
	/** The pieces this machine knows, in the order they go up. */
	const TArray<FDAStructurePart>& GetParts() const { return Parts; }
	const FDAStructureDrawStats& GetDrawStats() const { return DrawStats; }

private:
	UFUNCTION()
	void OnRep_Looks();

	UFUNCTION()
	void OnRep_PartChunks();

	/** Brings what is drawn in line with Looks and Parts. */
	void Rebuild();
	/** Stakes, or the plain house: always drawn anew. */
	void DrawBoxes();
	/** Takes out the pieces that are gone and adds the new ones. The rest is not touched. */
	void UpdatePieces();
	void TakeOutPiece(uint32 Piece);
	void ClearDrawn();
	/** Starts loading the kit once. Pieces drawn without it are drawn again when it arrives. */
	void LoadKit();
	void OnKitLoaded();

	/** Every instanced mesh by number: one per EDAShapeLook, then Solid, then KitMeshes. */
	UInstancedStaticMeshComponent* GetDrawn(int32 Mesh) const;
	int32 FindOrAddKitMesh(UStaticMesh* Mesh);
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
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> KitMeshes;

	/** Which copies in which mesh belong to which piece. Empty while stakes or a plain house are drawn. */
	FDAPieceCopies Copies;
	/** Pieces drawn as plain boxes. */
	TSet<uint32> WithoutMesh;

	TSharedPtr<FStreamableHandle> KitLoad;
	FDAStructureDrawStats DrawStats;
	bool bKitAsked = false;
	bool bPainted = false;
};

// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAStructureShape.h"
#include "GameFramework/Actor.h"
#include "DAStructureActor.generated.h"

class UInstancedStaticMeshComponent;
class UStaticMesh;

/**
 * One structure in the world. The server spawns it and sends only its looks; server and clients each build the same boxes
 * from them, for collision and for drawing. Sleeps on the network until something changes. Never saved and never placed
 * by hand: the record in UDAStructureSubsystem is the truth.
 */
UCLASS(NotPlaceable, NotBlueprintable, Transient)
class DABUILDING_API ADAStructureActor : public AActor
{
	GENERATED_BODY()

public:
	ADAStructureActor();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server only. Does nothing if the looks are the same. */
	void SetLooks(const FDAStructureLooks& NewLooks);
	const FDAStructureLooks& GetLooks() const { return Looks; }

private:
	UFUNCTION()
	void OnRep_Looks();

	void Rebuild();
	void PaintMeshes();

	UPROPERTY(ReplicatedUsing = OnRep_Looks)
	FDAStructureLooks Looks;

	/** One per EDAShapeLook. */
	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Meshes;

	bool bPainted = false;
};

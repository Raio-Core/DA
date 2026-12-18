// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DAAdminBlock.generated.h"

class UStaticMesh;
class UStaticMeshComponent;
class UMaterialInterface;

/**
 * A grey-box block placed by the admin building helpers (block and prefab commands). Spawned only by the server in
 * development builds, replicated so every client sees it, never saved, and removed with "blocks clear" or when the
 * server stops. Use it to rough out a space while playtesting, then rebuild it properly in the editor.
 */
UCLASS(NotBlueprintable)
class DAADMIN_API ADAAdminBlock : public AActor
{
	GENERATED_BODY()

public:
	ADAAdminBlock();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server: sets the mesh (and optional material) every client will show. */
	void ServerSetLook(UStaticMesh* InMesh, UMaterialInterface* InMaterial);

	/** The engine basic shape for an EDAAdminShape value (cast from uint8), loaded with this class so it is cooked. */
	UStaticMesh* GetShapeMesh(uint8 Shape) const;

private:
	UFUNCTION()
	void OnRep_Look();

	UPROPERTY(VisibleAnywhere, Category = "Block")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(ReplicatedUsing = OnRep_Look)
	TObjectPtr<UStaticMesh> BlockMesh;

	UPROPERTY(ReplicatedUsing = OnRep_Look)
	TObjectPtr<UMaterialInterface> BlockMaterial;

	/** Cube, cylinder, sphere, cone, plane: hard references so a packaged development build has them. */
	UPROPERTY(VisibleDefaultsOnly, Category = "Block")
	TArray<TObjectPtr<UStaticMesh>> ShapeMeshes;
};

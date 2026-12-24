// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Dungeon/DADungeonLockout.h"
#include "Dungeon/DADungeonTypes.h"
#include "Engine/DeveloperSettings.h"
#include "DADungeonSettings.generated.h"

class UMaterialInterface;
class UStaticMesh;

USTRUCT(BlueprintType)
struct DAENCOUNTERS_API FDADungeonMesh
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon")
	EDADungeonPiece Piece = EDADungeonPiece::Floor;

	/** Must have the size, pivot and facing written down in FDADungeonKit, or be brought to them by Fit. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon")
	TSoftObjectPtr<UStaticMesh> Mesh;

	/** Moves, turns and scales the mesh to the size and pivot the kit expects. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon")
	FTransform Fit;

	/** On every part of the mesh instead of its own materials. Empty = its own. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon")
	TSoftObjectPtr<UMaterialInterface> Material;

	/**
	 * On = players bump into plain boxes of the size the kit expects, whatever collision the mesh has, and the server does not need
	 * the mesh. Off = the mesh's own collision.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon")
	bool bBoxCollision = false;
};

/** Project Settings > Game > DarkAge Dungeons. Server and clients must have the same meshes: both build the collision. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DarkAge Dungeons"))
class DAENCOUNTERS_API UDADungeonSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UDADungeonSettings();

	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	/** A kit's own mesh for a piece, or else the barrow's. Null if neither has one. */
	const FDADungeonMesh* FindMesh(EDADungeonPiece Piece, EDADungeonKitType Kit = EDADungeonKitType::Barrow) const;

	/** The override for this dungeon if there is one, or else Lockout. */
	const FDADungeonLockoutRules& GetLockoutRules(FName DungeonId) const;

	/** The barrow kit. A piece whose mesh is missing is drawn as grey boxes of the same size. */
	UPROPERTY(Config, EditAnywhere, Category = "Barrow Kit", meta = (TitleProperty = "Piece"))
	TArray<FDADungeonMesh> BarrowMeshes;

	/** Bandit hideouts. Pieces not listed use the barrow kit. */
	UPROPERTY(Config, EditAnywhere, Category = "Bandit Hideout Kit", meta = (TitleProperty = "Piece"))
	TArray<FDADungeonMesh> HideoutMeshes;

	/** Rootrot warrens. Pieces not listed use the barrow kit. */
	UPROPERTY(Config, EditAnywhere, Category = "Rootrot Warren Kit", meta = (TitleProperty = "Piece"))
	TArray<FDADungeonMesh> WarrenMeshes;

	UPROPERTY(Config, EditAnywhere, Category = "Torches")
	FLinearColor TorchColor = FLinearColor(1.f, 0.5f, 0.18f);

	UPROPERTY(Config, EditAnywhere, Category = "Torches", meta = (ClampMin = "0", Units = "cd"))
	float TorchBrightness = 25.f;

	UPROPERTY(Config, EditAnywhere, Category = "Torches", meta = (ClampMin = "0", Units = "cm"))
	float TorchReach = 1000.f;

	/** Torch light fades out this far from the camera. */
	UPROPERTY(Config, EditAnywhere, Category = "Torches", meta = (ClampMin = "0", Units = "cm"))
	float TorchDrawDistance = 6000.f;

	/** How far above its gate a party's dungeon is built. Keep it above 600 m, or players on the ground are sent it too. */
	UPROPERTY(Config, EditAnywhere, Category = "Gates", meta = (ClampMin = "10000", Units = "cm"))
	float InstanceHeight = 100000.f;

	/** Smallest distance between two open dungeons. Below 600 m each party is also sent its neighbours' dungeons. */
	UPROPERTY(Config, EditAnywhere, Category = "Gates", meta = (ClampMin = "30000", Units = "cm"))
	float InstanceSpacing = 70000.f;

	/** How long a party waits before it can fight a dungeon's boss again. Changes also count for bosses already killed. */
	UPROPERTY(Config, EditAnywhere, Category = "Boss Lockout")
	FDADungeonLockoutRules Lockout;

	/** Other rules for some dungeons, by the Dungeon Id on their gates. The first match is used. */
	UPROPERTY(Config, EditAnywhere, Category = "Boss Lockout", meta = (TitleProperty = "DungeonId"))
	TArray<FDADungeonLockoutOverride> LockoutOverrides;

	/**
	 * Whether staff may lift lockouts with "da clearlockout". Which staff is set in Project Settings > DarkAge Admin >
	 * Command Rules (Game Masters and up unless changed). Players never can.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Boss Lockout")
	bool bAdminsMayClearLockouts = true;
};

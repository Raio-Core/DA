// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Dungeon/DADungeonTypes.h"
#include "Engine/DeveloperSettings.h"
#include "DADungeonSettings.generated.h"

class UStaticMesh;

USTRUCT(BlueprintType)
struct DAENCOUNTERS_API FDADungeonMesh
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon")
	EDADungeonPiece Piece = EDADungeonPiece::Floor;

	/** Must have the size, pivot and facing written down in FDADungeonKit. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon")
	TSoftObjectPtr<UStaticMesh> Mesh;
};

/** Project Settings > Game > DarkAge Dungeons. Server and clients must have the same meshes: both build the collision. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DarkAge Dungeons"))
class DAENCOUNTERS_API UDADungeonSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UDADungeonSettings();

	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	const TSoftObjectPtr<UStaticMesh>* FindMesh(EDADungeonPiece Piece) const;

	/** The barrow kit. A piece whose mesh is missing is drawn as grey boxes of the same size. */
	UPROPERTY(Config, EditAnywhere, Category = "Barrow Kit", meta = (TitleProperty = "Piece"))
	TArray<FDADungeonMesh> BarrowMeshes;

	UPROPERTY(Config, EditAnywhere, Category = "Torches")
	FLinearColor TorchColor = FLinearColor(1.f, 0.5f, 0.18f);

	UPROPERTY(Config, EditAnywhere, Category = "Torches", meta = (ClampMin = "0", Units = "cd"))
	float TorchBrightness = 25.f;

	UPROPERTY(Config, EditAnywhere, Category = "Torches", meta = (ClampMin = "0", Units = "cm"))
	float TorchReach = 1000.f;

	/** Torch light fades out this far from the camera. */
	UPROPERTY(Config, EditAnywhere, Category = "Torches", meta = (ClampMin = "0", Units = "cm"))
	float TorchDrawDistance = 6000.f;
};

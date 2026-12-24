// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "DAWorldStreamingSettings.generated.h"

/** How the far-away stand-in for a chunk of scenery is made. */
UENUM(BlueprintType)
enum class EDADistantSceneryKind : uint8
{
	/** The same meshes at their lowest detail, still instanced. Quick to build and small on disk. Best for trees and rocks. */
	Instanced,
	/** Every mesh of the chunk joined into one, at full shape. */
	Merged,
	/** Joined into one mesh, then reduced. */
	Simplified,
	/** One new low-detail mesh wrapped around the chunk, with its colours baked into a texture. Slow to build. Best for buildings. */
	Approximated,
};

/** One kind of distant scenery (one Unreal HLOD layer), and the scenery groups that use it. */
USTRUCT(BlueprintType)
struct DA_API FDADistantSceneryLayer
{
	GENERATED_BODY()

	/** Letters and digits only: the layer's asset is named HLOD_<Name>. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Distant Scenery")
	FName Name;

	/** Used when the layer's asset is first made. Afterwards, change the asset itself. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Distant Scenery")
	EDADistantSceneryKind Kind = EDADistantSceneryKind::Instanced;

	/** Last part of the scenery actors' labels: "houses" is both SR_dress_houses and ST_houses. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Distant Scenery")
	TArray<FName> Groups;
};

/**
 * How the open world is cut into chunks that load around each player (Project Settings > Game > DarkAge World Streaming).
 * Read by the editor scripts only. After a change, run scripts/partition-world.ps1 again with the parts it names for that
 * setting (Docs/TDD/17-World-Streaming.md); the game itself uses what is saved in the map.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DarkAge World Streaming"))
class DA_API UDAWorldStreamingSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UDAWorldStreamingSettings();

	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	/** Side of one chunk of scenery. Smaller loads less at once but makes many more files. Needs the scenery placed again. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Config, Category = "Chunks", meta = (ClampMin = "128", ClampMax = "4096", Units = "m"))
	float CellSizeMeters = 512.f;

	/** Chunks closer than this to a player are loaded in full. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Config, Category = "Chunks", meta = (ClampMin = "256", ClampMax = "8192", Units = "m"))
	float LoadingRangeMeters = 1024.f;

	/** Scenery groups that are never cut up or unloaded, by the last part of their actors' labels. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Config, Category = "Chunks")
	TArray<FName> AlwaysLoadedGroups;

	/** Side of one chunk of distant scenery. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Config, Category = "Distant Scenery", meta = (ClampMin = "256", ClampMax = "8192", Units = "m"))
	float DistantCellSizeMeters = 1024.f;

	/** Distant scenery is drawn out to this range; beyond it only the ground is left. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Config, Category = "Distant Scenery", meta = (ClampMin = "512", ClampMax = "16384", Units = "m"))
	float DistantRangeMeters = 3072.f;

	/** Groups in no layer simply disappear when their chunk unloads, which suits grass and small props. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Config, Category = "Distant Scenery")
	TArray<FDADistantSceneryLayer> DistantLayers;

	/** The layer a scenery label belongs to, or null. */
	const FDADistantSceneryLayer* FindDistantLayer(const FString& Label) const;

	bool IsAlwaysLoaded(const FString& Label) const;
};

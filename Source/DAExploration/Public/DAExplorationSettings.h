// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Discovery/DADiscoveryTypes.h"
#include "Engine/DeveloperSettings.h"
#include "DAExplorationSettings.generated.h"

class UStaticMesh;

/** How the marker for one kind of place looks. Swap the plain shapes for pack meshes here; no code changes. */
USTRUCT(BlueprintType)
struct DAEXPLORATION_API FDADiscoveryLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	EDADiscoveryKind Kind = EDADiscoveryKind::Wonder;

	/** Needs collision that blocks Visibility, or the E prompt cannot see it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	TSoftObjectPtr<UStaticMesh> Mesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	FVector Scale = FVector::OneVector;

	/** How far the mesh's pivot sits above the ground. Half the height for shapes with their pivot in the middle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look", meta = (Units = "cm"))
	float PivotHeight = 0.f;
};

/** Project Settings > Game > DarkAge Exploration. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DarkAge Exploration"))
class DAEXPLORATION_API UDAExplorationSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UDAExplorationSettings();

	virtual FName GetCategoryName() const override { return FName(TEXT("Game")); }

	/** The look for a kind, or null if the list has no row for it. */
	const FDADiscoveryLook* FindLook(EDADiscoveryKind Kind) const;

	UPROPERTY(Config, EditAnywhere, Category = "Rules")
	bool bEnabled = true;

	/** How often the server checks where everyone is. */
	UPROPERTY(Config, EditAnywhere, Category = "Rules", meta = (ClampMin = "0.25", UIMax = "5.0", Units = "s"))
	float ScanSeconds = 1.f;

	/** A place's marker is put in the world once somebody comes this close. */
	UPROPERTY(Config, EditAnywhere, Category = "Rules", meta = (ClampMin = "100.0", Units = "m"))
	float WakeMetres = 300.f;

	/** Someone holding a riddle is told they are near its place within this distance. 0 = never told. */
	UPROPERTY(Config, EditAnywhere, Category = "Rules", meta = (ClampMin = "0.0", Units = "m"))
	float CloseMetres = 100.f;

	/** Any one of these, carried or worn, is enough to dig. */
	UPROPERTY(Config, EditAnywhere, Category = "Rules")
	TArray<FName> DigTools;

	/** Tell the whole server when a place is found for the first time. */
	UPROPERTY(Config, EditAnywhere, Category = "Rules")
	bool bAnnounceFirstFinds = true;

	UPROPERTY(Config, EditAnywhere, Category = "Look")
	TArray<FDADiscoveryLook> Looks;

	/** Used instead of the kind's look where the level already has something built. */
	UPROPERTY(Config, EditAnywhere, Category = "Look")
	FDADiscoveryLook BuiltLook;

	/** Markers further than this from a player are not sent to them. */
	UPROPERTY(Config, EditAnywhere, Category = "Look", meta = (ClampMin = "50.0", Units = "m"))
	float VisibleMetres = 300.f;
};

// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "UObject/SoftObjectPtr.h"
#include "DAPlaceholderArtSettings.generated.h"

class AActor;
class UMaterialInterface;
class UStaticMesh;

/** How a pack mesh is sized against the engine shape it stands in for. */
UENUM(BlueprintType)
enum class EDAPlaceholderFit : uint8
{
	/** The pack mesh at its own size (times Scale). Pack meshes are usually modelled at real size. */
	None,
	/** One scale for all axes, so its widest side matches the shape's widest side. */
	Footprint,
	/** One scale for all axes, so its height matches the shape's height. */
	Height,
	/** Each axis on its own, so it fills the shape's box exactly. Stretches the mesh. */
	Stretch,
};

/** One more mesh that belongs to a swap: the anvil beside the fire, the bread on the stall. */
USTRUCT(BlueprintType)
struct FDAPlaceholderPart
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Art")
	TSoftObjectPtr<UStaticMesh> Mesh;

	/** Optional: worn on every slot of the mesh. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Art")
	TSoftObjectPtr<UMaterialInterface> Material;

	/** Where the mesh's pivot goes, from the middle of the shape's floor, in the actor's own axes. +X is the side people use. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Art", meta = (Units = "cm"))
	FVector Location = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Art")
	FRotator Rotation = FRotator::ZeroRotator;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Art")
	FVector Scale = FVector::OneVector;
};

/**
 * One swap: actors of ActorClass (and its children) that still show an engine shape get Mesh drawn in its place.
 * Looks only. The shape stays as an invisible box, so the E prompt, collision and the server see exactly what they saw
 * before, with or without the pack on this machine. A Blueprint that already gives the actor a real mesh is left alone.
 */
USTRUCT(BlueprintType)
struct FDAPlaceholderArt
{
	GENERATED_BODY()

	/** Shown in logs and the review file, e.g. "Forge". */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Art")
	FName Slot;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Art")
	TSoftClassPtr<AActor> ActorClass;

	/**
	 * Optional: only actors whose property of this name reads MatchValue, e.g. StationTag / Station.Forge or
	 * Kind / IronVein. Compared as exported text, case ignored, MatchValue anywhere in it.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Art")
	FName MatchProperty;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Art")
	FString MatchValue;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Art")
	TSoftObjectPtr<UStaticMesh> Mesh;

	/** Optional, by slot. Empty keeps the mesh's own materials. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Art")
	TArray<TSoftObjectPtr<UMaterialInterface>> Materials;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Art")
	EDAPlaceholderFit Fit = EDAPlaceholderFit::None;

	/** Applied after Fit. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Art")
	FVector Scale = FVector::OneVector;

	/** Turns the mesh on the spot, e.g. yaw 90 when the pack model faces +X instead of the shape's front. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Art")
	FRotator Rotation = FRotator::ZeroRotator;

	/** Nudge after the mesh is stood on the shape's floor, in the actor's own axes. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Art", meta = (Units = "cm"))
	FVector Offset = FVector::ZeroVector;

	/** Stand the mesh's lowest point where the shape's lowest point was. Off = pivots meet. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Art")
	bool bStandOnFloor = true;

	/** Drawn along with Mesh. A part whose mesh is not on this machine is left out. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Art")
	TArray<FDAPlaceholderPart> Parts;
};

/**
 * Project Settings > Game > DarkAge Placeholder Art. Private to DAGameplay (its DeveloperSettings dependency is private). Filled by scripts/editor/dress_placeholders.py from the packs on
 * this machine. A mesh that is missing here (a server, a CI clone) just leaves the engine shape showing.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DarkAge Placeholder Art"))
class UDAPlaceholderArtSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return FName(TEXT("Game")); }

	UPROPERTY(Config, EditAnywhere, BlueprintReadWrite, Category = "Art")
	bool bEnabled = true;

	/** The most specific row wins: one with MatchProperty beats one without, a child class beats its parent. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadWrite, Category = "Art")
	TArray<FDAPlaceholderArt> Swaps;

	/** For editor scripts: replaces Swaps and writes them to Config/DefaultGame.ini. Editor only; false elsewhere. */
	UFUNCTION(BlueprintCallable, Category = "DarkAge|Art")
	static bool SaveSwaps(const TArray<FDAPlaceholderArt>& NewSwaps);

	/** For editor scripts: writes any settings object to its default config file (DefaultGame.ini). Editor only. */
	UFUNCTION(BlueprintCallable, Category = "DarkAge|Art")
	static bool SaveSettingsObject(UObject* SettingsObject);
};

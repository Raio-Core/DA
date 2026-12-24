// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Art/DAPlaceholderArtSettings.h"
#include "Engine/DeveloperSettings.h"
#include "UObject/SoftObjectPtr.h"
#include "DASpentArtSettings.generated.h"

class AActor;
class UMaterialInterface;
class USoundBase;
class UStaticMesh;

/** How a row reads the actor's state property to decide it is spent. */
UENUM(BlueprintType)
enum class EDASpentTest : uint8
{
	/** A number at or below zero: a gather node's charges left. */
	AtMostZero,
	/** The value's name is one of SpentValue's words, split by | ("Open|Empty" for a treasure site). Case ignored. */
	TextMatches,
};

/**
 * One spent look: while an actor of ActorClass (and MatchProperty contains MatchValue) reads as spent, its drawn look is
 * hidden and Mesh is shown in its place: a stump for a felled tree, rubble for a worked-out vein, an open chest.
 * Looks only. The actor's collision, prompt and the server are untouched, and the live look comes back when it regrows
 * or refills. Fit, Scale, Rotation, Offset and bStandOnFloor work as in DarkAge Placeholder Art, measured against the
 * actor's own shape.
 */
USTRUCT(BlueprintType)
struct FDASpentArt
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spent")
	FName Slot;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spent")
	TSoftClassPtr<AActor> ActorClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spent")
	FName MatchProperty;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spent")
	FString MatchValue;

	/** The replicated property to watch: ReplicatedCharges on a gather node, State on a chest or bell. Private is fine. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spent")
	FName StateProperty;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spent")
	EDASpentTest Test = EDASpentTest::AtMostZero;

	/** For TextMatches: the state names that count as spent, split by |. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spent")
	FString SpentValue;

	/**
	 * A Blueprint of the actor that implements this event already swaps its own spent look (OnChargesChanged,
	 * OnTreasureStateChanged), so it is left alone. None = never skip.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spent")
	FName BlueprintEvent;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spent|Look")
	TSoftObjectPtr<UStaticMesh> Mesh;

	/** Optional, by slot. Empty keeps the mesh's own materials. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spent|Look")
	TArray<TSoftObjectPtr<UMaterialInterface>> Materials;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spent|Look")
	EDAPlaceholderFit Fit = EDAPlaceholderFit::None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spent|Look")
	FVector Scale = FVector::OneVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spent|Look")
	FRotator Rotation = FRotator::ZeroRotator;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spent|Look", meta = (Units = "cm"))
	FVector Offset = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spent|Look")
	bool bStandOnFloor = true;

	/** Keep the live look showing as well (the spent mesh is an addition, like a lid). Off hides it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spent|Look")
	bool bKeepLiveLook = false;

	/** Optional one-shot effect when it becomes spent while someone is near: falling leaves, rock dust. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spent|Moment", meta = (AllowedClasses = "/Script/Niagara.NiagaraSystem,/Script/Engine.ParticleSystem"))
	TSoftObjectPtr<UObject> SpentEffect;

	/** Optional sound at the same moment: a tree crashing down, a lid creaking open. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spent|Moment")
	TSoftObjectPtr<USoundBase> SpentSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spent|Moment", meta = (ClampMin = "0.0", ClampMax = "4.0"))
	float SoundVolume = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spent|Moment", meta = (ClampMin = "100.0", Units = "cm"))
	float SoundFalloff = 2500.f;
};

/**
 * Project Settings > Game > DarkAge Spent Art. Ships with rows for trees, rocks, iron veins, herb patches, salt
 * deposits, barrow chests and buried bells that point at simple meshes scripts/editor/dress_spent.py builds in
 * Content/DarkAge/Art/Meshes; its scan and apply swap in pack meshes where they fit. A row whose mesh is missing here
 * does nothing, so the live look simply stays.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DarkAge Spent Art"))
class UDASpentArtSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UDASpentArtSettings();

	virtual FName GetCategoryName() const override { return FName(TEXT("Game")); }

	UPROPERTY(Config, EditAnywhere, BlueprintReadWrite, Category = "Spent")
	bool bEnabled = true;

	/** How often watched actors are checked. A state change shows within this long. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadWrite, Category = "Spent", meta = (ClampMin = "0.05", ClampMax = "2.0", Units = "s"))
	float CheckSeconds = 0.2f;

	/** The one-shot effect and sound play only within this distance of the camera. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadWrite, Category = "Spent", meta = (ClampMin = "500.0", Units = "cm"))
	float MomentDistance = 5000.f;

	UPROPERTY(Config, EditAnywhere, BlueprintReadWrite, Category = "Spent")
	TArray<FDASpentArt> Rows;

	/** What a fresh project ships with: every gather node kind, chests and bells, pointing at the made meshes. */
	UFUNCTION(BlueprintCallable, Category = "DarkAge|Art")
	static TArray<FDASpentArt> MakeDefaultRows();
};

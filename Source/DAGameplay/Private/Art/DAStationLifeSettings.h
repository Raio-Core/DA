// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "UObject/SoftObjectPtr.h"
#include "DAStationLifeSettings.generated.h"

class AActor;
class USoundAttenuation;
class USoundBase;

/** Where on a station a light, flame, smoke or sound sits, before its Offset. Measured on everything the station draws. */
UENUM(BlueprintType)
enum class EDAStationAnchor : uint8
{
	/** The actor's own pivot. */
	Origin,
	/** Middle of the footprint, on the ground. */
	Floor,
	/** The middle of the station. */
	Middle,
	/** Middle of the footprint, at the top (a chimney, the top of a fire pit). */
	Top,
};

/** A flickering point light: the forge's glow, a hearth's warmth. Needs no asset. */
USTRUCT(BlueprintType)
struct FDAStationLight
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light")
	bool bEnabled = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light")
	FLinearColor Color = FLinearColor(1.f, 0.5f, 0.2f);

	/** In candelas, before the flicker. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light", meta = (ClampMin = "0.0", Units = "cd"))
	float Intensity = 40.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light", meta = (ClampMin = "50.0", Units = "cm"))
	float AttenuationRadius = 900.f;

	/** Bigger is softer light. A fire is a wide source. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light", meta = (ClampMin = "0.0", Units = "cm"))
	float SourceRadius = 20.f;

	/** 0 = steady, 1 = from nothing to half again as bright. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Flicker = 0.3f;

	/** Roughly how many times a second the brightness changes direction. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light", meta = (ClampMin = "0.1", ClampMax = "30.0"))
	float FlickerSpeed = 6.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light")
	EDAStationAnchor Anchor = EDAStationAnchor::Middle;

	/** After the anchor, in the actor's own axes. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light", meta = (Units = "cm"))
	FVector Offset = FVector::ZeroVector;

	/** Off by default: dozens of shadowed lights in a town cost more than they show. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light")
	bool bCastShadows = false;
};

/** A looping effect: flames, embers, chimney smoke. Niagara system or Cascade particle system from a pack. */
USTRUCT(BlueprintType)
struct FDAStationEffect
{
	GENERATED_BODY()

	/** Shown in the review file, e.g. "fire" or "smoke". */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect")
	FName Role;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect", meta = (AllowedClasses = "/Script/Niagara.NiagaraSystem,/Script/Engine.ParticleSystem"))
	TSoftObjectPtr<UObject> Effect;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect")
	EDAStationAnchor Anchor = EDAStationAnchor::Middle;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect", meta = (Units = "cm"))
	FVector Offset = FVector::ZeroVector;

	/** In the world; the station's own scale does not stretch it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect")
	FVector Scale = FVector::OneVector;
};

/** A sound on the station: a loop (crackle, bellows, flies) or an accent now and then (an anvil strike, a saw). */
USTRUCT(BlueprintType)
struct FDAStationSound
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sound")
	FName Role;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sound")
	TSoftObjectPtr<USoundBase> Sound;

	/** Optional. Empty fades the sound out over FalloffDistance. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sound")
	TSoftObjectPtr<USoundAttenuation> Attenuation;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sound", meta = (ClampMin = "0.0", ClampMax = "4.0"))
	float Volume = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sound", meta = (ClampMin = "100.0", Units = "cm"))
	float FalloffDistance = 1500.f;

	/**
	 * 0, 0 = a loop: played from a random point and started again whenever it ends near a player. Otherwise an accent,
	 * played once every Min to Max seconds while a player is near.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sound", meta = (Units = "s"))
	FVector2D EverySeconds = FVector2D::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sound")
	EDAStationAnchor Anchor = EDAStationAnchor::Middle;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sound", meta = (Units = "cm"))
	FVector Offset = FVector::ZeroVector;
};

/**
 * Makes the station's own materials breathe with the light: a scalar parameter (often "EmissiveStrength" or "Glow")
 * set to Strength times the flicker. Only materials that have the parameter are touched.
 */
USTRUCT(BlueprintType)
struct FDAStationGlow
{
	GENERATED_BODY()

	/** None = off. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glow")
	FName Parameter;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Glow", meta = (ClampMin = "0.0"))
	float Strength = 1.f;
};

/**
 * One kind of living station. Matches actors the way DarkAge Placeholder Art does: ActorClass and its children, and,
 * when MatchProperty is set, only those whose property contains MatchValue (StationTag / Station.Forge). The most
 * specific row wins. Looks and sound only: nothing here touches the station's collision, prompt or the server.
 */
USTRUCT(BlueprintType)
struct FDAStationLife
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Station")
	FName Slot;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Station")
	TSoftClassPtr<AActor> ActorClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Station")
	FName MatchProperty;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Station")
	FString MatchValue;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Station")
	FDAStationLight Light;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Station")
	TArray<FDAStationEffect> Effects;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Station")
	TArray<FDAStationSound> Sounds;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Station")
	FDAStationGlow Glow;
};

/**
 * Project Settings > Game > DarkAge Living Stations. Ships with flickering lights for forges and hearths, which need no
 * asset. scripts/editor/dress_stations.py adds flames, smoke and sound from the packs on this machine. A missing asset
 * (a server, a CI clone) just leaves that part out.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DarkAge Living Stations"))
class UDAStationLifeSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UDAStationLifeSettings();

	virtual FName GetCategoryName() const override { return FName(TEXT("Game")); }

	UPROPERTY(Config, EditAnywhere, BlueprintReadWrite, Category = "Stations")
	bool bEnabled = true;

	/** Lights are not drawn, glows not updated and accents not played beyond this distance from the camera. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadWrite, Category = "Stations", meta = (ClampMin = "500.0", Units = "cm"))
	float MaxDistance = 6000.f;

	UPROPERTY(Config, EditAnywhere, BlueprintReadWrite, Category = "Stations")
	TArray<FDAStationLife> Stations;

	/** What a fresh project ships with: a forge and a hearth light, no assets. dress_stations.py starts from these too. */
	UFUNCTION(BlueprintCallable, Category = "DarkAge|Art")
	static TArray<FDAStationLife> MakeDefaultStations();
};

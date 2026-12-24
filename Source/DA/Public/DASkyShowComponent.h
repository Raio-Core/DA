// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "DASkyShow.h"
#include "DASkyShowComponent.generated.h"

class ADAWorldEnvironment;
class UMaterialInstanceDynamic;
class UMaterialParameterCollectionInstance;
class UStaticMeshComponent;
class UVolumetricCloudComponent;
struct FDASkyState;
struct FDAWeatherLook;

/**
 * Draws what FDASkyShow works out: stars, moon, shooting stars, clouds, falling rain and snow, and what the ground wears.
 * Lives on ADASkyWeatherDriver, which calls Show every frame. Players' machines only; a dedicated server makes none of it.
 * Its materials are made by scripts/editor/make_sky_assets.py and named in Project Settings > DarkAge Sky. Any that are
 * missing are left out, and the rest still works.
 */
UCLASS()
class DA_API UDASkyShowComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	/** Brings everything up to this moment. */
	void Show(const ADAWorldEnvironment& Environment, const FDASkyState& Sky, const FDAWeatherLook& Look);

	/** How bright lightning is this frame, 0..1, for the light and the fog. */
	float GetLightning() const { return Lightning; }

	const FDAGroundCover& GetGround() const { return Ground; }

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void Build();
	UStaticMeshComponent* AddShell(const TCHAR* MeshPath, class UMaterialInterface* Material, double RadiusCm);
	void ShowClouds(const FDAWeatherLook& Look);
	void ShowFalling(const FDAWeatherLook& Look, const FVector& Eye);
	bool IsUnderRoof(const FVector& Eye);

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Dome;

	/** Rings of falling rain or snow around the eye, nearest first. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Rings;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> RingMaterials;

	UPROPERTY(Transient)
	TObjectPtr<UVolumetricCloudComponent> Clouds;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> CloudMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialParameterCollectionInstance> Shared;

	FDAGroundCover Ground;
	double LastWorldSeconds = -1.0;
	double NextRoofCheck = 0.0;
	float Lightning = 0.f;
	bool bBuilt = false;
	bool bRoofed = false;
};

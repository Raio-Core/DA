// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DASkyLight.h"
#include "DASkyShow.h"
#include "Engine/DeveloperSettings.h"
#include "DASkySettings.generated.h"

class UMaterialInterface;
class UMaterialParameterCollection;

/** What moves a cloud control. */
UENUM(BlueprintType)
enum class EDACloudDriver : uint8
{
	Cover,
	/** Rain and lightning. */
	Storm,
	Wind,
	/** The flash of the moment. */
	Lightning,
};

/** One number on the cloud material, and how it follows the weather. */
USTRUCT(BlueprintType)
struct DA_API FDACloudControl
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Clouds")
	FName Parameter;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Clouds")
	EDACloudDriver Follows = EDACloudDriver::Cover;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Clouds")
	float AtNone = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Clouds")
	float AtFull = 1.f;
};

/**
 * Project Settings > Game > DarkAge Sky. Saved to Config/DefaultGame.ini.
 * How bright the sun and moon are and how thick the fog is. Read every frame, so changes show while playing in the editor.
 * What kinds of weather look like is under DarkAge World Environment; the night and Rootrot moods are on the mood director
 * in the level.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DarkAge Sky"))
class DA_API UDASkySettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	UPROPERTY(Config, EditAnywhere, Category = "Sky", meta = (ShowOnlyInnerProperties))
	FDASkyLightRules Light;

	/** Shooting stars, lightning, settled snow and wet ground. */
	UPROPERTY(Config, EditAnywhere, Category = "Show", meta = (ShowOnlyInnerProperties))
	FDASkyShowRules Show;

	/** Stars, the Milky Way, the moon's face and shooting stars. Read when a level starts, like the two below. */
	UPROPERTY(Config, EditAnywhere, Category = "Quality")
	bool bNightSky = true;

	/** 3D clouds. The dearest part of the sky: turn off on weak graphics cards. */
	UPROPERTY(Config, EditAnywhere, Category = "Quality")
	bool bClouds = true;

	UPROPERTY(Config, EditAnywhere, Category = "Quality")
	bool bFallingRainAndSnow = true;

	/** Lower is faster and grainier. */
	UPROPERTY(Config, EditAnywhere, Category = "Quality", meta = (ClampMin = "0.1", ClampMax = "2.0"))
	float CloudQuality = 0.6f;

	/** How bright lightning flashes are. 0 turns them off, for players who must avoid flashing light. */
	UPROPERTY(Config, EditAnywhere, Category = "Quality", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float LightningStrength = 1.f;

	UPROPERTY(Config, EditAnywhere, Category = "Clouds", meta = (ClampMin = "0.2", UIMax = "10.0", Units = "km"))
	float CloudBottomKm = 2.2f;

	UPROPERTY(Config, EditAnywhere, Category = "Clouds", meta = (ClampMin = "0.2", UIMax = "12.0", Units = "km"))
	float CloudHeightKm = 5.f;

	UPROPERTY(Config, EditAnywhere, Category = "Clouds")
	TArray<FDACloudControl> CloudControls = {
		{TEXT("Cloud_GlobalCoverage"), EDACloudDriver::Cover, -0.45f, 0.4f},
		{TEXT("Cloud_GlobalDensity"), EDACloudDriver::Storm, 0.008f, 0.022f},
	};

	UPROPERTY(Config, EditAnywhere, Category = "Assets")
	TSoftObjectPtr<UMaterialInterface> CloudMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Engine/EngineSky/VolumetricClouds/m_SimpleVolumetricCloud_Inst.m_SimpleVolumetricCloud_Inst")));

	UPROPERTY(Config, EditAnywhere, Category = "Assets")
	TSoftObjectPtr<UMaterialInterface> NightSkyMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/DarkAge/World/Sky/M_DA_NightSky.M_DA_NightSky")));

	UPROPERTY(Config, EditAnywhere, Category = "Assets")
	TSoftObjectPtr<UMaterialInterface> UnderwaterMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/DarkAge/World/M_SR_Underwater.M_SR_Underwater")));

	UPROPERTY(Config, EditAnywhere, Category = "Assets")
	TSoftObjectPtr<UMaterialInterface> FallingMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/DarkAge/World/Sky/M_DA_Falling.M_DA_Falling")));

	/** Values every material may read: snow, wet, seasons, wind and the rest. */
	UPROPERTY(Config, EditAnywhere, Category = "Assets")
	TSoftObjectPtr<UMaterialParameterCollection> SharedValues = TSoftObjectPtr<UMaterialParameterCollection>(FSoftObjectPath(TEXT("/Game/DarkAge/World/Sky/MPC_DA_Sky.MPC_DA_Sky")));
};

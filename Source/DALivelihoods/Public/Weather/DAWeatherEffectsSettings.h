// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Weather/DAWeatherEffects.h"
#include "DAWeatherEffectsSettings.generated.h"

/** An oval of country on the map and the biome it counts as. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAWeatherLand
{
	GENERATED_BODY()

	FDAWeatherLand() = default;
	FDAWeatherLand(FName InId, FName InBiome, const FVector2D& InCenter, const FVector2D& InRadii)
		: Id(InId), Biome(InBiome), Center(InCenter), Radii(InRadii)
	{
	}

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Land")
	FName Id;

	/** An entry in Biomes. One that is not listed there uses the shared rules. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Land")
	FName Biome;

	/** World X and Y, cm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Land")
	FVector2D Center = FVector2D::ZeroVector;

	/** Half width along world X and Y, cm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Land")
	FVector2D Radii = FVector2D::ZeroVector;

	bool Contains(const FVector& Location) const;
};

/**
 * Project Settings > Game > DarkAge Weather: what weather does to players. When it rains or snows is DarkAge World
 * Environment. The server decides everything about players; clients read these for nameplates and glances only.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DarkAge Weather"))
class DALIVELIHOODS_API UDAWeatherEffectsSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UDAWeatherEffectsSettings();

	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	/** Off = weather is only something to look at. */
	UPROPERTY(Config, EditAnywhere, Category = "Weather")
	bool bEnabled = true;

	/** Real seconds between checks of each player's exposure. */
	UPROPERTY(Config, EditAnywhere, Category = "Weather", meta = (ClampMin = "0.1", ClampMax = "10.0", Units = "s", ConfigRestartRequired = true))
	float CheckSeconds = 1.f;

	/**
	 * The weather region everyone is in: the one the sky shows (the sky driver's WeatherRegion). A level that does not
	 * have it uses its first region.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Weather")
	FName WeatherRegion = TEXT("SunderedReach");

	/** The rules everywhere, before a biome changes them. */
	UPROPERTY(Config, EditAnywhere, Category = "Shared Rules", meta = (ShowOnlyInnerProperties))
	FDAWeatherEffectRules Rules;

	/** What is different in each biome. */
	UPROPERTY(Config, EditAnywhere, Category = "Biomes", meta = (TitleProperty = "Biome"))
	TArray<FDABiomeWeather> Biomes;

	/** Where each biome is. The first land that holds a spot wins, so list small ones before big ones. Same as Data/World/sundered_reach_lands.json. */
	UPROPERTY(Config, EditAnywhere, Category = "Biomes", meta = (TitleProperty = "Id"))
	TArray<FDAWeatherLand> Lands;

	/** Levels the lands belong to, by map name. Any other level uses DefaultBiome everywhere. */
	UPROPERTY(Config, EditAnywhere, Category = "Biomes")
	TArray<FName> LandLevels;

	/** The biome outside every land. */
	UPROPERTY(Config, EditAnywhere, Category = "Biomes")
	FName DefaultBiome = TEXT("heartland");

	/** The land at Location, or null. Does not check the level. */
	const FDAWeatherLand* FindLand(const FVector& Location) const;

	/** The rules in Biome: the shared ones, changed by its entry if it has one. */
	FDAWeatherEffectRules MakeRules(FName Biome) const;
};

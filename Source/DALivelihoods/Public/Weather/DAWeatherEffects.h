// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Weather/DAEnvironmentSenses.h"
#include "World/DAWeather.h"
#include "World/DAWorldTime.h"
#include "DAWeatherEffects.generated.h"

struct FDAPerishableLedger;

/** Air temperature (degrees C) for each season, before weather, night and region. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDASeasonTemperatures
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Temperature")
	float SpringC = 12.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Temperature")
	float SummerC = 22.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Temperature")
	float AutumnC = 9.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Temperature")
	float WinterC = -2.f;

	float Get(EDASeason Season) const;
};

/** A region that runs warmer or colder than the rest (uplands, marsh, coast). Names are the land IDs in Project Settings > DarkAge Weather. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDARegionTemperature
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Temperature")
	FName Region;

	/** Added to the season's temperature, degrees C. Negative for colder country. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Temperature")
	float OffsetC = 0.f;
};

/** How weather, night and region move the air temperature. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDATemperatureRules
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Temperature", meta = (ShowOnlyInnerProperties))
	FDASeasonTemperatures Seasons;

	/** Degrees added at full rain (FDAWeatherLook::Rain = 1). Negative = colder. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Temperature")
	float RainC = -3.f;

	/** Degrees added at full snow. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Temperature")
	float SnowC = -4.f;

	/** Degrees added in a full gale (wind 1). Calm clear weather has a little wind (0.1), worth a fraction of this. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Temperature")
	float WindC = -3.f;

	/** Degrees added in full darkness, scaled by how dark it is. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Temperature")
	float NightC = -5.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Temperature")
	TArray<FDARegionTemperature> Regions;

	float GetRegionOffset(FName InRegion) const;
};

/** Gear that keeps a player warm or dry. Match by item ID, by item tag, or both (either one matching counts). */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAClothingWeatherTrait
{
	GENERATED_BODY()

	/** An item ID (asset name), e.g. Item_Robe. None = match by tag only. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Clothing")
	FName ItemId;

	/** Any item whose ItemTags has this tag (or a child of it). Empty = match by ID only. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Clothing")
	FGameplayTag ItemTag;

	/** Degrees C the wearer feels warmer by. Several worn items add up (to MaxClothingWarmthC). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Clothing")
	float WarmthC = 0.f;

	/** 0..1: how much of the rain this keeps off. Several items combine (two 0.5 cloaks keep off 0.75). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Clothing", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Waterproofing = 0.f;

	bool Matches(FName InItemId, const FGameplayTagContainer& InItemTags) const;
};

/** A kind of crafting station that warms whoever stands near it (a hearth, a forge). */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAHeatStationRule
{
	GENERATED_BODY()

	/** A station with this tag (or a child of it) gives off heat. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Heat", meta = (Categories = "Station"))
	FGameplayTag StationTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Heat", meta = (ClampMin = "0.0", Units = "cm"))
	float Radius = 600.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Heat")
	float WarmthC = 12.f;
};

/** Chill and wetness on players. Rates are per real second (exposure is about the play session, not the world clock). */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAExposureRules
{
	GENERATED_BODY()

	/** Feels-like temperature at or above this never chills anyone. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chill")
	float ComfortC = 5.f;

	/** Degrees below ComfortC at which chill reaches its full value of 1. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chill", meta = (ClampMin = "1.0"))
	float ColdSpanC = 20.f;

	/** How fast chill creeps up towards what the cold calls for (1 = from nothing to full in one second). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chill", meta = (ClampMin = "0.0"))
	float ChillRisePerSecond = 1.f / 60.f;

	/** How fast chill wears off once warm enough. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chill", meta = (ClampMin = "0.0"))
	float ChillFallPerSecond = 1.f / 30.f;

	/** Chill wears off this many times faster next to a fire. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chill", meta = (ClampMin = "1.0"))
	float HeatChillFallScale = 3.f;

	/** Degrees colder a fully soaked player feels. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wetness")
	float WetChillC = 8.f;

	/** Wetness gained per second standing in full rain with no waterproofing (1 = soaked in a second). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wetness", meta = (ClampMin = "0.0"))
	float WetPerSecond = 1.f / 90.f;

	/** Snow wets this much compared with rain. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wetness", meta = (ClampMin = "0.0"))
	float SnowWetScale = 0.4f;

	/** Precipitation (rain + snow scaled) below this does not wet anyone; overcast drizzle-free skies stay dry. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wetness", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MinWettingPrecipitation = 0.05f;

	/** Wetness lost per second out of the rain, at 10 C. Warmer air dries faster. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wetness", meta = (ClampMin = "0.0"))
	float DryPerSecond = 1.f / 240.f;

	/** Extra drying per second next to a fire (also while it rains: under a roof by a hearth). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wetness", meta = (ClampMin = "0.0"))
	float HeatDryPerSecond = 1.f / 30.f;

	/** Most warmth worn gear can add together. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Warmth", meta = (ClampMin = "0.0"))
	float MaxClothingWarmthC = 14.f;

	/** Chill a hot meal drives out the moment it is eaten (1 = cures any cold). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Warmth", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float HotFoodChillCure = 1.f;

	/** Under a roof (or a thick tree) no rain or snow lands on a player. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shelter")
	bool bRoofShelters = true;

	/** How high above a player's head a roof still counts. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shelter", meta = (ClampMin = "0.0", Units = "cm", EditCondition = "bRoofShelters"))
	float RoofHeight = 2000.f;

	/** Degrees warmer a player feels while a hot meal is in them (Status.Weather.HotFood tag on their ability system). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Warmth")
	float HotFoodWarmthC = 6.f;

	/** Stamina regen lost at full chill (0.5 = half). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stamina", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ChillRegenPenalty = 0.5f;

	/** Stamina regen lost when fully soaked, on top of chill. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stamina", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float WetRegenPenalty = 0.2f;

	/** Stamina regen never drops below this share of normal, however cold and wet. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stamina", meta = (ClampMin = "0.05", ClampMax = "1.0"))
	float MinRegenMultiplier = 0.35f;

	/** Max stamina lost at full chill (0.3 = 100 becomes 70). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stamina", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ChillMaxStaminaPenalty = 0.3f;

	/** Max stamina never drops below this share of normal from cold. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stamina", meta = (ClampMin = "0.05", ClampMax = "1.0"))
	float MinMaxStaminaMultiplier = 0.5f;

	/** Clothing rules. Defaults: wool robe and fur-lined gear warm, Item.Trait.Warm and Item.Trait.Waterproof tags. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Warmth")
	TArray<FDAClothingWeatherTrait> Clothing;

	/** Stations that warm people nearby. Defaults: Station.Hearth and Station.Forge. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Warmth")
	TArray<FDAHeatStationRule> HeatStations;
};

/** How the air temperature speeds up or slows down food going off. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAWeatherSpoilRules
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spoilage")
	bool bEnabled = true;

	/** At this temperature food keeps exactly as long as its item says (SpoilsAfterWorldHours). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spoilage")
	float ReferenceC = 12.f;

	/** Every this many degrees above ReferenceC food spoils twice as fast (and half as fast below). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spoilage", meta = (ClampMin = "1.0"))
	float DoublingC = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spoilage", meta = (ClampMin = "0.0"))
	float MinRate = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spoilage", meta = (ClampMin = "1.0"))
	float MaxRate = 2.5f;

	/** At or below this the food is frozen and barely ages. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spoilage")
	float FreezeC = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spoilage", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FrozenRate = 0.15f;

	/**
	 * Preserved food (salted, smoked, dried) does not spoil faster in heat; it still keeps longer in the cold. So salt
	 * matters most in summer. Default: Item_SaltedMeat, plus anything tagged Item.Trait.Preserved.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spoilage")
	TArray<FName> PreservedItems;
};

/** How weather dulls sight and hearing and slows missiles. Inputs are the blended FDAWeatherLook values (0..1). */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAWeatherSenseRules
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Senses")
	bool bEnabled = true;

	/** Fog density below this changes nothing (overcast skies carry a trace of fog). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Senses|Sight", meta = (ClampMin = "0.0", ClampMax = "0.9"))
	float FogDeadZone = 0.1f;

	/** Sight lost in the thickest fog. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Senses|Sight", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FogSightPenalty = 0.65f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Senses|Sight", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SnowSightPenalty = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Senses|Sight", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float RainSightPenalty = 0.15f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Senses|Sight", meta = (ClampMin = "0.1", ClampMax = "1.0"))
	float MinSight = 0.3f;

	/** Hearing lost in the heaviest rain. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Senses|Hearing", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float RainHearingPenalty = 0.4f;

	/** Wind below this is just a breeze and changes nothing. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Senses|Hearing", meta = (ClampMin = "0.0", ClampMax = "0.9"))
	float WindDeadZone = 0.3f;

	/** Hearing lost in a full gale. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Senses|Hearing", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float WindHearingPenalty = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Senses|Hearing", meta = (ClampMin = "0.1", ClampMax = "1.0"))
	float MinHearing = 0.4f;

	/** How much of noticing someone is sight (the rest is hearing). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Senses", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float NoticeSightWeight = 0.7f;

	/** Missile speed lost in the heaviest rain (wet strings and fletching). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Senses|Missiles", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float RainProjectilePenalty = 0.15f;

	/** Missile speed lost in a full gale. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Senses|Missiles", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float WindProjectilePenalty = 0.1f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Senses|Missiles", meta = (ClampMin = "0.1", ClampMax = "1.0"))
	float MinProjectileSpeed = 0.6f;

	/** Degrees an arrow can stray in the heaviest rain, for a weapon with SpreadReferenceSpeed. Slower missiles stray more. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Senses|Missiles", meta = (ClampMin = "0.0", ClampMax = "15.0", Units = "deg"))
	float RainAimSpread = 1.5f;

	/** The same for a full gale. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Senses|Missiles", meta = (ClampMin = "0.0", ClampMax = "15.0", Units = "deg"))
	float WindAimSpread = 0.75f;

	/** The FDAWeaponStats::ProjectileSpeed the two spreads above are for (the starter bow's). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Senses|Missiles", meta = (ClampMin = "1.0", Units = "cm/s"))
	float SpreadReferenceSpeed = 4600.f;
};

/** Snow slowing players down. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAWeatherSnowRules
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snow")
	bool bEnabled = true;

	/** Snow weaker than this (FDAWeatherLook::Snow) slows nobody. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snow", meta = (ClampMin = "0.0", ClampMax = "0.9"))
	float DeadZone = 0.1f;

	/** Move speed lost in the heaviest snow. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snow", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SpeedPenalty = 0.25f;

	/** Move speed never drops below this share of normal. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snow", meta = (ClampMin = "0.1", ClampMax = "1.0"))
	float MinSpeed = 0.6f;
};

/** Everything that makes weather and seasons matter in play. Tuning only; the rules are FDAWeatherEffects. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAWeatherEffectRules
{
	GENERATED_BODY()

	FDAWeatherEffectRules();

	/** Turns chill and wetness on players on or off. Spoilage and senses have their own switches. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather Effects")
	bool bExposureEnabled = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather Effects")
	FDATemperatureRules Temperature;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather Effects")
	FDAExposureRules Exposure;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather Effects")
	FDAWeatherSpoilRules Spoilage;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather Effects")
	FDAWeatherSenseRules Senses;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather Effects")
	FDAWeatherSnowRules Snow;
};

/** How weather bites in one kind of country. The scales multiply the penalties of the shared rules: 1 = the same, 0 = none. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDABiomeWeather
{
	GENERATED_BODY()

	FDABiomeWeather() = default;
	FDABiomeWeather(FName InBiome, float InTemperatureC, float InWetting = 1.f, float InAim = 1.f, float InSnowSlow = 1.f, float InSenses = 1.f)
		: Biome(InBiome), TemperatureC(InTemperatureC), Wetting(InWetting), Aim(InAim), SnowSlow(InSnowSlow), Senses(InSenses)
	{
	}

	/** Matches the Biome of a land. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Biome")
	FName Biome;

	/** Replaces every shared rule in this biome with OwnRules. The numbers below still apply on top. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Biome")
	bool bUseOwnRules = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Biome", meta = (EditCondition = "bUseOwnRules"))
	FDAWeatherEffectRules OwnRules;

	/** Degrees C added to the air. Negative = colder country. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Biome")
	float TemperatureC = 0.f;

	/** How fast chill sets in. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Biome", meta = (ClampMin = "0.0"))
	float ChillRate = 1.f;

	/** How fast rain and snow soak people. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Biome", meta = (ClampMin = "0.0"))
	float Wetting = 1.f;

	/** Stamina regen lost to cold and wet. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Biome", meta = (ClampMin = "0.0"))
	float StaminaRegen = 1.f;

	/** Max stamina lost to cold. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Biome", meta = (ClampMin = "0.0"))
	float MaxStamina = 1.f;

	/** Missile speed lost and aim spread gained in rain and wind. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Biome", meta = (ClampMin = "0.0"))
	float Aim = 1.f;

	/** Move speed lost in snow. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Biome", meta = (ClampMin = "0.0"))
	float SnowSlow = 1.f;

	/** Sight and hearing lost in fog, rain, snow and wind. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Biome", meta = (ClampMin = "0.0"))
	float Senses = 1.f;

	/** The rules to use in this biome, given the shared ones. */
	FDAWeatherEffectRules Apply(const FDAWeatherEffectRules& Shared) const;
};

/** What weather does to one player's body right now. Multipliers, 1 = no change. */
struct DALIVELIHOODS_API FDAWeatherModifiers
{
	float StaminaRegen = 1.f;
	float MaxStamina = 1.f;
	float MoveSpeed = 1.f;

	bool IsNeutral() const { return *this == FDAWeatherModifiers(); }
	bool operator==(const FDAWeatherModifiers& Other) const = default;
};

/** One player's chill and wetness, both 0..1. Not saved: a fresh login starts warm and dry. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAWeatherExposure
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Weather Effects")
	float Wetness = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Weather Effects")
	float Chill = 0.f;
};

/** What one exposure step needs to know about where the player is and what they wear. */
struct DALIVELIHOODS_API FDAExposureInput
{
	float AirC = 15.f;
	/** Rain plus snow scaled by SnowWetScale, 0..1-ish. Use FDAWeatherEffects::Precipitation. */
	float Precipitation = 0.f;
	float ClothingWarmthC = 0.f;
	float Waterproofing = 0.f;
	/** Warmth from the best fire in reach, 0 if none. */
	float HeatWarmthC = 0.f;
	bool bHotFood = false;
};

/** The rules as plain functions: deterministic, no world, shared by the server subsystem and the tests. */
struct DALIVELIHOODS_API FDAWeatherEffects
{
	/** Air temperature from season, the blended weather look, daylight (0 night..1 day) and region. */
	static float AirTemperature(const FDATemperatureRules& Rules, EDASeason Season, const FDAWeatherLook& Look, float Daylight, FName InRegion);

	/** Rain plus snow (scaled), the amount that wets someone standing out in it. */
	static float Precipitation(const FDAExposureRules& Rules, const FDAWeatherLook& Look);

	/** How warm the player feels, degrees C. */
	static float FeelsLike(const FDAExposureRules& Rules, const FDAWeatherExposure& State, const FDAExposureInput& Input);

	/** The chill (0..1) the current conditions call for; chill moves towards it over time. */
	static float TargetChill(const FDAExposureRules& Rules, float FeelsLikeC);

	/** Moves wetness and chill on by DeltaSeconds (real seconds). */
	static void StepExposure(const FDAExposureRules& Rules, FDAWeatherExposure& State, const FDAExposureInput& Input, float DeltaSeconds);

	/** Multiplier for stamina regen. Exactly 1 when warm and dry. */
	static float StaminaRegenMultiplier(const FDAExposureRules& Rules, const FDAWeatherExposure& State);

	/** Multiplier for max stamina. Exactly 1 when warm. */
	static float MaxStaminaMultiplier(const FDAExposureRules& Rules, const FDAWeatherExposure& State);

	/** Multiplier for move speed in this much falling snow (FDAWeatherLook::Snow; pass 0 under a roof). */
	static float SnowMoveSpeed(const FDAWeatherSnowRules& Rules, float Snow);

	/** All three, rounded to steps of 0.05 so a slow chill does not send clients a new number every second. */
	static FDAWeatherModifiers Modifiers(const FDAWeatherEffectRules& Rules, const FDAWeatherExposure& State, float Snow);

	/** Worn items' total warmth (capped) and combined waterproofing (0..1). */
	static void ClothingTotals(const FDAExposureRules& Rules, const TArray<TPair<FName, FGameplayTagContainer>>& WornItems,
		float& OutWarmthC, float& OutWaterproofing);

	/** How many times faster than normal food ages at AirC. Exactly 1 when disabled. */
	static float SpoilRate(const FDAWeatherSpoilRules& Rules, float AirC);

	/** The rate for a preserved item: heat never speeds it up past normal. */
	static float PreservedSpoilRate(float Rate) { return FMath::Min(Rate, 1.f); }

	/**
	 * Ages a ledger's batches as if ElapsedHours had passed at RateForItem(ItemId) times normal speed, by moving each
	 * batch's AcquiredWorldHours. The ledger and its save format stay the same: the existing spoil pass then just
	 * compares ages. A batch is never moved later than NowHours.
	 */
	static void AgeLedger(FDAPerishableLedger& Ledger, double ElapsedHours, double NowHours, TFunctionRef<float(FName)> RateForItem);

	/** Senses from the blended weather look. All exactly 1 in clear, calm weather or when disabled. */
	static FDAEnvironmentSenses Senses(const FDAWeatherSenseRules& Rules, const FDAWeatherLook& Look);
};

// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Weather/DAWeatherEffects.h"
#include "Crafting/DACraftingTags.h"
#include "Perishables/DAPerishables.h"
#include "Weather/DAWeatherEffectsTags.h"

namespace DAWeatherEffectsPrivate
{
	/** 0 below DeadZone, rising to 1 at Value = 1. */
	float AboveDeadZone(float Value, float DeadZone)
	{
		const float Zone = FMath::Clamp(DeadZone, 0.f, 0.95f);
		return FMath::Clamp((Value - Zone) / (1.f - Zone), 0.f, 1.f);
	}

	float Clamp01(float Value)
	{
		return FMath::IsFinite(Value) ? FMath::Clamp(Value, 0.f, 1.f) : 0.f;
	}

	FDAClothingWeatherTrait MakeClothing(const TCHAR* ItemId, float WarmthC, float Waterproofing)
	{
		FDAClothingWeatherTrait Trait;
		Trait.ItemId = FName(ItemId);
		Trait.WarmthC = WarmthC;
		Trait.Waterproofing = Waterproofing;
		return Trait;
	}

	FDAClothingWeatherTrait MakeTaggedClothing(const FGameplayTag& Tag, float WarmthC, float Waterproofing)
	{
		FDAClothingWeatherTrait Trait;
		Trait.ItemTag = Tag;
		Trait.WarmthC = WarmthC;
		Trait.Waterproofing = Waterproofing;
		return Trait;
	}

	FDAHeatStationRule MakeHeatStation(const FGameplayTag& Tag, float Radius, float WarmthC)
	{
		FDAHeatStationRule Rule;
		Rule.StationTag = Tag;
		Rule.Radius = Radius;
		Rule.WarmthC = WarmthC;
		return Rule;
	}
}

float FDASeasonTemperatures::Get(EDASeason Season) const
{
	switch (Season)
	{
	case EDASeason::Spring: return SpringC;
	case EDASeason::Summer: return SummerC;
	case EDASeason::Autumn: return AutumnC;
	case EDASeason::Winter: return WinterC;
	}
	return SpringC;
}

float FDATemperatureRules::GetRegionOffset(FName InRegion) const
{
	if (InRegion.IsNone())
	{
		return 0.f;
	}
	const FDARegionTemperature* Found = Regions.FindByPredicate([InRegion](const FDARegionTemperature& Entry) { return Entry.Region == InRegion; });
	return Found ? Found->OffsetC : 0.f;
}

bool FDAClothingWeatherTrait::Matches(FName InItemId, const FGameplayTagContainer& InItemTags) const
{
	if (InItemId.IsNone())
	{
		return false;
	}
	if (!ItemId.IsNone() && ItemId == InItemId)
	{
		return true;
	}
	return ItemTag.IsValid() && InItemTags.HasTag(ItemTag);
}

FDAWeatherEffectRules::FDAWeatherEffectRules()
{
	using namespace DAWeatherEffectsPrivate;

	// Starter clothing from the code presets and the imported item table. Anything else can be tagged
	// Item.Trait.Warm / Item.Trait.Waterproof in its item data instead of being listed here.
	Exposure.Clothing.Add(MakeTaggedClothing(DAWeatherEffectsTags::Item_Trait_Warm, 6.f, 0.f));
	Exposure.Clothing.Add(MakeTaggedClothing(DAWeatherEffectsTags::Item_Trait_Waterproof, 0.f, 0.6f));
	Exposure.Clothing.Add(MakeClothing(TEXT("Item_Robe"), 5.f, 0.f));
	Exposure.Clothing.Add(MakeClothing(TEXT("Item_LeatherJerkin"), 2.f, 0.2f));
	Exposure.Clothing.Add(MakeClothing(TEXT("Item_FurLinedFeltCoat"), 9.f, 0.1f));
	Exposure.Clothing.Add(MakeClothing(TEXT("Item_QuiltedWoolPaddedCoat"), 6.f, 0.f));
	Exposure.Clothing.Add(MakeClothing(TEXT("Item_UndyedGreyWoolCloak"), 5.f, 0.2f));
	Exposure.Clothing.Add(MakeClothing(TEXT("Item_DyedMadderRedWoolCloak"), 5.f, 0.2f));
	Exposure.Clothing.Add(MakeClothing(TEXT("Item_BeeswaxedWoolCloak"), 5.f, 0.6f));

	Exposure.HeatStations.Add(MakeHeatStation(DACraftingTags::Station_Hearth, 600.f, 12.f));
	Exposure.HeatStations.Add(MakeHeatStation(DACraftingTags::Station_Forge, 500.f, 10.f));

	static const TCHAR* const PreservedDefaults[] = {
		TEXT("Item_SaltedMeat"), TEXT("Item_SmokedFish"), TEXT("Item_CaskOfSaltedHerring"),
		TEXT("Item_NorthernDriedFishBundle"), TEXT("Item_NorthernSmokedHam"),
		TEXT("Item_RiverPortDriedFishBundle"), TEXT("Item_RiverPortSmokedHam"),
		TEXT("Item_HighlandDriedFishBundle"), TEXT("Item_HighlandSmokedHam"),
		TEXT("Item_LowlandDriedFishBundle"), TEXT("Item_LowlandSmokedHam"),
		TEXT("Item_CoastalDriedFishBundle"), TEXT("Item_CoastalSmokedHam"),
		TEXT("Item_InlandDriedFishBundle"), TEXT("Item_InlandSmokedHam"),
		TEXT("Item_BorderDriedFishBundle"), TEXT("Item_BorderSmokedHam"),
		TEXT("Item_IslandDriedFishBundle"), TEXT("Item_IslandSmokedHam"),
	};
	for (const TCHAR* Id : PreservedDefaults)
	{
		Spoilage.PreservedItems.Add(FName(Id));
	}
}

FDAWeatherEffectRules FDABiomeWeather::Apply(const FDAWeatherEffectRules& Shared) const
{
	FDAWeatherEffectRules Out = bUseOwnRules ? OwnRules : Shared;
	const auto ScaleLoss = [](float& Penalty, float Scale) { Penalty = DAWeatherEffectsPrivate::Clamp01(Penalty * FMath::Max(0.f, Scale)); };

	Out.Temperature.Seasons.SpringC += TemperatureC;
	Out.Temperature.Seasons.SummerC += TemperatureC;
	Out.Temperature.Seasons.AutumnC += TemperatureC;
	Out.Temperature.Seasons.WinterC += TemperatureC;

	Out.Exposure.ChillRisePerSecond *= FMath::Max(0.f, ChillRate);
	Out.Exposure.WetPerSecond *= FMath::Max(0.f, Wetting);
	ScaleLoss(Out.Exposure.ChillRegenPenalty, StaminaRegen);
	ScaleLoss(Out.Exposure.WetRegenPenalty, StaminaRegen);
	ScaleLoss(Out.Exposure.ChillMaxStaminaPenalty, MaxStamina);

	ScaleLoss(Out.Senses.RainProjectilePenalty, Aim);
	ScaleLoss(Out.Senses.WindProjectilePenalty, Aim);
	Out.Senses.RainAimSpread *= FMath::Max(0.f, Aim);
	Out.Senses.WindAimSpread *= FMath::Max(0.f, Aim);
	ScaleLoss(Out.Senses.FogSightPenalty, Senses);
	ScaleLoss(Out.Senses.SnowSightPenalty, Senses);
	ScaleLoss(Out.Senses.RainSightPenalty, Senses);
	ScaleLoss(Out.Senses.RainHearingPenalty, Senses);
	ScaleLoss(Out.Senses.WindHearingPenalty, Senses);

	ScaleLoss(Out.Snow.SpeedPenalty, SnowSlow);
	return Out;
}

float FDAWeatherEffects::AirTemperature(const FDATemperatureRules& Rules, EDASeason Season, const FDAWeatherLook& Look, float Daylight, FName InRegion)
{
	using namespace DAWeatherEffectsPrivate;
	const float Darkness = 1.f - Clamp01(Daylight);
	return Rules.Seasons.Get(Season)
		+ Clamp01(Look.Rain) * Rules.RainC
		+ Clamp01(Look.Snow) * Rules.SnowC
		+ Clamp01(Look.Wind) * Rules.WindC
		+ Darkness * Rules.NightC
		+ Rules.GetRegionOffset(InRegion);
}

float FDAWeatherEffects::Precipitation(const FDAExposureRules& Rules, const FDAWeatherLook& Look)
{
	using namespace DAWeatherEffectsPrivate;
	return Clamp01(Clamp01(Look.Rain) + Clamp01(Look.Snow) * FMath::Max(0.f, Rules.SnowWetScale));
}

float FDAWeatherEffects::FeelsLike(const FDAExposureRules& Rules, const FDAWeatherExposure& State, const FDAExposureInput& Input)
{
	using namespace DAWeatherEffectsPrivate;
	return Input.AirC
		- Clamp01(State.Wetness) * Rules.WetChillC
		+ FMath::Max(0.f, Input.ClothingWarmthC)
		+ FMath::Max(0.f, Input.HeatWarmthC)
		+ (Input.bHotFood ? Rules.HotFoodWarmthC : 0.f);
}

float FDAWeatherEffects::TargetChill(const FDAExposureRules& Rules, float FeelsLikeC)
{
	using namespace DAWeatherEffectsPrivate;
	const float Span = FMath::Max(1.f, Rules.ColdSpanC);
	return Clamp01((Rules.ComfortC - FeelsLikeC) / Span);
}

void FDAWeatherEffects::StepExposure(const FDAExposureRules& Rules, FDAWeatherExposure& State, const FDAExposureInput& Input, float DeltaSeconds)
{
	using namespace DAWeatherEffectsPrivate;
	const float Delta = FMath::IsFinite(DeltaSeconds) ? FMath::Max(0.f, DeltaSeconds) : 0.f;
	const bool bNearHeat = Input.HeatWarmthC > 0.f;

	// Wetness: rain soaks through whatever the clothing doesn't keep off; out of it (or by a fire) people dry.
	const float Precip = Clamp01(Input.Precipitation);
	const float Gain = Precip >= Rules.MinWettingPrecipitation ? Precip * (1.f - Clamp01(Input.Waterproofing)) * FMath::Max(0.f, Rules.WetPerSecond) : 0.f;
	if (Gain > 0.f && !bNearHeat)
	{
		State.Wetness = Clamp01(State.Wetness + Gain * Delta);
	}
	else
	{
		// Warm air dries faster: twice as fast at 20 C as at 10 C, never slower than a quarter speed in the cold.
		const float AirScale = FMath::Max(0.25f, 1.f + (Input.AirC - 10.f) / 10.f);
		const float Dry = (Gain > 0.f ? 0.f : FMath::Max(0.f, Rules.DryPerSecond) * AirScale) + (bNearHeat ? FMath::Max(0.f, Rules.HeatDryPerSecond) : 0.f);
		State.Wetness = Clamp01(State.Wetness - Dry * Delta);
	}

	// Chill drifts towards what the conditions call for.
	const float Target = TargetChill(Rules, FeelsLike(Rules, State, Input));
	if (State.Chill < Target)
	{
		State.Chill = FMath::Min(Target, State.Chill + FMath::Max(0.f, Rules.ChillRisePerSecond) * Delta);
	}
	else if (State.Chill > Target)
	{
		const float FallScale = bNearHeat ? FMath::Max(1.f, Rules.HeatChillFallScale) : 1.f;
		State.Chill = FMath::Max(Target, State.Chill - FMath::Max(0.f, Rules.ChillFallPerSecond) * FallScale * Delta);
	}
	State.Chill = Clamp01(State.Chill);
}

float FDAWeatherEffects::StaminaRegenMultiplier(const FDAExposureRules& Rules, const FDAWeatherExposure& State)
{
	using namespace DAWeatherEffectsPrivate;
	const float Loss = Clamp01(State.Chill) * Clamp01(Rules.ChillRegenPenalty) + Clamp01(State.Wetness) * Clamp01(Rules.WetRegenPenalty);
	if (Loss <= 0.f)
	{
		return 1.f;
	}
	const float Floor = FMath::Clamp(Rules.MinRegenMultiplier, 0.05f, 1.f);
	return FMath::Clamp(1.f - Loss, Floor, 1.f);
}

float FDAWeatherEffects::MaxStaminaMultiplier(const FDAExposureRules& Rules, const FDAWeatherExposure& State)
{
	using namespace DAWeatherEffectsPrivate;
	const float Loss = Clamp01(State.Chill) * Clamp01(Rules.ChillMaxStaminaPenalty);
	return Loss > 0.f ? FMath::Max(1.f - Loss, FMath::Clamp(Rules.MinMaxStaminaMultiplier, 0.05f, 1.f)) : 1.f;
}

float FDAWeatherEffects::SnowMoveSpeed(const FDAWeatherSnowRules& Rules, float Snow)
{
	using namespace DAWeatherEffectsPrivate;
	const float Loss = Rules.bEnabled ? AboveDeadZone(Clamp01(Snow), Rules.DeadZone) * Clamp01(Rules.SpeedPenalty) : 0.f;
	return Loss > 0.f ? FMath::Max(1.f - Loss, FMath::Clamp(Rules.MinSpeed, 0.1f, 1.f)) : 1.f;
}

FDAWeatherModifiers FDAWeatherEffects::Modifiers(const FDAWeatherEffectRules& Rules, const FDAWeatherExposure& State, float Snow)
{
	// Whole twentieths, so equal steps compare equal. A floor of 0.05 keeps every multiplier above zero.
	const auto Step = [](float Value) { return static_cast<float>(FMath::Max(1, FMath::RoundToInt(Value * 20.f))) / 20.f; };
	FDAWeatherModifiers Out;
	if (Rules.bExposureEnabled)
	{
		Out.StaminaRegen = Step(StaminaRegenMultiplier(Rules.Exposure, State));
		Out.MaxStamina = Step(MaxStaminaMultiplier(Rules.Exposure, State));
	}
	Out.MoveSpeed = Step(SnowMoveSpeed(Rules.Snow, Snow));
	return Out;
}

void FDAWeatherEffects::ClothingTotals(const FDAExposureRules& Rules, const TArray<TPair<FName, FGameplayTagContainer>>& WornItems,
	float& OutWarmthC, float& OutWaterproofing)
{
	using namespace DAWeatherEffectsPrivate;
	float Warmth = 0.f;
	float Wet = 1.f; // Share of rain that gets through.
	for (const TPair<FName, FGameplayTagContainer>& Worn : WornItems)
	{
		// Each item counts once, by the first rule that matches it (ID rules are listed after the tag rules, so an
		// item listed by ID and tagged too should be given only one of the two).
		for (const FDAClothingWeatherTrait& Trait : Rules.Clothing)
		{
			if (Trait.Matches(Worn.Key, Worn.Value))
			{
				Warmth += FMath::Max(0.f, Trait.WarmthC);
				Wet *= 1.f - Clamp01(Trait.Waterproofing);
				break;
			}
		}
	}
	OutWarmthC = FMath::Min(Warmth, FMath::Max(0.f, Rules.MaxClothingWarmthC));
	OutWaterproofing = Clamp01(1.f - Wet);
}

float FDAWeatherEffects::SpoilRate(const FDAWeatherSpoilRules& Rules, float AirC)
{
	if (!Rules.bEnabled || !FMath::IsFinite(AirC))
	{
		return 1.f;
	}
	if (AirC <= Rules.FreezeC)
	{
		return FMath::Clamp(Rules.FrozenRate, 0.f, 1.f);
	}
	const float Doubling = FMath::Max(1.f, Rules.DoublingC);
	const float Rate = FMath::Pow(2.f, (AirC - Rules.ReferenceC) / Doubling);
	const float Low = FMath::Max(0.f, Rules.MinRate);
	const float High = FMath::Max(Low, FMath::Max(1.f, Rules.MaxRate));
	return FMath::Clamp(Rate, Low, High);
}

void FDAWeatherEffects::AgeLedger(FDAPerishableLedger& Ledger, double ElapsedHours, double NowHours, TFunctionRef<float(FName)> RateForItem)
{
	if (!(ElapsedHours > 0.0) || !FMath::IsFinite(ElapsedHours))
	{
		return;
	}
	for (FDAPerishableBatch& Batch : Ledger.Batches)
	{
		const float Rate = RateForItem(Batch.ItemId);
		if (!FMath::IsFinite(Rate) || FMath::IsNearlyEqual(Rate, 1.f))
		{
			continue;
		}
		// Age is NowHours - AcquiredWorldHours, and the clock already added ElapsedHours to it. Moving the stamp by
		// (1 - Rate) * ElapsedHours leaves the age grown by Rate * ElapsedHours instead.
		const double Shift = (1.0 - FMath::Max(0.0, static_cast<double>(Rate))) * ElapsedHours;
		Batch.AcquiredWorldHours = FMath::Min(Batch.AcquiredWorldHours + Shift, NowHours);
	}
}

FDAEnvironmentSenses FDAWeatherEffects::Senses(const FDAWeatherSenseRules& Rules, const FDAWeatherLook& Look)
{
	using namespace DAWeatherEffectsPrivate;
	FDAEnvironmentSenses Out;
	if (!Rules.bEnabled)
	{
		return Out;
	}
	const float Fog = AboveDeadZone(Clamp01(Look.FogDensity), Rules.FogDeadZone);
	const float Gale = AboveDeadZone(Clamp01(Look.Wind), Rules.WindDeadZone);
	const float Rain = Clamp01(Look.Rain);
	const float Snow = Clamp01(Look.Snow);

	const float SightLoss = Fog * Rules.FogSightPenalty + Snow * Rules.SnowSightPenalty + Rain * Rules.RainSightPenalty;
	const float HearingLoss = Rain * Rules.RainHearingPenalty + Gale * Rules.WindHearingPenalty;
	const float MissileLoss = Rain * Rules.RainProjectilePenalty + Gale * Rules.WindProjectilePenalty;

	Out.Sight = SightLoss > 0.f ? FMath::Clamp(1.f - SightLoss, FMath::Clamp(Rules.MinSight, 0.1f, 1.f), 1.f) : 1.f;
	Out.Hearing = HearingLoss > 0.f ? FMath::Clamp(1.f - HearingLoss, FMath::Clamp(Rules.MinHearing, 0.1f, 1.f), 1.f) : 1.f;
	Out.ProjectileSpeed = MissileLoss > 0.f ? FMath::Clamp(1.f - MissileLoss, FMath::Clamp(Rules.MinProjectileSpeed, 0.1f, 1.f), 1.f) : 1.f;
	Out.AimSpreadDegrees = FMath::Max(0.f, Rain * Rules.RainAimSpread + Gale * Rules.WindAimSpread);
	Out.SpreadReferenceSpeed = FMath::Max(1.f, Rules.SpreadReferenceSpeed);
	const float SightWeight = Clamp01(Rules.NoticeSightWeight);
	Out.Notice = (Out.Sight < 1.f || Out.Hearing < 1.f) ? SightWeight * Out.Sight + (1.f - SightWeight) * Out.Hearing : 1.f;
	return Out;
}

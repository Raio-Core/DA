// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Crafting/DAQualityEffects.h"
#include "Crafting/DACraftingSettings.h"
#include "Items/DAItemProvenance.h"

namespace DAQualityEffectsPrivate
{
	/** Prices are floats times ints: 10 x 1.1 must not round up to 12 over a rounding error. */
	constexpr double RoundingSlack = 1.e-4;

	/** Well past any price or durability in the game, and exact as a double. */
	constexpr double Highest = 1.e15;

	int64 AtLeastOne(double Value)
	{
		return static_cast<int64>(FMath::Clamp(Value, 1.0, Highest));
	}
}

float FDAQualityCurve::For(EDACraftQualityTier Tier) const
{
	float Value = 1.f;
	switch (Tier)
	{
	case EDACraftQualityTier::Crude: Value = Crude; break;
	case EDACraftQualityTier::Standard: Value = Standard; break;
	case EDACraftQualityTier::Fine: Value = Fine; break;
	case EDACraftQualityTier::Masterwork: Value = Masterwork; break;
	}
	return FMath::IsFinite(Value) ? FMath::Clamp(Value, MinMultiplier, MaxMultiplier) : 1.f;
}

const FDAQualityEffects& FDAQualityEffects::Get()
{
	return UDACraftingSettings::Get().ResolveQualityEffects();
}

float FDAQualityEffects::Multiplier(const FDAQualityCurve& Curve, const FDAItemProvenance& Mark) const
{
	return bEnabled && Mark.IsSet() && Mark.bRated ? Curve.For(Mark.Quality) : 1.f;
}

int32 FDAQualityEffects::MaxDurability(int32 BaseDurability, const FDAItemProvenance& Mark) const
{
	if (BaseDurability <= 0)
	{
		return 0;
	}
	const int64 Scaled = DAQualityEffectsPrivate::AtLeastOne(FMath::RoundToDouble(static_cast<double>(BaseDurability) * Multiplier(Durability, Mark)));
	return static_cast<int32>(FMath::Min<int64>(Scaled, MAX_int32));
}

int64 FDAQualityEffects::PriceToPay(int64 BasePrice, const FDAItemProvenance& Mark) const
{
	if (BasePrice <= 0)
	{
		return 0;
	}
	return DAQualityEffectsPrivate::AtLeastOne(FMath::FloorToDouble(static_cast<double>(BasePrice) * Multiplier(Price, Mark) + DAQualityEffectsPrivate::RoundingSlack));
}

int64 FDAQualityEffects::PriceToAsk(int64 BasePrice, const FDAItemProvenance& Mark) const
{
	if (BasePrice <= 0)
	{
		return 0;
	}
	return DAQualityEffectsPrivate::AtLeastOne(FMath::CeilToDouble(static_cast<double>(BasePrice) * Multiplier(Price, Mark) - DAQualityEffectsPrivate::RoundingSlack));
}

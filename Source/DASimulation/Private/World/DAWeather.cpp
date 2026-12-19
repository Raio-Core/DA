// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "World/DAWeather.h"
#include "DASimRandom.h"
#include "Misc/Crc.h"

namespace DAWeatherPrivate
{
	FDAWeatherLook MakeLook(float Cloud, float Rain, float Snow, float Fog, float Wind, float Lightning, float Sunlight)
	{
		FDAWeatherLook Look;
		Look.CloudCover = Cloud;
		Look.Rain = Rain;
		Look.Snow = Snow;
		Look.FogDensity = Fog;
		Look.Wind = Wind;
		Look.Lightning = Lightning;
		Look.Sunlight = Sunlight;
		return Look;
	}

	FDAWeatherLook LookFor(EDAWeatherState State, const TMap<EDAWeatherState, FDAWeatherLook>* Overrides)
	{
		if (Overrides)
		{
			if (const FDAWeatherLook* Found = Overrides->Find(State))
			{
				return *Found;
			}
		}
		return FDAWeatherLook::Default(State);
	}

	/** A state's look scaled by its intensity: 0 is clear sky, 1 is the full state. */
	FDAWeatherLook IntensityLook(const FDAWeatherSegment& Segment, const TMap<EDAWeatherState, FDAWeatherLook>* Overrides)
	{
		return FDAWeatherLook::Lerp(LookFor(EDAWeatherState::Clear, Overrides), LookFor(Segment.State, Overrides), Segment.Intensity);
	}

	constexpr uint64 WeatherSalt = 0x57454154ull; // 'WEAT'
}

// ---- FDAWeatherLook ----

FDAWeatherLook FDAWeatherLook::Default(EDAWeatherState State)
{
	using namespace DAWeatherPrivate;
	//                          cloud  rain  snow  fog   wind  lightning sun
	switch (State)
	{
	case EDAWeatherState::Clear:    return MakeLook(0.10f, 0.0f, 0.0f, 0.00f, 0.10f, 0.0f, 1.00f);
	case EDAWeatherState::Overcast: return MakeLook(0.85f, 0.0f, 0.0f, 0.05f, 0.25f, 0.0f, 0.45f);
	case EDAWeatherState::Rain:     return MakeLook(0.90f, 0.6f, 0.0f, 0.15f, 0.35f, 0.0f, 0.30f);
	case EDAWeatherState::Storm:    return MakeLook(1.00f, 1.0f, 0.0f, 0.20f, 0.90f, 0.8f, 0.15f);
	case EDAWeatherState::Fog:      return MakeLook(0.50f, 0.0f, 0.0f, 0.85f, 0.05f, 0.0f, 0.50f);
	case EDAWeatherState::Snow:     return MakeLook(0.85f, 0.0f, 0.7f, 0.25f, 0.30f, 0.0f, 0.40f);
	}
	return FDAWeatherLook();
}

FDAWeatherLook FDAWeatherLook::Lerp(const FDAWeatherLook& A, const FDAWeatherLook& B, float T)
{
	const float Alpha = FMath::Clamp(T, 0.f, 1.f);
	FDAWeatherLook Out;
	Out.CloudCover = FMath::Lerp(A.CloudCover, B.CloudCover, Alpha);
	Out.Rain = FMath::Lerp(A.Rain, B.Rain, Alpha);
	Out.Snow = FMath::Lerp(A.Snow, B.Snow, Alpha);
	Out.FogDensity = FMath::Lerp(A.FogDensity, B.FogDensity, Alpha);
	Out.Wind = FMath::Lerp(A.Wind, B.Wind, Alpha);
	Out.Lightning = FMath::Lerp(A.Lightning, B.Lightning, Alpha);
	Out.Sunlight = FMath::Lerp(A.Sunlight, B.Sunlight, Alpha);
	return Out;
}

// ---- Season scale and climate ----

float FDASeasonScale::Get(EDASeason Season) const
{
	switch (Season)
	{
	case EDASeason::Spring: return FMath::Max(0.f, Spring);
	case EDASeason::Summer: return FMath::Max(0.f, Summer);
	case EDASeason::Autumn: return FMath::Max(0.f, Autumn);
	case EDASeason::Winter: return FMath::Max(0.f, Winter);
	}
	return 1.f;
}

float FDAClimate::GetWeight(EDAWeatherState State) const
{
	switch (State)
	{
	case EDAWeatherState::Clear:    return FMath::Max(0.f, Clear);
	case EDAWeatherState::Overcast: return FMath::Max(0.f, Overcast);
	case EDAWeatherState::Rain:     return FMath::Max(0.f, Rain);
	case EDAWeatherState::Storm:    return FMath::Max(0.f, Storm);
	case EDAWeatherState::Fog:      return FMath::Max(0.f, Fog);
	case EDAWeatherState::Snow:     return FMath::Max(0.f, Snow);
	}
	return 0.f;
}

// ---- FDAWeatherTimeline ----

FDAWeatherSegment FDAWeatherTimeline::Roll(const FDAWeatherRules& Rules, const FDAClimate& Climate, const FDAWorldTimeRules& TimeRules,
	FName Region, int32 Index, double StartSeconds, const EDAWeatherState* Previous) const
{
	using namespace DAWeatherPrivate;

	// FName indices change between runs, so the region is mixed in by the CRC of its text.
	const uint32 RegionHash = FCrc::StrCrc32(*Region.ToString().ToLower());
	FDASimRandom Random(FDASimRandom::Seed(static_cast<uint64>(static_cast<uint32>(Rules.Seed)), RegionHash, static_cast<uint64>(Index), WeatherSalt));

	const EDASeason Season = FDAWorldTime::SeasonAt(TimeRules, StartSeconds);

	float Weights[DANumWeatherStates];
	float Total = 0.f;
	for (int32 StateIndex = 0; StateIndex < DANumWeatherStates; ++StateIndex)
	{
		const EDAWeatherState State = static_cast<EDAWeatherState>(StateIndex);
		float Weight = Climate.GetWeight(State);
		switch (State)
		{
		case EDAWeatherState::Rain:  Weight *= Rules.RainBySeason.Get(Season); break;
		case EDAWeatherState::Storm: Weight *= Rules.StormBySeason.Get(Season); break;
		case EDAWeatherState::Fog:   Weight *= Rules.FogBySeason.Get(Season); break;
		case EDAWeatherState::Snow:  Weight *= Rules.SnowBySeason.Get(Season); break;
		default: break;
		}
		if (Previous && *Previous == State)
		{
			Weight *= FMath::Max(0.f, Rules.RepeatWeightScale);
		}
		Weights[StateIndex] = Weight;
		Total += Weight;
	}

	FDAWeatherSegment Segment;
	Segment.StartSeconds = StartSeconds;

	// Draw order is fixed (state, length, strength) so a change to one never shifts the others between versions.
	const double StatePick = Random.Unit() * Total;
	const double Length = Random.Range(Rules.MinSegmentSeconds(), Rules.MaxSegmentSeconds());
	const double Strength = Random.Range(FMath::Clamp<double>(Rules.MinIntensity, 0.0, 1.0), 1.0);

	Segment.State = EDAWeatherState::Clear;
	if (Total > 0.f)
	{
		double Running = 0.0;
		for (int32 StateIndex = 0; StateIndex < DANumWeatherStates; ++StateIndex)
		{
			Running += Weights[StateIndex];
			if (StatePick < Running)
			{
				Segment.State = static_cast<EDAWeatherState>(StateIndex);
				break;
			}
		}
	}
	Segment.DurationSeconds = Length;
	Segment.Intensity = static_cast<float>(Strength);
	return Segment;
}

void FDAWeatherTimeline::Reset(const FDAWeatherRules& Rules, const FDAClimate& Climate, const FDAWorldTimeRules& TimeRules, FName Region)
{
	SegmentIndex = 0;
	Current = Roll(Rules, Climate, TimeRules, Region, 0, 0.0, nullptr);
	Next = Roll(Rules, Climate, TimeRules, Region, 1, Current.EndSeconds(), &Current.State);
}

int32 FDAWeatherTimeline::AdvanceTo(const FDAWeatherRules& Rules, const FDAClimate& Climate, const FDAWorldTimeRules& TimeRules,
	FName Region, double WorldSeconds)
{
	if (Current.DurationSeconds <= 0.0)
	{
		Reset(Rules, Climate, TimeRules, Region);
	}
	if (!FMath::IsFinite(WorldSeconds))
	{
		return 0;
	}

	int32 Passed = 0;
	// Segments last at least 0.1 world hours, so this ends; the cap only guards against absurd input.
	while (WorldSeconds >= Current.EndSeconds() && Passed < 1000000)
	{
		Current = Next;
		++SegmentIndex;
		Next = Roll(Rules, Climate, TimeRules, Region, SegmentIndex + 1, Current.EndSeconds(), &Current.State);
		++Passed;
	}
	return Passed;
}

void FDAWeatherTimeline::ForceCurrent(const FDAWeatherRules& Rules, const FDAClimate& Climate, const FDAWorldTimeRules& TimeRules,
	FName Region, EDAWeatherState State, float Intensity, double StartSeconds, double DurationSeconds)
{
	if (!FMath::IsFinite(StartSeconds) || !FMath::IsFinite(DurationSeconds))
	{
		return;
	}
	Current.State = State;
	Current.Intensity = FMath::Clamp(Intensity, 0.f, 1.f);
	Current.StartSeconds = StartSeconds;
	Current.DurationSeconds = FMath::Max(DurationSeconds, Rules.MinSegmentSeconds());
	++SegmentIndex;
	Next = Roll(Rules, Climate, TimeRules, Region, SegmentIndex + 1, Current.EndSeconds(), &Current.State);
}

FDAWeatherReport FDAWeatherTimeline::Evaluate(const FDAWeatherSegment& Current, const FDAWeatherSegment& Next, double WorldSeconds,
	double TransitionSeconds, const TMap<EDAWeatherState, FDAWeatherLook>* LookOverrides)
{
	using namespace DAWeatherPrivate;

	const double Window = FMath::Min(FMath::Max(0.0, TransitionSeconds), Current.DurationSeconds * 0.5);
	double Alpha = 0.0;
	if (Window > 0.0 && FMath::IsFinite(WorldSeconds))
	{
		const double Begin = Current.EndSeconds() - Window;
		Alpha = FMath::Clamp((WorldSeconds - Begin) / Window, 0.0, 1.0);
		Alpha = Alpha * Alpha * (3.0 - 2.0 * Alpha); // smoothstep
	}

	FDAWeatherReport Report;
	Report.State = Current.State;
	Report.NextState = Next.State;
	Report.TransitionAlpha = static_cast<float>(Alpha);
	Report.Look = FDAWeatherLook::Lerp(IntensityLook(Current, LookOverrides), IntensityLook(Next, LookOverrides), Report.TransitionAlpha);
	return Report;
}

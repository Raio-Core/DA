// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Art/DAStationLifeRules.h"

#include "Math/RandomStream.h"
#include "Misc/Crc.h"

namespace DAStationLifeRulesPrivate
{
	/** 0..1 from a lattice point and a seed (integer hash, the same on every machine). */
	float LatticeValue(int64 Point, uint32 Seed)
	{
		uint32 Hash = static_cast<uint32>(Point) * 374761393u + Seed * 668265263u + static_cast<uint32>(Point >> 32) * 2246822519u;
		Hash = (Hash ^ (Hash >> 13)) * 1274126177u;
		Hash ^= Hash >> 16;
		return static_cast<float>(Hash & 0xFFFFFFu) / static_cast<float>(0xFFFFFFu);
	}

	/** Smooth 0..1 noise: lattice values blended with a smoothstep. */
	float SmoothNoise(double X, uint32 Seed)
	{
		const double Floor = FMath::FloorToDouble(X);
		const int64 Point = static_cast<int64>(Floor);
		const float Along = static_cast<float>(X - Floor);
		const float Eased = Along * Along * (3.f - 2.f * Along);
		return FMath::Lerp(LatticeValue(Point, Seed), LatticeValue(Point + 1, Seed), Eased);
	}
}

float FDAStationLifeRules::Flicker(double TimeSeconds, uint32 Seed, float Amount, float Speed)
{
	using namespace DAStationLifeRulesPrivate;
	const float Depth = FMath::Clamp(Amount, 0.f, 1.f);
	if (Depth <= 0.f)
	{
		return 1.f;
	}
	const double X = TimeSeconds * FMath::Clamp(Speed, 0.1f, 30.f) + static_cast<double>(Seed % 4096u) * 0.731;
	// A slow swell and a quicker shimmer on top.
	const float Wave = 0.7f * SmoothNoise(X, Seed) + 0.3f * SmoothNoise(X * 2.7 + 13.0, Seed ^ 0x9E3779B9u);
	return 1.f + Depth * (FMath::Clamp(Wave, 0.f, 1.f) * 1.5f - 1.f);
}

FVector FDAStationLifeRules::AnchorPoint(const FBox& LocalBox, EDAStationAnchor Anchor, const FVector& Offset)
{
	if (!LocalBox.IsValid)
	{
		return Offset;
	}
	const FVector Centre = LocalBox.GetCenter();
	switch (Anchor)
	{
	case EDAStationAnchor::Floor:
		return FVector(Centre.X, Centre.Y, LocalBox.Min.Z) + Offset;
	case EDAStationAnchor::Middle:
		return Centre + Offset;
	case EDAStationAnchor::Top:
		return FVector(Centre.X, Centre.Y, LocalBox.Max.Z) + Offset;
	case EDAStationAnchor::Origin:
	default:
		return Offset;
	}
}

bool FDAStationLifeRules::IsLoop(const FVector2D& EverySeconds)
{
	return EverySeconds.X <= 0.0 && EverySeconds.Y <= 0.0;
}

float FDAStationLifeRules::NextAccentDelay(const FVector2D& EverySeconds, FRandomStream& Stream)
{
	if (IsLoop(EverySeconds))
	{
		return -1.f;
	}
	const float Low = FMath::Max(0.25f, static_cast<float>(FMath::Min(EverySeconds.X, EverySeconds.Y)));
	const float High = FMath::Max(Low, static_cast<float>(FMath::Max(EverySeconds.X, EverySeconds.Y)));
	return Stream.FRandRange(Low, High);
}

uint32 FDAStationLifeRules::SeedFor(const FString& Name)
{
	return FCrc::StrCrc32(*Name);
}

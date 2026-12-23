// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAAudioVolumes.h"

namespace DAAudioVolumesPrivate
{
	constexpr int32 NumCategories = 5;
	static_assert(NumCategories == static_cast<int32>(EDAAudioCategory::Count), "One stored volume per category.");

	float Values[NumCategories] = { 1.f, 1.f, 1.f, 1.f, 1.f };
}

void FDAAudioVolumes::Set(EDAAudioCategory Category, float Volume)
{
	if (Category < EDAAudioCategory::Count)
	{
		DAAudioVolumesPrivate::Values[static_cast<int32>(Category)] = FMath::IsFinite(Volume) ? FMath::Clamp(Volume, 0.f, 1.f) : 1.f;
	}
}

float FDAAudioVolumes::Get(EDAAudioCategory Category)
{
	return Category < EDAAudioCategory::Count ? DAAudioVolumesPrivate::Values[static_cast<int32>(Category)] : 1.f;
}

void FDAAudioVolumes::Reset()
{
	for (float& Value : DAAudioVolumesPrivate::Values)
	{
		Value = 1.f;
	}
}

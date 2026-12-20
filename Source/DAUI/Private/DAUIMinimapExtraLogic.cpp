// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUIMinimapExtraLogic.h"

namespace DAUIMinimapLogic
{
	void GroundTargetSize(int32 Resolution, double Aspect, int32& OutWidth, int32& OutHeight)
	{
		const int32 Long = FMath::Clamp(Resolution, 64, 2048);
		if (!FMath::IsFinite(Aspect) || Aspect <= 0.0)
		{
			Aspect = 1.0;
		}
		if (Aspect >= 1.0)
		{
			OutWidth = Long;
			OutHeight = FMath::Max(16, FMath::RoundToInt(Long / Aspect));
		}
		else
		{
			OutHeight = Long;
			OutWidth = FMath::Max(16, FMath::RoundToInt(Long * Aspect));
		}
	}

	double GroundViewWidthCm(double SizeX, double PixelsPerCm)
	{
		if (!(PixelsPerCm > 0.0) || !FMath::IsFinite(PixelsPerCm) || !(SizeX > 0.0))
		{
			return 100.0;
		}
		return FMath::Max(100.0, SizeX / PixelsPerCm);
	}

	bool IsCalmAnimal(bool bIsAnimal, const FString& TemperamentName)
	{
		// The enum may come back as "Aggressive" or "EDAAnimalTemperament::Aggressive".
		return bIsAnimal && !TemperamentName.EndsWith(TEXT("Aggressive"));
	}
}

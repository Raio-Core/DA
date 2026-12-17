// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUIMapLogic.h"

namespace DAUIMapLogic
{
	FVector2D WorldToMap(const FVector2D& WorldXY, const FVector2D& WorldMin, const FVector2D& WorldMax, const FVector2D& MapSize, bool& bOutInside)
	{
		const double SpanX = WorldMax.X - WorldMin.X;
		const double SpanY = WorldMax.Y - WorldMin.Y;
		bOutInside = true;

		double Right = 0.5;
		double Up = 0.5;
		if (SpanY > 0.0)
		{
			Right = (WorldXY.Y - WorldMin.Y) / SpanY;
		}
		if (SpanX > 0.0)
		{
			Up = (WorldXY.X - WorldMin.X) / SpanX;
		}
		if (!(Right >= 0.0 && Right <= 1.0 && Up >= 0.0 && Up <= 1.0))
		{
			bOutInside = false;
		}
		Right = FMath::Clamp(Right, 0.0, 1.0);
		Up = FMath::Clamp(Up, 0.0, 1.0);
		return FVector2D(Right * MapSize.X, (1.0 - Up) * MapSize.Y);
	}

	float HeadingDegrees(float YawDegrees)
	{
		if (!FMath::IsFinite(YawDegrees))
		{
			return 0.f;
		}
		float Heading = FMath::Fmod(YawDegrees, 360.f);
		return Heading < 0.f ? Heading + 360.f : Heading;
	}

	const TCHAR* HeadingLabel(float YawDegrees)
	{
		static const TCHAR* Labels[] = { TEXT("N"), TEXT("NE"), TEXT("E"), TEXT("SE"), TEXT("S"), TEXT("SW"), TEXT("W"), TEXT("NW") };
		const int32 Index = FMath::FloorToInt((HeadingDegrees(YawDegrees) + 22.5f) / 45.f) % 8;
		return Labels[Index];
	}
}

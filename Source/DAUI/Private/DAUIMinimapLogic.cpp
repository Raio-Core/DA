// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUIMinimapLogic.h"

namespace DAUIMinimapLogic
{
	FVector2D WorldToLocal(const FVector2D& WorldXY, const FVector2D& CentreXY, double PixelsPerCm, double MapTurnDegrees)
	{
		// North-up first: east (+Y) is right, north (+X) is up (screen y down).
		const FVector2D Delta = WorldXY - CentreXY;
		const FVector2D Screen(Delta.Y * PixelsPerCm, -Delta.X * PixelsPerCm);
		if (MapTurnDegrees == 0.0 || !FMath::IsFinite(MapTurnDegrees))
		{
			return Screen;
		}
		// Turn the map counter-clockwise by the heading. With y down, (cos, -sin; sin, cos) turns clockwise, so use -angle.
		const double Radians = FMath::DegreesToRadians(-MapTurnDegrees);
		const double C = FMath::Cos(Radians);
		const double S = FMath::Sin(Radians);
		return FVector2D(Screen.X * C - Screen.Y * S, Screen.X * S + Screen.Y * C);
	}

	bool IsInside(const FVector2D& Local, const FVector2D& HalfSize, EDAMinimapShape Shape)
	{
		if (Shape == EDAMinimapShape::Circle)
		{
			const double Radius = FMath::Min(HalfSize.X, HalfSize.Y);
			return Local.SizeSquared() <= Radius * Radius;
		}
		return FMath::Abs(Local.X) <= HalfSize.X && FMath::Abs(Local.Y) <= HalfSize.Y;
	}

	FVector2D PinToEdge(const FVector2D& Local, const FVector2D& HalfSize, EDAMinimapShape Shape, double Inset)
	{
		const FVector2D Inner(FMath::Max(0.0, HalfSize.X - Inset), FMath::Max(0.0, HalfSize.Y - Inset));
		if (IsInside(Local, Inner, Shape))
		{
			return Local;
		}
		if (Shape == EDAMinimapShape::Circle)
		{
			const double Radius = FMath::Min(Inner.X, Inner.Y);
			return Local.GetSafeNormal() * Radius;
		}
		const double ScaleX = Inner.X > 0.0 ? FMath::Abs(Local.X) / Inner.X : TNumericLimits<double>::Max();
		const double ScaleY = Inner.Y > 0.0 ? FMath::Abs(Local.Y) / Inner.Y : TNumericLimits<double>::Max();
		const double Scale = FMath::Max(ScaleX, ScaleY);
		return Scale > 0.0 ? Local / Scale : FVector2D::ZeroVector;
	}

	bool ClipSegment(const FVector2D& A, const FVector2D& B, const FVector2D& HalfSize, EDAMinimapShape Shape, FVector2D& OutA, FVector2D& OutB)
	{
		const FVector2D D = B - A;
		double Lo = 0.0;
		double Hi = 1.0;
		if (Shape == EDAMinimapShape::Circle)
		{
			const double Radius = FMath::Min(HalfSize.X, HalfSize.Y);
			const double QA = D.SizeSquared();
			const double QB = 2.0 * FVector2D::DotProduct(A, D);
			const double QC = A.SizeSquared() - Radius * Radius;
			if (QA <= UE_DOUBLE_SMALL_NUMBER)
			{
				if (QC > 0.0)
				{
					return false;
				}
			}
			else
			{
				const double Disc = QB * QB - 4.0 * QA * QC;
				if (Disc < 0.0)
				{
					return false;
				}
				const double Root = FMath::Sqrt(Disc);
				Lo = FMath::Max(Lo, (-QB - Root) / (2.0 * QA));
				Hi = FMath::Min(Hi, (-QB + Root) / (2.0 * QA));
			}
		}
		else
		{
			// Liang-Barsky against [-hx, hx] x [-hy, hy].
			const double P[4] = { -D.X, D.X, -D.Y, D.Y };
			const double Q[4] = { A.X + HalfSize.X, HalfSize.X - A.X, A.Y + HalfSize.Y, HalfSize.Y - A.Y };
			for (int32 i = 0; i < 4; ++i)
			{
				if (FMath::Abs(P[i]) <= UE_DOUBLE_SMALL_NUMBER)
				{
					if (Q[i] < 0.0)
					{
						return false;
					}
					continue;
				}
				const double T = Q[i] / P[i];
				if (P[i] < 0.0)
				{
					Lo = FMath::Max(Lo, T);
				}
				else
				{
					Hi = FMath::Min(Hi, T);
				}
			}
		}
		if (Lo > Hi)
		{
			return false;
		}
		OutA = A + D * Lo;
		OutB = A + D * Hi;
		return true;
	}

	float StepZoom(float Current, const TArray<float>& Levels, int32 Steps)
	{
		if (Levels.Num() == 0)
		{
			return Current;
		}
		int32 Nearest = 0;
		for (int32 i = 1; i < Levels.Num(); ++i)
		{
			if (FMath::Abs(Levels[i] - Current) < FMath::Abs(Levels[Nearest] - Current))
			{
				Nearest = i;
			}
		}
		return Levels[FMath::Clamp(Nearest + Steps, 0, Levels.Num() - 1)];
	}

	FVector2D CornerAnchor(EDAMinimapCorner Corner)
	{
		switch (Corner)
		{
		case EDAMinimapCorner::TopLeft:     return FVector2D(0.0, 0.0);
		case EDAMinimapCorner::TopRight:    return FVector2D(1.0, 0.0);
		case EDAMinimapCorner::BottomLeft:  return FVector2D(0.0, 1.0);
		default:                            return FVector2D(1.0, 1.0);
		}
	}

	FVector2D ResolveTopLeft(EDAMinimapCorner Corner, const FVector2D& Offset, const FVector2D& Size, const FVector2D& ViewportSize)
	{
		const FVector2D Anchor = CornerAnchor(Corner);
		FVector2D TopLeft(
			Anchor.X < 0.5 ? Offset.X : ViewportSize.X - Offset.X - Size.X,
			Anchor.Y < 0.5 ? Offset.Y : ViewportSize.Y - Offset.Y - Size.Y);
		TopLeft.X = FMath::Clamp(TopLeft.X, 0.0, FMath::Max(0.0, ViewportSize.X - Size.X));
		TopLeft.Y = FMath::Clamp(TopLeft.Y, 0.0, FMath::Max(0.0, ViewportSize.Y - Size.Y));
		return TopLeft;
	}

	void SnapToCorner(const FVector2D& TopLeft, const FVector2D& Size, const FVector2D& ViewportSize, EDAMinimapCorner& OutCorner, FVector2D& OutOffset)
	{
		const FVector2D Centre = TopLeft + Size * 0.5;
		const bool bRight = Centre.X > ViewportSize.X * 0.5;
		const bool bBottom = Centre.Y > ViewportSize.Y * 0.5;
		OutCorner = bBottom
			? (bRight ? EDAMinimapCorner::BottomRight : EDAMinimapCorner::BottomLeft)
			: (bRight ? EDAMinimapCorner::TopRight : EDAMinimapCorner::TopLeft);
		OutOffset.X = FMath::Max(0.0, bRight ? ViewportSize.X - (TopLeft.X + Size.X) : TopLeft.X);
		OutOffset.Y = FMath::Max(0.0, bBottom ? ViewportSize.Y - (TopLeft.Y + Size.Y) : TopLeft.Y);
	}

	FVector2D ClampSize(const FVector2D& Size, const FVector2D& Min, const FVector2D& Max, const FVector2D& ViewportSize, bool bKeepSquare)
	{
		FVector2D Upper = Max;
		if (ViewportSize.X > 0.0 && ViewportSize.Y > 0.0)
		{
			Upper.X = FMath::Min(Upper.X, ViewportSize.X * 0.9);
			Upper.Y = FMath::Min(Upper.Y, ViewportSize.Y * 0.9);
		}
		FVector2D Result = Size;
		if (bKeepSquare)
		{
			const double Side = FMath::Max(Size.X, Size.Y);
			const double Low = FMath::Max(Min.X, Min.Y);
			const double High = FMath::Max(Low, FMath::Min(Upper.X, Upper.Y));
			const double Clamped = FMath::Clamp(Side, Low, High);
			return FVector2D(Clamped, Clamped);
		}
		Result.X = FMath::Clamp(Result.X, Min.X, FMath::Max(Min.X, Upper.X));
		Result.Y = FMath::Clamp(Result.Y, Min.Y, FMath::Max(Min.Y, Upper.Y));
		return Result;
	}

	FString CleanLabel(const FString& Raw, const TArray<FString>& Prefixes)
	{
		FString Label = Raw;
		bool bStripped = true;
		while (bStripped)
		{
			bStripped = false;
			for (const FString& Prefix : Prefixes)
			{
				if (!Prefix.IsEmpty() && Label.RemoveFromStart(Prefix))
				{
					bStripped = true;
				}
			}
		}
		Label.ReplaceInline(TEXT("_"), TEXT(" "));
		Label.TrimStartAndEndInline();
		return Label;
	}

	TArray<FVector2D> CirclePoints(const FVector2D& Centre, double Radius, int32 Segments)
	{
		Segments = FMath::Max(3, Segments);
		TArray<FVector2D> Points;
		Points.Reserve(Segments + 1);
		for (int32 i = 0; i <= Segments; ++i)
		{
			const double Angle = UE_DOUBLE_TWO_PI * (i % Segments) / Segments;
			Points.Add(Centre + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * Radius);
		}
		return Points;
	}
}

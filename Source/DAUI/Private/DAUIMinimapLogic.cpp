// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUIMinimapLogic.h"

#include "DAUIMapLogic.h"

namespace DAUIMinimapLogic
{
	namespace
	{
		bool HasArea(const FVector2D& ViewportSize)
		{
			return ViewportSize.X > 1.0 && ViewportSize.Y > 1.0;
		}

		double SafeNumber(double Value, double Fallback)
		{
			return FMath::IsFinite(Value) ? Value : Fallback;
		}
	}

	FVector2D CornerAnchor(EDAMinimapCorner Corner)
	{
		switch (Corner)
		{
		case EDAMinimapCorner::TopLeft:     return FVector2D(0.0, 0.0);
		case EDAMinimapCorner::TopRight:    return FVector2D(1.0, 0.0);
		case EDAMinimapCorner::BottomLeft:  return FVector2D(0.0, 1.0);
		case EDAMinimapCorner::BottomRight: return FVector2D(1.0, 1.0);
		default:                            return FVector2D(1.0, 0.0);
		}
	}

	FVector2D TopLeft(const FDAMinimapLayout& Layout, const FVector2D& ViewportSize)
	{
		const FVector2D Anchor = CornerAnchor(Layout.Corner);
		const double X = Anchor.X < 0.5 ? Layout.Offset.X : ViewportSize.X - Layout.Offset.X - Layout.Size;
		const double Y = Anchor.Y < 0.5 ? Layout.Offset.Y : ViewportSize.Y - Layout.Offset.Y - Layout.Size;
		return FVector2D(X, Y);
	}

	FDAMinimapLayout Clamp(const FDAMinimapLayout& Layout, const FVector2D& ViewportSize, float MinSize, float MaxSize)
	{
		FDAMinimapLayout Out = Layout;
		const float Lo = FMath::Max(1.f, static_cast<float>(SafeNumber(MinSize, 1.0)));
		const float Hi = FMath::Max(Lo, static_cast<float>(SafeNumber(MaxSize, Lo)));
		Out.Size = FMath::Clamp(static_cast<float>(SafeNumber(Layout.Size, Lo)), Lo, Hi);
		Out.Offset.X = FMath::Max(0.0, SafeNumber(Layout.Offset.X, 0.0));
		Out.Offset.Y = FMath::Max(0.0, SafeNumber(Layout.Offset.Y, 0.0));

		if (HasArea(ViewportSize))
		{
			// A window smaller than the minimum still gets a minimap that fits.
			Out.Size = FMath::Min(Out.Size, static_cast<float>(FMath::Min(ViewportSize.X, ViewportSize.Y)));
			Out.Offset.X = FMath::Min(Out.Offset.X, FMath::Max(0.0, ViewportSize.X - Out.Size));
			Out.Offset.Y = FMath::Min(Out.Offset.Y, FMath::Max(0.0, ViewportSize.Y - Out.Size));
		}
		return Out;
	}

	FDAMinimapLayout FromTopLeft(const FVector2D& NewTopLeft, float Size, const FVector2D& ViewportSize, float MinSize, float MaxSize)
	{
		FDAMinimapLayout Out;
		Out.Size = Size;
		if (!HasArea(ViewportSize))
		{
			Out.Corner = EDAMinimapCorner::TopLeft;
			Out.Offset = NewTopLeft;
			return Clamp(Out, ViewportSize, MinSize, MaxSize);
		}

		const double CentreX = NewTopLeft.X + Size * 0.5;
		const double CentreY = NewTopLeft.Y + Size * 0.5;
		const bool bRight = CentreX > ViewportSize.X * 0.5;
		const bool bBottom = CentreY > ViewportSize.Y * 0.5;
		Out.Corner = bBottom
			? (bRight ? EDAMinimapCorner::BottomRight : EDAMinimapCorner::BottomLeft)
			: (bRight ? EDAMinimapCorner::TopRight : EDAMinimapCorner::TopLeft);
		Out.Offset.X = bRight ? ViewportSize.X - NewTopLeft.X - Size : NewTopLeft.X;
		Out.Offset.Y = bBottom ? ViewportSize.Y - NewTopLeft.Y - Size : NewTopLeft.Y;
		return Clamp(Out, ViewportSize, MinSize, MaxSize);
	}

	float ResizeFromDrag(float StartSize, EDAMinimapCorner Corner, const FVector2D& DragDelta)
	{
		// The grip sits on the inner corner: to the right of a box anchored on the left, below one anchored at the top.
		const FVector2D Anchor = CornerAnchor(Corner);
		const double SignX = Anchor.X < 0.5 ? 1.0 : -1.0;
		const double SignY = Anchor.Y < 0.5 ? 1.0 : -1.0;
		const double Grow = (SafeNumber(DragDelta.X, 0.0) * SignX + SafeNumber(DragDelta.Y, 0.0) * SignY) * 0.5;
		return static_cast<float>(SafeNumber(StartSize, 0.0) + Grow);
	}

	FVector2D WorldToMinimap(const FVector2D& WorldXY, const FVector2D& CentreXY, float RadiusCm, float SizePx, float TopHeadingDeg, bool& bOutInside)
	{
		const FVector2D Middle(SizePx * 0.5, SizePx * 0.5);
		bOutInside = false;
		if (!(RadiusCm > 0.f) || !FMath::IsFinite(RadiusCm) || !(SizePx > 0.f) || !FMath::IsFinite(TopHeadingDeg))
		{
			return Middle;
		}

		const double North = WorldXY.X - CentreXY.X;
		const double East = WorldXY.Y - CentreXY.Y;
		const double Radians = FMath::DegreesToRadians(static_cast<double>(TopHeadingDeg));
		const double Cos = FMath::Cos(Radians);
		const double Sin = FMath::Sin(Radians);
		// Distance along the heading shown at the top, and along the heading 90 degrees clockwise from it (right).
		const double Up = North * Cos + East * Sin;
		const double Right = -North * Sin + East * Cos;

		bOutInside = FMath::Abs(Up) <= RadiusCm && FMath::Abs(Right) <= RadiusCm;
		const double Scale = SizePx / (2.0 * RadiusCm);
		return FVector2D(Middle.X + Right * Scale, Middle.Y - Up * Scale);
	}

	float ArrowAngle(float HeadingDeg, float TopHeadingDeg)
	{
		return DAUIMapLogic::HeadingDegrees(HeadingDeg - TopHeadingDeg);
	}

	FVector2D NorthMarker(float SizePx, float TopHeadingDeg, float Inset)
	{
		const double Half = FMath::Max(0.0, SizePx * 0.5 - Inset);
		const double Radians = FMath::DegreesToRadians(static_cast<double>(ArrowAngle(0.f, TopHeadingDeg)));
		// Clockwise from up, in screen space (Y down).
		const double DirX = FMath::Sin(Radians);
		const double DirY = -FMath::Cos(Radians);
		const double Longest = FMath::Max(FMath::Abs(DirX), FMath::Abs(DirY));
		const double Reach = Longest > 0.0 ? Half / Longest : 0.0;
		return FVector2D(SizePx * 0.5 + DirX * Reach, SizePx * 0.5 + DirY * Reach);
	}

	float ZoomRadius(float CurrentRadius, int32 StepsIn, float MinRadius, float MaxRadius)
	{
		const float Lo = FMath::Max(1.f, FMath::IsFinite(MinRadius) ? MinRadius : 1.f);
		const float Hi = FMath::Max(Lo, FMath::IsFinite(MaxRadius) ? MaxRadius : Lo);
		float Radius = CurrentRadius;
		if (!FMath::IsFinite(Radius) || Radius <= 0.f)
		{
			Radius = (Lo + Hi) * 0.5f;
		}
		Radius *= FMath::Pow(0.8f, static_cast<float>(StepsIn));
		return FMath::Clamp(Radius, Lo, Hi);
	}

	void TextureUVRegion(const FVector2D& CentreXY, float RadiusCm, const FVector2D& WorldMin, const FVector2D& WorldMax, float ExtentScale, FVector2D& OutUVMin, FVector2D& OutUVMax)
	{
		const double SpanNorth = WorldMax.X - WorldMin.X;
		const double SpanEast = WorldMax.Y - WorldMin.Y;
		const double Reach = FMath::Max(0.0, static_cast<double>(RadiusCm) * FMath::Max(0.0, static_cast<double>(ExtentScale)));

		double CentreU = 0.5;
		double CentreV = 0.5;
		double HalfU = 0.5;
		double HalfV = 0.5;
		if (SpanEast > 0.0)
		{
			CentreU = (CentreXY.Y - WorldMin.Y) / SpanEast;
			HalfU = Reach / SpanEast;
		}
		if (SpanNorth > 0.0)
		{
			// V runs down the picture, north is up.
			CentreV = 1.0 - (CentreXY.X - WorldMin.X) / SpanNorth;
			HalfV = Reach / SpanNorth;
		}
		OutUVMin = FVector2D(CentreU - HalfU, CentreV - HalfV);
		OutUVMax = FVector2D(CentreU + HalfU, CentreV + HalfV);
	}

	EDAMinimapMarker ResolveMarker(const FMarkerFacts& Facts, bool bShowOtherPlayers)
	{
		if (Facts.bTaggedHidden || Facts.bDead)
		{
			return EDAMinimapMarker::None;
		}
		if (Facts.bPlayerControlled)
		{
			return bShowOtherPlayers ? EDAMinimapMarker::OtherPlayer : EDAMinimapMarker::None;
		}
		if (Facts.bEnemy)
		{
			return Facts.bAnimal && !Facts.bAggressiveAnimal ? EDAMinimapMarker::Animal : EDAMinimapMarker::Hostile;
		}
		if (Facts.bNpc)
		{
			return EDAMinimapMarker::Npc;
		}
		return EDAMinimapMarker::None;
	}
}

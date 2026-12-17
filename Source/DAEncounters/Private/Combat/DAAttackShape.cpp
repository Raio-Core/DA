// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Combat/DAAttackShape.h"

bool FDAAttackShape::Contains(const FVector& Origin, const FVector& Forward, const FVector& Point) const
{
	const FVector Flat(Point.X - Origin.X, Point.Y - Origin.Y, 0.0);
	FVector Facing(Forward.X, Forward.Y, 0.0);
	if (!Facing.Normalize())
	{
		Facing = FVector::ForwardVector;
	}

	switch (Kind)
	{
	case EDAAttackShapeKind::Circle:
		return Flat.SizeSquared() <= FMath::Square(static_cast<double>(Reach));

	case EDAAttackShapeKind::Cone:
	{
		const double Distance = Flat.Size();
		if (Distance > Reach)
		{
			return false;
		}
		if (Distance < KINDA_SMALL_NUMBER)
		{
			return true;
		}
		const double CosHalfAngle = FMath::Cos(FMath::DegreesToRadians(ConeAngleDegrees * 0.5));
		return FVector::DotProduct(Flat / Distance, Facing) >= CosHalfAngle;
	}

	case EDAAttackShapeKind::Line:
	{
		const double Along = FVector::DotProduct(Flat, Facing);
		if (Along < 0.0 || Along > Reach)
		{
			return false;
		}
		const FVector Right(-Facing.Y, Facing.X, 0.0);
		return FMath::Abs(FVector::DotProduct(Flat, Right)) <= LineWidth * 0.5;
	}
	}
	return false;
}

float FDAAttackShape::GetMaxDistance() const
{
	if (Kind == EDAAttackShapeKind::Line)
	{
		return FMath::Sqrt(FMath::Square(Reach) + FMath::Square(LineWidth * 0.5f));
	}
	return Reach;
}

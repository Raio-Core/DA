// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Art/DAPlaceholderArtRules.h"

namespace DAPlaceholderArtRulesPrivate
{
	constexpr double TinySize = 0.001;

	double SafeRatio(double Want, double Have)
	{
		return Have > TinySize && Want > TinySize ? Want / Have : 1.0;
	}

	double SafeDivide(double Value, double By)
	{
		return FMath::Abs(By) > TinySize ? Value / By : Value;
	}
}

bool FDAPlaceholderArtRules::IsPlaceholderMeshPath(const FString& AssetPath)
{
	return AssetPath.StartsWith(TEXT("/Engine/BasicShapes/")) || AssetPath.StartsWith(TEXT("/Game/LevelPrototyping/Meshes/"));
}

bool FDAPlaceholderArtRules::ValueMatches(const FString& ExportedValue, const FString& MatchValue)
{
	return MatchValue.IsEmpty() || ExportedValue.Contains(MatchValue, ESearchCase::IgnoreCase);
}

int32 FDAPlaceholderArtRules::Specificity(int32 ClassDepth, bool bHasPropertyMatch)
{
	return (bHasPropertyMatch ? 1000 : 0) + FMath::Clamp(ClassDepth, 0, 999);
}

FTransform FDAPlaceholderArtRules::ComputeDressTransform(const FBox& ShapeBox, const FVector& ShapeScale, const FBox& MeshBox, const FDAPlaceholderArt& Art)
{
	using namespace DAPlaceholderArtRulesPrivate;
	const FVector AbsShapeScale = ShapeScale.GetAbs();
	const FBox Shape(ShapeBox.Min * AbsShapeScale, ShapeBox.Max * AbsShapeScale);
	const FVector ShapeSize = Shape.GetSize();
	const FQuat Turn = Art.Rotation.Quaternion();
	const FVector TurnedSize = MeshBox.TransformBy(FTransform(Turn)).GetSize();

	FVector FitScale = FVector::OneVector;
	switch (Art.Fit)
	{
	case EDAPlaceholderFit::Footprint:
		FitScale = FVector(SafeRatio(FMath::Max(ShapeSize.X, ShapeSize.Y), FMath::Max(TurnedSize.X, TurnedSize.Y)));
		break;
	case EDAPlaceholderFit::Height:
		FitScale = FVector(SafeRatio(ShapeSize.Z, TurnedSize.Z));
		break;
	case EDAPlaceholderFit::Stretch:
	{
		// Worked out along the turned axes, then carried back to the mesh's own. Exact for quarter turns.
		const FVector Turned(SafeRatio(ShapeSize.X, TurnedSize.X), SafeRatio(ShapeSize.Y, TurnedSize.Y), SafeRatio(ShapeSize.Z, TurnedSize.Z));
		FitScale = Turn.UnrotateVector(Turned).GetAbs();
		break;
	}
	case EDAPlaceholderFit::None:
	default:
		break;
	}

	const FVector FinalScale = FitScale * Art.Scale;
	const FBox Placed = MeshBox.TransformBy(FTransform(Turn, FVector::ZeroVector, FinalScale));
	FVector Location = FVector::ZeroVector;
	if (Art.bStandOnFloor)
	{
		const FVector ShapeCentre = Shape.GetCenter();
		const FVector PlacedCentre = Placed.GetCenter();
		Location = FVector(ShapeCentre.X - PlacedCentre.X, ShapeCentre.Y - PlacedCentre.Y, Shape.Min.Z - Placed.Min.Z);
	}
	return FTransform(Turn, Location + Art.Offset, FinalScale);
}

FTransform FDAPlaceholderArtRules::ComputePartTransform(const FBox& ShapeBox, const FVector& ShapeScale, const FDAPlaceholderPart& Part)
{
	const FVector AbsShapeScale = ShapeScale.GetAbs();
	const FBox Shape(ShapeBox.Min * AbsShapeScale, ShapeBox.Max * AbsShapeScale);
	const FVector Floor(Shape.GetCenter().X, Shape.GetCenter().Y, Shape.Min.Z);
	return FTransform(Part.Rotation, Floor + Part.Location, Part.Scale);
}

FTransform FDAPlaceholderArtRules::ToRelative(const FTransform& Dress, const FVector& ShapeScale)
{
	using namespace DAPlaceholderArtRulesPrivate;
	const FVector Location = Dress.GetLocation();
	const FVector Scale = Dress.GetScale3D();
	// A child's location and scale are both multiplied by its parent's scale, so divide it back out.
	return FTransform(Dress.GetRotation(),
		FVector(SafeDivide(Location.X, ShapeScale.X), SafeDivide(Location.Y, ShapeScale.Y), SafeDivide(Location.Z, ShapeScale.Z)),
		FVector(SafeDivide(Scale.X, ShapeScale.X), SafeDivide(Scale.Y, ShapeScale.Y), SafeDivide(Scale.Z, ShapeScale.Z)));
}

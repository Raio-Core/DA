// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Grey-box prefab layouts and their placement math. Pure data and arithmetic: no world, so it is unit-tested.

#include "DAAdminPrefabs.h"

namespace DAAdminPrefabsPrivate
{
	FDAAdminPrefabPiece MakeBox(double CentreX, double CentreY, double CentreZ, double SX, double SY, double SZ, double PieceYaw = 0.0, double PiecePitch = 0.0)
	{
		FDAAdminPrefabPiece Piece;
		Piece.Shape = EDAAdminPrefabShape::Cube;
		Piece.X = CentreX;
		Piece.Y = CentreY;
		Piece.Z = CentreZ;
		Piece.SizeX = SX;
		Piece.SizeY = SY;
		Piece.SizeZ = SZ;
		Piece.Yaw = PieceYaw;
		Piece.Pitch = PiecePitch;
		return Piece;
	}

	constexpr double PrefabWallLength = 400.0;
	constexpr double PrefabWallHeight = 300.0;
	constexpr double PrefabWallThickness = 20.0;
	constexpr double PrefabDoorWidth = 120.0;
	constexpr double PrefabDoorHeight = 220.0;
	constexpr double PrefabFloorThickness = 20.0;

	/** A wall centred on (CentreX, CentreY), running along Y, or along X when bAlongX. Its bottom is at Z 0; bDoor cuts a doorway. */
	void AddWall(TArray<FDAAdminPrefabPiece>& Out, double CentreX, double CentreY, bool bAlongX, bool bDoor)
	{
		auto AddSection = [&Out, CentreX, CentreY, bAlongX](double Along, double Bottom, double Length, double Height)
		{
			const double PX = bAlongX ? CentreX + Along : CentreX;
			const double PY = bAlongX ? CentreY : CentreY + Along;
			Out.Add(MakeBox(PX, PY, Bottom + Height * 0.5, bAlongX ? Length : PrefabWallThickness, bAlongX ? PrefabWallThickness : Length, Height));
		};
		if (!bDoor)
		{
			AddSection(0.0, 0.0, PrefabWallLength, PrefabWallHeight);
			return;
		}
		const double Side = (PrefabWallLength - PrefabDoorWidth) * 0.5;
		AddSection(-(PrefabDoorWidth + Side) * 0.5, 0.0, Side, PrefabWallHeight);
		AddSection((PrefabDoorWidth + Side) * 0.5, 0.0, Side, PrefabWallHeight);
		AddSection(0.0, PrefabDoorHeight, PrefabDoorWidth, PrefabWallHeight - PrefabDoorHeight);
	}
}

const TCHAR* DAAdminPrefabs::ShapeAlias(EDAAdminPrefabShape Shape)
{
	switch (Shape)
	{
	case EDAAdminPrefabShape::Cube: return TEXT("cube");
	case EDAAdminPrefabShape::Cylinder: return TEXT("cylinder");
	case EDAAdminPrefabShape::Sphere: return TEXT("sphere");
	case EDAAdminPrefabShape::Cone: return TEXT("cone");
	case EDAAdminPrefabShape::Plane: return TEXT("plane");
	}
	return TEXT("cube");
}

TArray<FString> DAAdminPrefabs::GetNames()
{
	return { TEXT("wall"), TEXT("doorway"), TEXT("floor"), TEXT("pillar"), TEXT("stairs"), TEXT("ramp"), TEXT("room"), TEXT("tower") };
}

bool DAAdminPrefabs::Build(const FString& Name, TArray<FDAAdminPrefabPiece>& OutPieces)
{
	const FString Lower = Name.ToLower();
	TArray<FDAAdminPrefabPiece> Pieces;

	if (Lower == FString(TEXT("wall")))
	{
		DAAdminPrefabsPrivate::AddWall(Pieces, 0.0, 0.0, false, false);
	}
	else if (Lower == FString(TEXT("doorway")))
	{
		DAAdminPrefabsPrivate::AddWall(Pieces, 0.0, 0.0, false, true);
	}
	else if (Lower == FString(TEXT("floor")))
	{
		Pieces.Add(DAAdminPrefabsPrivate::MakeBox(0.0, 0.0, 10.0, 400.0, 400.0, DAAdminPrefabsPrivate::PrefabFloorThickness));
	}
	else if (Lower == FString(TEXT("pillar")))
	{
		FDAAdminPrefabPiece Pillar = DAAdminPrefabsPrivate::MakeBox(0.0, 0.0, 150.0, 50.0, 50.0, 300.0);
		Pillar.Shape = EDAAdminPrefabShape::Cylinder;
		Pieces.Add(Pillar);
	}
	else if (Lower == FString(TEXT("stairs")))
	{
		// Eight 25 cm steps, 30 cm deep, climbing towards +X: a 2 m rise, walkable at the default step height (45 cm).
		constexpr int32 StepCount = 8;
		for (int32 StepIndex = 0; StepIndex < StepCount; ++StepIndex)
		{
			const double Rise = 25.0 * (StepIndex + 1);
			Pieces.Add(DAAdminPrefabsPrivate::MakeBox(30.0 * StepIndex + 15.0, 0.0, Rise * 0.5, 30.0, 150.0, Rise));
		}
	}
	else if (Lower == FString(TEXT("ramp")))
	{
		// A 4 m slab tilted 20 degrees, rising towards +X.
		Pieces.Add(DAAdminPrefabsPrivate::MakeBox(0.0, 0.0, 68.0, 400.0, 200.0, 20.0, 0.0, 20.0));
	}
	else if (Lower == FString(TEXT("room")))
	{
		Pieces.Add(DAAdminPrefabsPrivate::MakeBox(0.0, 0.0, 10.0, 400.0, 400.0, DAAdminPrefabsPrivate::PrefabFloorThickness));
		const double Half = DAAdminPrefabsPrivate::PrefabWallLength * 0.5;
		DAAdminPrefabsPrivate::AddWall(Pieces, Half, 0.0, false, true); // front wall (+X), with the door
		DAAdminPrefabsPrivate::AddWall(Pieces, -Half, 0.0, false, false);
		DAAdminPrefabsPrivate::AddWall(Pieces, 0.0, Half, true, false);
		DAAdminPrefabsPrivate::AddWall(Pieces, 0.0, -Half, true, false);
		// The walls stand on the floor.
		for (int32 Index = 1; Index < Pieces.Num(); ++Index)
		{
			Pieces[Index].Z += DAAdminPrefabsPrivate::PrefabFloorThickness;
		}
	}
	else if (Lower == FString(TEXT("tower")))
	{
		FDAAdminPrefabPiece Body = DAAdminPrefabsPrivate::MakeBox(0.0, 0.0, 400.0, 300.0, 300.0, 800.0);
		Body.Shape = EDAAdminPrefabShape::Cylinder;
		Pieces.Add(Body);
		FDAAdminPrefabPiece Roof = DAAdminPrefabsPrivate::MakeBox(0.0, 0.0, 950.0, 360.0, 360.0, 300.0);
		Roof.Shape = EDAAdminPrefabShape::Cone;
		Pieces.Add(Roof);
	}
	else
	{
		return false;
	}

	OutPieces.Append(Pieces);
	return true;
}

FVector DAAdminPrefabs::Origin(const FVector& Point, double Grid)
{
	if (!(Grid > 0.0))
	{
		return Point;
	}
	return FVector(FMath::RoundToDouble(Point.X / Grid) * Grid, FMath::RoundToDouble(Point.Y / Grid) * Grid, Point.Z);
}

FVector DAAdminPrefabs::PieceLocation(const FDAAdminPrefabPiece& Piece, const FVector& PrefabOrigin, double YawDegrees, double Scale)
{
	const double Radians = FMath::DegreesToRadians(YawDegrees);
	const double CosYaw = FMath::Cos(Radians);
	const double SinYaw = FMath::Sin(Radians);
	const double LX = Piece.X * Scale;
	const double LY = Piece.Y * Scale;
	return FVector(PrefabOrigin.X + LX * CosYaw - LY * SinYaw, PrefabOrigin.Y + LX * SinYaw + LY * CosYaw, PrefabOrigin.Z + Piece.Z * Scale);
}

FVector DAAdminPrefabs::PieceScale(const FDAAdminPrefabPiece& Piece, double Scale)
{
	return FVector(Piece.SizeX, Piece.SizeY, Piece.SizeZ) * (Scale / 100.0);
}

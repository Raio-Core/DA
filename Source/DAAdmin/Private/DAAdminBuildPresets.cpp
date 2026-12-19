// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAAdminBuildPresets.h"

namespace DAAdminBuildPresetsPrivate
{
	FDAAdminPresetPart Box(double X, double Y, double Z, double SizeX, double SizeY, double SizeZ, double Yaw = 0.0, double Pitch = 0.0)
	{
		FDAAdminPresetPart Part;
		Part.Shape = EDAAdminShape::Cube;
		Part.X = X;
		Part.Y = Y;
		Part.Z = Z;
		Part.SizeX = SizeX;
		Part.SizeY = SizeY;
		Part.SizeZ = SizeZ;
		Part.Yaw = Yaw;
		Part.Pitch = Pitch;
		return Part;
	}

	constexpr double WallLength = 400.0;
	constexpr double WallHeight = 300.0;
	constexpr double WallThickness = 20.0;
	constexpr double DoorWidth = 120.0;
	constexpr double DoorHeight = 220.0;

	/** A wall along Y centred on (X, Y) with optional door gap; Yaw turns it. Z is the wall's bottom. */
	void Wall(TArray<FDAAdminPresetPart>& Out, double X, double Y, double Yaw, bool bDoor)
	{
		const bool bAlongX = Yaw != 0.0;
		auto Place = [&](double Along, double Z, double Length, double Height)
		{
			const double PX = bAlongX ? X + Along : X;
			const double PY = bAlongX ? Y : Y + Along;
			Out.Add(Box(PX, PY, Z + Height * 0.5, bAlongX ? Length : WallThickness, bAlongX ? WallThickness : Length, Height));
		};
		if (!bDoor)
		{
			Place(0.0, 0.0, WallLength, WallHeight);
			return;
		}
		const double Side = (WallLength - DoorWidth) * 0.5;
		Place(-(DoorWidth + Side) * 0.5, 0.0, Side, WallHeight);
		Place((DoorWidth + Side) * 0.5, 0.0, Side, WallHeight);
		Place(0.0, DoorHeight, DoorWidth, WallHeight - DoorHeight);
	}
}

bool DAAdminBuildPresets::ParseShape(const FString& Text, EDAAdminShape& OutShape)
{
	const FString Lower = Text.ToLower();
	const EDAAdminShape All[] = { EDAAdminShape::Cube, EDAAdminShape::Cylinder, EDAAdminShape::Sphere, EDAAdminShape::Cone, EDAAdminShape::Plane };
	for (const EDAAdminShape Shape : All)
	{
		if (Lower == FString(ShapeName(Shape)))
		{
			OutShape = Shape;
			return true;
		}
	}
	return false;
}

const TCHAR* DAAdminBuildPresets::ShapeName(EDAAdminShape Shape)
{
	switch (Shape)
	{
	case EDAAdminShape::Cube: return TEXT("cube");
	case EDAAdminShape::Cylinder: return TEXT("cylinder");
	case EDAAdminShape::Sphere: return TEXT("sphere");
	case EDAAdminShape::Cone: return TEXT("cone");
	case EDAAdminShape::Plane: return TEXT("plane");
	}
	return TEXT("cube");
}

TArray<FString> DAAdminBuildPresets::GetPresetNames()
{
	return { TEXT("wall"), TEXT("doorway"), TEXT("floor"), TEXT("pillar"), TEXT("stairs"), TEXT("ramp"), TEXT("room"), TEXT("tower") };
}

bool DAAdminBuildPresets::Build(const FString& Name, TArray<FDAAdminPresetPart>& OutParts)
{
	using namespace DAAdminBuildPresetsPrivate;
	const FString Lower = Name.ToLower();
	TArray<FDAAdminPresetPart> Parts;

	if (Lower == FString(TEXT("wall")))
	{
		Wall(Parts, 0.0, 0.0, 0.0, false);
	}
	else if (Lower == FString(TEXT("doorway")))
	{
		Wall(Parts, 0.0, 0.0, 0.0, true);
	}
	else if (Lower == FString(TEXT("floor")))
	{
		Parts.Add(Box(0.0, 0.0, 10.0, 400.0, 400.0, 20.0));
	}
	else if (Lower == FString(TEXT("pillar")))
	{
		FDAAdminPresetPart Pillar = Box(0.0, 0.0, 150.0, 50.0, 50.0, 300.0);
		Pillar.Shape = EDAAdminShape::Cylinder;
		Parts.Add(Pillar);
	}
	else if (Lower == FString(TEXT("stairs")))
	{
		// Eight 25 cm steps, 30 cm deep, climbing towards +X: a 2 m rise, walkable at default step height (45 cm).
		constexpr int32 Steps = 8;
		for (int32 Step = 0; Step < Steps; ++Step)
		{
			const double Height = 25.0 * (Step + 1);
			Parts.Add(Box(30.0 * Step + 15.0, 0.0, Height * 0.5, 30.0, 150.0, Height));
		}
	}
	else if (Lower == FString(TEXT("ramp")))
	{
		// A 4 m slab tilted 20 degrees, rising towards +X.
		Parts.Add(Box(0.0, 0.0, 68.0, 400.0, 200.0, 20.0, 0.0, 20.0));
	}
	else if (Lower == FString(TEXT("room")))
	{
		Parts.Add(Box(0.0, 0.0, 10.0, 400.0, 400.0, 20.0));
		const double Half = WallLength * 0.5;
		Wall(Parts, Half, 0.0, 0.0, true);   // front wall (+X) with the door
		Wall(Parts, -Half, 0.0, 0.0, false);
		Wall(Parts, 0.0, Half, 90.0, false);
		Wall(Parts, 0.0, -Half, 90.0, false);
		// Walls start on top of the floor.
		for (int32 Index = 1; Index < Parts.Num(); ++Index)
		{
			Parts[Index].Z += 20.0;
		}
	}
	else if (Lower == FString(TEXT("tower")))
	{
		FDAAdminPresetPart Body = Box(0.0, 0.0, 400.0, 300.0, 300.0, 800.0);
		Body.Shape = EDAAdminShape::Cylinder;
		Parts.Add(Body);
		FDAAdminPresetPart Roof = Box(0.0, 0.0, 950.0, 360.0, 360.0, 300.0);
		Roof.Shape = EDAAdminShape::Cone;
		Parts.Add(Roof);
	}
	else
	{
		return false;
	}

	for (const FDAAdminPresetPart& Part : Parts)
	{
		OutParts.Add(Part);
	}
	return true;
}

double FDAAdminBuildMath::Snap(double Value, double Grid)
{
	if (!(Grid > 0.0))
	{
		return Value;
	}
	const double Steps = Value / Grid;
	// Round half away from zero without std:: so the result matches on every platform.
	const double Rounded = Steps >= 0.0 ? static_cast<double>(static_cast<int64>(Steps + 0.5)) : -static_cast<double>(static_cast<int64>(-Steps + 0.5));
	return Rounded * Grid;
}

double FDAAdminBuildMath::SnapYaw(double YawDegrees, double StepDegrees)
{
	double Snapped = StepDegrees > 0.0 ? Snap(YawDegrees, StepDegrees) : YawDegrees;
	const double Turns = static_cast<double>(static_cast<int64>(Snapped / 360.0));
	Snapped -= Turns * 360.0;
	if (Snapped < 0.0)
	{
		Snapped += 360.0;
	}
	if (Snapped >= 360.0)
	{
		Snapped -= 360.0;
	}
	return Snapped;
}

double FDAAdminBuildMath::ClampScale(double Scale, double MaxScale)
{
	const double Max = MaxScale > 0.1 ? MaxScale : 0.1;
	if (!(Scale >= 0.1))
	{
		return 0.1;
	}
	return Scale > Max ? Max : Scale;
}

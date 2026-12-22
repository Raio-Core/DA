// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAPartShape.h"

namespace DAPartShapePrivate
{
	// Sizes of the medieval house kit, cm, read from its meshes and their collision.
	constexpr double StoneThickness = 46.0;
	constexpr double TimberThickness = 20.0;
	constexpr double FloorTop = 10.0;
	constexpr double FloorThickness = 25.0;
	constexpr double DoorWidth = 144.0;
	constexpr double DoorHeight = 240.0;
	constexpr double WindowWidth = 60.0;
	constexpr double WindowBottom = 140.0;
	constexpr double WindowTop = 200.0;
	constexpr double RailHeight = 115.0;
	constexpr double StairWidth = 150.0;

	/** Foundations go this far down, so no corner hangs in the air on a slope. */
	constexpr double FoundationDepth = 150.0;
	constexpr double BattlementHeight = 190.0;
	constexpr double ParapetHeight = 100.0;
	constexpr double RoofThickness = 24.0;
	constexpr int32 StairSteps = 10;
	constexpr int32 Flights = 3;

	double GetThickness(EDAPartMaterial Material)
	{
		return Material == EDAPartMaterial::Stone ? StoneThickness : TimberThickness;
	}

	EDAShapeLook GetLook(const FDAStructurePart& Part)
	{
		switch (Part.Material)
		{
		case EDAPartMaterial::Stone: return EDAShapeLook::Stone;
		case EDAPartMaterial::Thatch: return EDAShapeLook::Thatch;
		default:
			return Part.Kind == EDAPartKind::Wall || Part.Kind == EDAPartKind::Window || Part.Kind == EDAPartKind::Doorway
				? EDAShapeLook::Plaster : EDAShapeLook::Timber;
		}
	}

	/** The same answer on every machine, for one piece in so many. */
	bool Picks(int32 Seed, int32 Index, uint32 OneIn)
	{
		uint32 Mixed = static_cast<uint32>(Seed) ^ (static_cast<uint32>(Index) * 0x9E3779B1u);
		Mixed ^= Mixed >> 15;
		Mixed *= 0x85EBCA77u;
		Mixed ^= Mixed >> 13;
		return Mixed % OneIn == 0;
	}

	FTransform FitBox(const FBox& Mesh, const FBox& Frame)
	{
		// A quarter turn back, so the mesh's +Y looks along the piece's +X. Mesh X therefore runs along the piece's Y.
		const FQuat Turn(FRotator(0.0, -90.0, 0.0));
		const FVector Have = Mesh.GetSize();
		const FVector Want = Frame.GetSize();
		const FVector Scale(Want.Y / FMath::Max(Have.X, 1.0), Want.X / FMath::Max(Have.Y, 1.0), Want.Z / FMath::Max(Have.Z, 1.0));
		return FTransform(Turn, Frame.GetCenter() - Turn.RotateVector(Mesh.GetCenter() * Scale), Scale);
	}
}

FTransform FDAPartShape::GetPlace(const FDAStructurePart& Part, const FDAPartRules& Rules)
{
	const FQuat Turn(FRotator(0.0, 90.0 * Part.Turn, 0.0));
	FVector At(Part.X * static_cast<double>(Rules.CellSize), Part.Y * static_cast<double>(Rules.CellSize), Part.Z * static_cast<double>(Rules.StoreyHeight));
	if (FDAStructureParts::IsEdgeKind(Part.Kind))
	{
		At += Turn.RotateVector(FVector(Rules.CellSize * 0.5, 0.0, 0.0));
	}
	return FTransform(Turn, At);
}

FBox FDAPartShape::GetFrame(const FDAStructurePart& Part, const FDAPartRules& Rules)
{
	using namespace DAPartShapePrivate;
	const double Half = Rules.CellSize * 0.5;
	const double Storey = Rules.StoreyHeight;
	const double HalfWall = GetThickness(Part.Material) * 0.5;
	const auto Upright = [](double HalfX, double HalfY, double Bottom, double Top)
	{
		return FBox(FVector(-HalfX, -HalfY, Bottom), FVector(HalfX, HalfY, Top));
	};
	switch (Part.Kind)
	{
	case EDAPartKind::Foundation: return Upright(Half, Half, -FoundationDepth, FloorTop);
	case EDAPartKind::Floor: return Upright(Half, Half, FloorTop - FloorThickness, FloorTop);
	case EDAPartKind::Fence: return Upright(HalfWall, Half, 0.0, RailHeight);
	case EDAPartKind::Battlement: return Upright(HalfWall, Half, 0.0, BattlementHeight);
	case EDAPartKind::Pillar: return Part.Material == EDAPartMaterial::Stone ? Upright(35.0, 35.0, 0.0, Storey) : Upright(12.0, 12.0, 0.0, Storey);
	case EDAPartKind::Stairs: return Upright(Half, StairWidth * 0.5, FloorTop, Storey + FloorTop);
	// The kit's slopes start a little below the top of the wall.
	case EDAPartKind::Roof: return Upright(Half, Half, -FloorTop, Storey + RoofThickness);
	default: return Upright(HalfWall, Half, 0.0, Storey);
	}
}

void FDAPartShape::AddBoxes(const FDAStructurePart& Part, const FDAPartRules& Rules, TArray<FDAShapeBox>& OutBoxes)
{
	using namespace DAPartShapePrivate;
	const FBox Frame = GetFrame(Part, Rules);
	const EDAShapeLook Look = GetLook(Part);
	const auto Add = [&OutBoxes, Look](const FVector& Min, const FVector& Max)
	{
		if (Max.X - Min.X > 1.0 && Max.Y - Min.Y > 1.0 && Max.Z - Min.Z > 1.0)
		{
			FDAShapeBox& Box = OutBoxes.AddDefaulted_GetRef();
			Box.Middle = (Min + Max) * 0.5;
			Box.Size = Max - Min;
			Box.Look = Look;
		}
	};
	/** A stretch of the wall from Left to Right, Bottom to Top. */
	const auto AddPanel = [&Add, &Frame](double Left, double Right, double Bottom, double Top)
	{
		Add(FVector(Frame.Min.X, Left, Bottom), FVector(Frame.Max.X, Right, Top));
	};

	switch (Part.Kind)
	{
	case EDAPartKind::Doorway:
	case EDAPartKind::Window:
	{
		const bool bDoor = Part.Kind == EDAPartKind::Doorway;
		const double HalfGap = (bDoor ? DoorWidth : WindowWidth) * 0.5;
		AddPanel(Frame.Min.Y, -HalfGap, Frame.Min.Z, Frame.Max.Z);
		AddPanel(HalfGap, Frame.Max.Y, Frame.Min.Z, Frame.Max.Z);
		AddPanel(-HalfGap, HalfGap, bDoor ? DoorHeight : WindowTop, Frame.Max.Z);
		if (!bDoor)
		{
			AddPanel(-HalfGap, HalfGap, Frame.Min.Z, WindowBottom);
		}
		break;
	}
	case EDAPartKind::Battlement:
	{
		// Half a gap at each end, so neighbours leave whole gaps between them.
		const double Quarter = Rules.CellSize * 0.25;
		AddPanel(Frame.Min.Y, Frame.Max.Y, Frame.Min.Z, ParapetHeight);
		AddPanel(-Quarter * 1.5, -Quarter * 0.5, ParapetHeight, Frame.Max.Z);
		AddPanel(Quarter * 0.5, Quarter * 1.5, ParapetHeight, Frame.Max.Z);
		break;
	}
	case EDAPartKind::Stairs:
	{
		// Up from the edge that Turn names. Each step is low enough to walk up, and hides the gap to the one below.
		const FVector Size = Frame.GetSize();
		const double Run = Size.X / StairSteps;
		const double Rise = Size.Z / StairSteps;
		for (int32 Step = 0; Step < StairSteps; ++Step)
		{
			const double Top = Frame.Min.Z + Rise * (Step + 1);
			Add(FVector(Frame.Max.X - Run * (Step + 1), Frame.Min.Y, FMath::Max(Top - Rise * 2.0, Frame.Min.Z)), FVector(Frame.Max.X - Run * Step, Frame.Max.Y, Top));
		}
		break;
	}
	case EDAPartKind::Roof:
	{
		const double Width = Rules.CellSize;
		const double Rise = Rules.StoreyHeight;
		FDAShapeBox& Box = OutBoxes.AddDefaulted_GetRef();
		Box.Look = Look;
		Box.Size = FVector(FMath::Sqrt(Width * Width + Rise * Rise), Width, RoofThickness);
		Box.Middle = FVector(0.0, 0.0, Rise * 0.5);
		// Unreal: positive pitch raises +X, and the low side is +X.
		Box.Rotation = FRotator(-FMath::RadiansToDegrees(FMath::Atan2(Rise, Width)), 0.0, 0.0);
		break;
	}
	default:
		Add(Frame.Min, Frame.Max);
		break;
	}
}

void FDAPartShape::AddMeshes(const FDAStructurePart& Part, const FDAPartRules& Rules, EDAKitFit Fit, const FBox& MeshBounds, TArray<FTransform>& OutTransforms)
{
	using namespace DAPartShapePrivate;
	const FBox Frame = GetFrame(Part, Rules);
	switch (Fit)
	{
	case EDAKitFit::EachBox:
	{
		TArray<FDAShapeBox> Boxes;
		AddBoxes(Part, Rules, Boxes);
		for (const FDAShapeBox& Box : Boxes)
		{
			const FBox Upright(Box.Size * -0.5, Box.Size * 0.5);
			OutTransforms.Add(FitBox(MeshBounds, Upright) * FTransform(Box.Rotation, Box.Middle));
		}
		break;
	}
	case EDAKitFit::ThreeFlights:
	{
		const FVector Size = Frame.GetSize();
		const double Run = Size.X / Flights;
		const double Rise = Size.Z / Flights;
		for (int32 Flight = 0; Flight < Flights; ++Flight)
		{
			const FBox Step(FVector(Frame.Max.X - Run * (Flight + 1), Frame.Min.Y, Frame.Min.Z + Rise * Flight),
				FVector(Frame.Max.X - Run * Flight, Frame.Max.Y, Frame.Min.Z + Rise * (Flight + 1)));
			OutTransforms.Add(FitBox(MeshBounds, Step));
		}
		break;
	}
	default:
		OutTransforms.Add(FitBox(MeshBounds, Frame));
		break;
	}
}

bool FDAPartShape::IsShown(const FDAStructurePart& Part, int32 Index, const FDAStructureLooks& Looks)
{
	using namespace DAPartShapePrivate;
	// Rounded down: the last piece goes up when the work is done.
	const int32 Built = static_cast<int32>(Looks.NumParts) * Looks.ProgressStep / FDAStructureLooks::ProgressSteps;
	if (Looks.State == EDAStructureState::Staked || Index >= Built)
	{
		return false;
	}
	if (Looks.State == EDAStructureState::Ruined)
	{
		return Part.Kind == EDAPartKind::Foundation || (Part.Z == 0 && Part.Kind != EDAPartKind::Roof && Picks(Looks.Seed, Index, 2));
	}
	const bool bHoles = Looks.State == EDAStructureState::Derelict || Looks.IntegrityStep <= FDAStructureLooks::IntegritySteps / 2;
	return !(bHoles && Part.Kind == EDAPartKind::Roof && Picks(Looks.Seed, Index, 4));
}

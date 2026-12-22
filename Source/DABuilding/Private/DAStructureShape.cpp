// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAStructureShape.h"

namespace DAStructureShapePrivate
{
	constexpr double WallThickness = 24.0;
	constexpr double PostThickness = 32.0;
	constexpr double RoofThickness = 28.0;
	constexpr double Eaves = 50.0;
	/** Low enough to walk onto from the ground. */
	constexpr double FloorHeight = 20.0;
	constexpr double DoorWidth = 130.0;
	constexpr double DoorHeight = 220.0;

	/** Progress at which each stage of the work is done. */
	constexpr double FootingDone = 0.2;
	constexpr double FrameDone = 0.45;
	constexpr double WallsDone = 0.75;

	struct FHousePlan
	{
		double HalfX = 0.0;
		double HalfY = 0.0;
		double WallHeight = 0.0;
		double Pitch = 0.0;
		double ChimneySide = 1.0;
		bool bChimney = false;
		bool bStoneWalls = false;
	};

	void Add(TArray<FDAShapeBox>& Out, EDAShapeLook Look, const FVector& Middle, const FVector& Size, const FRotator& Rotation = FRotator::ZeroRotator)
	{
		if (Size.X > 1.0 && Size.Y > 1.0 && Size.Z > 1.0)
		{
			FDAShapeBox& Box = Out.AddDefaulted_GetRef();
			Box.Look = Look;
			Box.Middle = Middle;
			Box.Size = Size;
			Box.Rotation = Rotation;
		}
	}

	/** An upright box standing at Bottom. */
	void AddUpright(TArray<FDAShapeBox>& Out, EDAShapeLook Look, double X, double Y, double Bottom, double SizeX, double SizeY, double Height)
	{
		Add(Out, Look, FVector(X, Y, Bottom + Height * 0.5), FVector(SizeX, SizeY, Height));
	}

	/** How far through the stage from From to To this progress is, 0 to 1. */
	double StageShare(double Progress, double From, double To)
	{
		return FMath::Clamp((Progress - From) / (To - From), 0.0, 1.0);
	}

	FHousePlan MakePlan(const FDAStructureLooks& Looks, const FDAHouseShapeRules& Rules, FRandomStream& Random)
	{
		FHousePlan Plan;
		const auto Half = [&Rules, &Random](double PlotHalf)
		{
			// A plot too small for a yard is built to its edge, less the eaves.
			const double Room = FMath::Max(PlotHalf - FMath::Max(Rules.Yard, Eaves), PlotHalf * 0.5);
			const double Share = FMath::Lerp(Rules.SmallestShare, 1.0, static_cast<double>(Random.FRand()));
			return FMath::Min(Room * Share, Rules.LargestHouse * 0.5);
		};
		Plan.HalfX = Half(Looks.HalfX);
		Plan.HalfY = Half(Looks.HalfY);
		Plan.WallHeight = FMath::Lerp(Rules.LowestWall, Rules.HighestWall, static_cast<double>(Random.FRand()));
		Plan.Pitch = FMath::Lerp(Rules.LowestPitch, Rules.HighestPitch, static_cast<double>(Random.FRand()));
		Plan.bChimney = Random.FRand() < 0.6f;
		Plan.ChimneySide = Random.FRand() < 0.5f ? -1.0 : 1.0;
		Plan.bStoneWalls = Random.FRand() < 0.25f;
		return Plan;
	}

	void AddStakes(TArray<FDAShapeBox>& Out, const FHousePlan& Plan)
	{
		for (const double SideX : { -1.0, 1.0 })
		{
			for (const double SideY : { -1.0, 1.0 })
			{
				AddUpright(Out, EDAShapeLook::Timber, Plan.HalfX * SideX, Plan.HalfY * SideY, -30.0, 10.0, 10.0, 110.0);
			}
		}
		// Lines between the stakes, so the plot reads as claimed from a distance.
		for (const double Side : { -1.0, 1.0 })
		{
			Add(Out, EDAShapeLook::Timber, FVector(Plan.HalfX * Side, 0.0, 60.0), FVector(3.0, Plan.HalfY * 2.0, 3.0));
			Add(Out, EDAShapeLook::Timber, FVector(0.0, Plan.HalfY * Side, 60.0), FVector(Plan.HalfX * 2.0, 3.0, 3.0));
		}
	}

	void AddFooting(TArray<FDAShapeBox>& Out, const FHousePlan& Plan, double Depth, double Share)
	{
		const double Height = (Depth + FloorHeight) * Share;
		AddUpright(Out, EDAShapeLook::Stone, 0.0, 0.0, -Depth, Plan.HalfX * 2.0 + 20.0, Plan.HalfY * 2.0 + 20.0, Height);
	}

	void AddFrame(TArray<FDAShapeBox>& Out, const FHousePlan& Plan, double Share)
	{
		for (const double SideX : { -1.0, 1.0 })
		{
			for (const double SideY : { -1.0, 1.0 })
			{
				AddUpright(Out, EDAShapeLook::Timber, Plan.HalfX * SideX, Plan.HalfY * SideY, FloorHeight, PostThickness, PostThickness, Plan.WallHeight * Share);
			}
		}
		if (Share >= 1.0)
		{
			const double Top = FloorHeight + Plan.WallHeight;
			for (const double Side : { -1.0, 1.0 })
			{
				Add(Out, EDAShapeLook::Timber, FVector(Plan.HalfX * Side, 0.0, Top), FVector(PostThickness, Plan.HalfY * 2.0, PostThickness));
				Add(Out, EDAShapeLook::Timber, FVector(0.0, Plan.HalfY * Side, Top), FVector(Plan.HalfX * 2.0, PostThickness, PostThickness));
			}
		}
	}

	/** Walls rise evenly all round. The front has a doorway in the middle. */
	void AddWalls(TArray<FDAShapeBox>& Out, const FHousePlan& Plan, double Share)
	{
		const EDAShapeLook Look = Plan.bStoneWalls ? EDAShapeLook::Stone : EDAShapeLook::Plaster;
		const double Height = Plan.WallHeight * Share;
		AddUpright(Out, Look, -Plan.HalfX, 0.0, FloorHeight, WallThickness, Plan.HalfY * 2.0, Height);
		AddUpright(Out, Look, 0.0, -Plan.HalfY, FloorHeight, Plan.HalfX * 2.0, WallThickness, Height);
		AddUpright(Out, Look, 0.0, Plan.HalfY, FloorHeight, Plan.HalfX * 2.0, WallThickness, Height);
		const double Beside = Plan.HalfY - DoorWidth * 0.5;
		for (const double Side : { -1.0, 1.0 })
		{
			AddUpright(Out, Look, Plan.HalfX, Side * (DoorWidth * 0.5 + Beside * 0.5), FloorHeight, WallThickness, Beside, Height);
		}
		AddUpright(Out, Look, Plan.HalfX, 0.0, FloorHeight + DoorHeight, WallThickness, DoorWidth, Height - DoorHeight);
	}

	/** Two thatched slopes with the ridge along the longer side, closed gables, and holes if it has been let go. */
	void AddRoof(TArray<FDAShapeBox>& Out, const FHousePlan& Plan, double Share, bool bHoles)
	{
		const bool bRidgeAlongX = Plan.HalfX >= Plan.HalfY;
		const double Across = bRidgeAlongX ? Plan.HalfY : Plan.HalfX;
		const double Along = bRidgeAlongX ? Plan.HalfX : Plan.HalfY;
		const double Slope = FMath::DegreesToRadians(Plan.Pitch);
		const double Rise = Across * FMath::Tan(Slope);
		const double Top = FloorHeight + Plan.WallHeight;
		const auto Place = [bRidgeAlongX](double AlongAt, double AcrossAt, double Z)
		{
			return bRidgeAlongX ? FVector(AlongAt, AcrossAt, Z) : FVector(AcrossAt, AlongAt, Z);
		};
		const auto Extent = [bRidgeAlongX](double AlongSize, double AcrossSize, double Z)
		{
			return bRidgeAlongX ? FVector(AlongSize, AcrossSize, Z) : FVector(AcrossSize, AlongSize, Z);
		};

		// Gables in three steps, hidden under the slopes.
		constexpr int32 GableSteps = 3;
		const EDAShapeLook GableLook = Plan.bStoneWalls ? EDAShapeLook::Stone : EDAShapeLook::Plaster;
		for (const double End : { -1.0, 1.0 })
		{
			for (int32 Step = 0; Step < GableSteps; ++Step)
			{
				const double StepHeight = Rise / GableSteps;
				const double Width = 2.0 * Across * (1.0 - static_cast<double>(Step + 1) / GableSteps) + Across * 0.1;
				Add(Out, GableLook, Place(End * Along, 0.0, Top + StepHeight * (Step + 0.5)), Extent(WallThickness, Width, StepHeight));
			}
		}
		Add(Out, EDAShapeLook::Timber, Place(0.0, 0.0, Top + Rise), Extent(Along * 2.0 + Eaves, PostThickness, PostThickness));

		// Slopes are laid in strips along the ridge: how many are up shows the work, and missing ones are holes.
		constexpr int32 Strips = 5;
		const double FullLength = Along * 2.0 + Eaves * 2.0;
		const double StripLength = FullLength / Strips;
		const double SlopeLength = Across / FMath::Cos(Slope) + Eaves;
		const int32 Laid = FMath::RoundToInt32(Share * Strips);
		for (const double Side : { -1.0, 1.0 })
		{
			for (int32 Strip = 0; Strip < Laid; ++Strip)
			{
				if (bHoles && ((Side > 0.0 && Strip == 1) || (Side < 0.0 && Strip == 3)))
				{
					continue;
				}
				// Measured down the slope from the ridge.
				const double Down = SlopeLength * 0.5;
				const double AcrossAt = Side * Down * FMath::Cos(Slope);
				const double Z = Top + Rise - Down * FMath::Sin(Slope) + RoofThickness * 0.5;
				const double AlongAt = -FullLength * 0.5 + StripLength * (Strip + 0.5);
				// Unreal: positive roll lowers +Y, positive pitch raises +X.
				const FRotator Tilt = bRidgeAlongX ? FRotator(0.0, 0.0, Side * Plan.Pitch) : FRotator(-Side * Plan.Pitch, 0.0, 0.0);
				Add(Out, EDAShapeLook::Thatch, Place(AlongAt, AcrossAt, Z), Extent(StripLength, SlopeLength, RoofThickness), Tilt);
			}
		}
	}

	void AddChimney(TArray<FDAShapeBox>& Out, const FHousePlan& Plan)
	{
		const double Rise = FMath::Min(Plan.HalfX, Plan.HalfY) * FMath::Tan(FMath::DegreesToRadians(Plan.Pitch));
		// Against the back wall, inside the house.
		AddUpright(Out, EDAShapeLook::Stone, -Plan.HalfX + 45.0, Plan.ChimneySide * Plan.HalfY * 0.4, FloorHeight, 70.0, 90.0, Plan.WallHeight + Rise + 60.0);
	}

	void AddDoorBoards(TArray<FDAShapeBox>& Out, const FHousePlan& Plan)
	{
		for (int32 Board = 0; Board < 3; ++Board)
		{
			const double Tilt = Board == 1 ? -9.0 : 7.0;
			Add(Out, EDAShapeLook::Timber, FVector(Plan.HalfX + WallThickness * 0.5 + 3.0, 0.0, FloorHeight + 50.0 + 65.0 * Board),
				FVector(6.0, DoorWidth + 50.0, 24.0), FRotator(0.0, 0.0, Tilt));
		}
	}

	void AddRuin(TArray<FDAShapeBox>& Out, const FHousePlan& Plan, FRandomStream& Random)
	{
		const EDAShapeLook Look = Plan.bStoneWalls ? EDAShapeLook::Stone : EDAShapeLook::Plaster;
		constexpr int32 Stumps = 4;
		const auto Stump = [&](double X, double Y, double SizeX, double SizeY)
		{
			AddUpright(Out, Look, X, Y, FloorHeight, SizeX, SizeY, Plan.WallHeight * Random.FRandRange(0.1f, 0.6f));
		};
		for (int32 Index = 0; Index < Stumps; ++Index)
		{
			const double At = -1.0 + (Index + 0.5) * 2.0 / Stumps;
			Stump(-Plan.HalfX, At * Plan.HalfY, WallThickness, Plan.HalfY * 2.0 / Stumps);
			Stump(At * Plan.HalfX, -Plan.HalfY, Plan.HalfX * 2.0 / Stumps, WallThickness);
			Stump(At * Plan.HalfX, Plan.HalfY, Plan.HalfX * 2.0 / Stumps, WallThickness);
			if (Index == 0 || Index == Stumps - 1)
			{
				Stump(Plan.HalfX, At * Plan.HalfY, WallThickness, Plan.HalfY * 2.0 / Stumps);
			}
		}
		for (int32 Index = 0; Index < 8; ++Index)
		{
			const double X = Plan.HalfX * Random.FRandRange(-0.8f, 0.8f);
			const double Y = Plan.HalfY * Random.FRandRange(-0.8f, 0.8f);
			const double Size = Random.FRandRange(30.f, 90.f);
			Add(Out, Index % 3 == 0 ? EDAShapeLook::Timber : EDAShapeLook::Stone, FVector(X, Y, FloorHeight + Size * 0.2),
				Index % 3 == 0 ? FVector(Size * 3.0, 20.0, 20.0) : FVector(Size, Size * 0.8, Size * 0.6),
				FRotator(0.0, Random.FRandRange(0.f, 360.f), 0.0));
		}
	}
}

FDAStructureLooks FDAStructureLooks::From(const FDAStructureView& View, int32 InNumParts)
{
	FDAStructureLooks Looks;
	Looks.Id = View.Id.Value;
	Looks.Purpose = View.Request.Purpose;
	Looks.Style = View.Request.Style;
	// The id is mixed in so two houses asked for with the same seed still differ. Written out rather than using engine
	// hashes, which may change between engine versions and would reshape every standing house.
	uint64 Mixed = static_cast<uint64>(View.Request.Seed) * 0x9E3779B97F4A7C15ull + static_cast<uint64>(View.Id.Value) * 0xC2B2AE3D27D4EB4Full;
	Mixed ^= Mixed >> 29;
	Looks.Seed = static_cast<int32>(static_cast<uint32>(Mixed ^ (Mixed >> 32)));
	Looks.State = View.State;
	// Rounded down, so only a finished building shows as finished.
	Looks.ProgressStep = static_cast<uint8>(FMath::Clamp(FMath::FloorToInt32(View.Progress * ProgressSteps), 0, ProgressSteps));
	Looks.IntegrityStep = static_cast<uint8>(FMath::Clamp(FMath::CeilToInt32(View.Integrity / 100.f * IntegritySteps), 0, IntegritySteps));
	Looks.HalfX = static_cast<uint16>(FMath::Clamp(FMath::FloorToInt32(View.Request.PlotHalfExtent.X), 0, 65535));
	Looks.HalfY = static_cast<uint16>(FMath::Clamp(FMath::FloorToInt32(View.Request.PlotHalfExtent.Y), 0, 65535));
	Looks.NumParts = static_cast<uint16>(FMath::Clamp(InNumParts, 0, 65535));
	return Looks;
}

bool FDAStructureLooks::operator==(const FDAStructureLooks& Other) const
{
	return Id == Other.Id && Purpose == Other.Purpose && Style == Other.Style && Seed == Other.Seed && State == Other.State
		&& ProgressStep == Other.ProgressStep && IntegrityStep == Other.IntegrityStep && HalfX == Other.HalfX && HalfY == Other.HalfY
		&& NumParts == Other.NumParts;
}

void FDAStructureShape::MakePlotStakes(const FDAStructureLooks& Looks, TArray<FDAShapeBox>& OutBoxes)
{
	using namespace DAStructureShapePrivate;
	OutBoxes.Reset();
	// Half a stake in from the edge.
	FHousePlan Plot;
	Plot.HalfX = Looks.HalfX - 5.0;
	Plot.HalfY = Looks.HalfY - 5.0;
	AddStakes(OutBoxes, Plot);
}

void FDAStructureShape::MakeHouse(const FDAStructureLooks& Looks, const FDAHouseShapeRules& Rules, TArray<FDAShapeBox>& OutBoxes)
{
	using namespace DAStructureShapePrivate;
	OutBoxes.Reset();
	FRandomStream Random(Looks.Seed);
	const FHousePlan Plan = MakePlan(Looks, Rules, Random);

	if (Looks.State == EDAStructureState::Staked)
	{
		AddStakes(OutBoxes, Plan);
		return;
	}
	if (Looks.State == EDAStructureState::Ruined)
	{
		AddFooting(OutBoxes, Plan, Rules.FootingDepth, 1.0);
		AddRuin(OutBoxes, Plan, Random);
		return;
	}

	const double Progress = static_cast<double>(Looks.ProgressStep) / FDAStructureLooks::ProgressSteps;
	if (Progress < FootingDone)
	{
		AddStakes(OutBoxes, Plan);
	}
	AddFooting(OutBoxes, Plan, Rules.FootingDepth, StageShare(Progress, 0.0, FootingDone));
	if (Progress > FootingDone)
	{
		AddFrame(OutBoxes, Plan, StageShare(Progress, FootingDone, FrameDone));
	}
	if (Progress > FrameDone)
	{
		AddWalls(OutBoxes, Plan, StageShare(Progress, FrameDone, WallsDone));
	}
	if (Progress > WallsDone)
	{
		const bool bHoles = Looks.State == EDAStructureState::Derelict || Looks.IntegrityStep <= FDAStructureLooks::IntegritySteps / 2;
		AddRoof(OutBoxes, Plan, StageShare(Progress, WallsDone, 1.0), bHoles);
		if (Plan.bChimney)
		{
			AddChimney(OutBoxes, Plan);
		}
		if (Looks.State == EDAStructureState::Derelict)
		{
			AddDoorBoards(OutBoxes, Plan);
		}
	}
}

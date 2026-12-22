// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for how pieces are sent, where they stand and when they show, and for the test castle. No world, no assets.
// Run: Automation RunTests DA.Building

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DAPartList.h"
#include "DAPartShape.h"
#include "DAStructureParts.h"
#include "DATestCastle.h"

namespace DAPartTests
{
	FDAStructurePart MakePart(EDAPartKind Kind, int32 X = 0, int32 Y = 0, int32 Z = 0, int32 Turn = 0, EDAPartMaterial Material = EDAPartMaterial::Stone)
	{
		FDAStructurePart Part;
		Part.Kind = Kind;
		Part.Material = Material;
		Part.X = static_cast<int8>(X);
		Part.Y = static_cast<int8>(Y);
		Part.Z = static_cast<int8>(Z);
		Part.Turn = static_cast<uint8>(Turn);
		return Part;
	}

	bool IsNear(const FVector& A, const FVector& B, double Slack = 0.01)
	{
		return FMath::Abs(A.X - B.X) <= Slack && FMath::Abs(A.Y - B.Y) <= Slack && FMath::Abs(A.Z - B.Z) <= Slack;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPartListTest, "DA.Building.Pieces.Sending", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDAPartListTest::RunTest(const FString& Parameters)
{
	using namespace DAPartTests;
	bool bSame = true;
	for (int32 Kind = 0; Kind < static_cast<int32>(EDAPartKind::Count); ++Kind)
	{
		for (int32 Material = 0; Material < static_cast<int32>(EDAPartMaterial::Count); ++Material)
		{
			for (int32 Turn = 0; Turn < 4; ++Turn)
			{
				const FDAStructurePart Sent = MakePart(static_cast<EDAPartKind>(Kind), -128 + Kind, 127 - Turn, Material * 40, Turn, static_cast<EDAPartMaterial>(Material));
				FDAStructurePart Got;
				bSame &= FDAPartList::Unpack(FDAPartList::Pack(Sent), Got) && Got.Kind == Sent.Kind && Got.Material == Sent.Material
					&& Got.Turn == Sent.Turn && Got.X == Sent.X && Got.Y == Sent.Y && Got.Z == Sent.Z;
			}
		}
	}
	TestTrue(TEXT("Every kind, material and turn survives, far corners included"), bSame);

	TArray<FDAStructurePart> Parts;
	for (int32 Index = 0; Index < FDAPartList::PiecesPerChunk + 3; ++Index)
	{
		Parts.Add(MakePart(EDAPartKind::Wall, Index % 100, Index / 100));
		Parts[Index].BuildOrder = 1;
	}
	Parts[5].BuildOrder = 0;
	TArray<FDAPartChunk> Chunks;
	FDAPartList::Pack(Parts, Chunks);
	TestTrue(TEXT("Split into full chunks and a rest"), Chunks.Num() == 2 && Chunks[0].Pieces.Num() == FDAPartList::PiecesPerChunk && Chunks[1].Pieces.Num() == 3);
	TArray<FDAStructurePart> Got;
	FDAPartList::Unpack(Chunks, Got);
	TestEqual(TEXT("All arrive"), Got.Num(), Parts.Num());
	TestTrue(TEXT("Lowest build order first, the rest as given"), Got[0].X == 5 && Got[1].X == 0 && Got[5].X == 4 && Got[6].X == 6);

	Chunks[1].Pieces[1] = 0xFFFFFFFFu;
	FDAPartList::Unpack(Chunks, Got);
	TestEqual(TEXT("A list with an unknown piece is dropped whole"), Got.Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPartShapeTest, "DA.Building.Pieces.Shape", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDAPartShapeTest::RunTest(const FString& Parameters)
{
	using namespace DAPartTests;
	const FDAPartRules Rules;

	bool bInside = true;
	for (int32 Kind = 0; Kind < static_cast<int32>(EDAPartKind::Count); ++Kind)
	{
		const FDAStructurePart Part = MakePart(static_cast<EDAPartKind>(Kind));
		const FBox Frame = FDAPartShape::GetFrame(Part, Rules);
		TArray<FDAShapeBox> Boxes;
		FDAPartShape::AddBoxes(Part, Rules, Boxes);
		bInside &= Boxes.Num() > 0;
		for (const FDAShapeBox& Box : Boxes)
		{
			// A tilted roof has thickness to either side of its slope.
			const double Slack = Part.Kind == EDAPartKind::Roof ? 30.0 : 0.01;
			const FTransform Placed(Box.Rotation, Box.Middle);
			for (int32 Corner = 0; Corner < 8; ++Corner)
			{
				const FVector At = Placed.TransformPosition(FVector((Corner & 1 ? 0.5 : -0.5) * Box.Size.X, (Corner & 2 ? 0.5 : -0.5) * Box.Size.Y, (Corner & 4 ? 0.5 : -0.5) * Box.Size.Z));
				bInside &= At.X >= Frame.Min.X - Slack && At.X <= Frame.Max.X + Slack && At.Y >= Frame.Min.Y - Slack && At.Y <= Frame.Max.Y + Slack
					&& At.Z >= Frame.Min.Z - Slack && At.Z <= Frame.Max.Z + Slack;
			}
		}
	}
	TestTrue(TEXT("Every kind has boxes, inside its own space"), bInside);

	const FVector FromOneSide = FDAPartShape::GetPlace(MakePart(EDAPartKind::Wall, 2, 1, 1, 0), Rules).TransformPosition(FVector::ZeroVector);
	const FVector FromTheOther = FDAPartShape::GetPlace(MakePart(EDAPartKind::Wall, 3, 1, 1, 2), Rules).TransformPosition(FVector::ZeroVector);
	TestTrue(TEXT("A wall is in the same place seen from either cell"), IsNear(FromOneSide, FromTheOther) && IsNear(FromOneSide, FVector(750.0, 300.0, 300.0)));

	TArray<FDAShapeBox> Door;
	FDAPartShape::AddBoxes(MakePart(EDAPartKind::Doorway), Rules, Door);
	bool bOpen = true;
	for (const FDAShapeBox& Box : Door)
	{
		// A character is 84 cm wide and 192 cm tall.
		bOpen &= FMath::Abs(Box.Middle.Y) - Box.Size.Y * 0.5 >= 42.0 || Box.Middle.Z - Box.Size.Z * 0.5 >= 202.0;
	}
	TestTrue(TEXT("A character fits through a doorway"), bOpen);

	// A slope leans the same way as a box and as a kit mesh, whose low side is its +Y.
	const FDAStructurePart Roof = MakePart(EDAPartKind::Roof, 0, 0, 1, 1);
	const FTransform RoofPlace = FDAPartShape::GetPlace(Roof, Rules);
	TArray<FDAShapeBox> Slope;
	FDAPartShape::AddBoxes(Roof, Rules, Slope);
	const FVector LowEdge = (FTransform(Slope[0].Rotation, Slope[0].Middle) * RoofPlace).TransformPosition(FVector(Slope[0].Size.X * 0.5, 0.0, 0.0));
	TestTrue(TEXT("The low edge is where Turn points, on top of the wall"), IsNear(LowEdge, FVector(0.0, 150.0, 300.0)));
	const FBox KitRoof(FVector(0.0, -300.0, -10.0), FVector(300.0, 0.0, 320.0));
	TArray<FTransform> Copies;
	FDAPartShape::AddMeshes(Roof, Rules, EDAKitFit::Piece, KitRoof, Copies);
	const FVector KitLow = (Copies[0] * RoofPlace).TransformPosition(FVector(150.0, 0.0, -10.0));
	TestTrue(TEXT("...for the kit too, whatever its pivot"), Copies.Num() == 1 && IsNear(KitLow, FVector(0.0, 150.0, 290.0)));

	const FDAStructurePart Stairs = MakePart(EDAPartKind::Stairs);
	Copies.Reset();
	FDAPartShape::AddMeshes(Stairs, Rules, EDAKitFit::ThreeFlights, FBox(FVector(0.0, -150.0, 0.0), FVector(108.0, 0.0, 100.0)), Copies);
	TestTrue(TEXT("Three flights, up from the front"), Copies.Num() == 3
		&& IsNear(Copies[0].TransformPosition(FVector(54.0, 0.0, 0.0)), FVector(150.0, 0.0, 10.0))
		&& IsNear(Copies[2].TransformPosition(FVector(54.0, -150.0, 100.0)), FVector(-150.0, 0.0, 310.0)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPartShownTest, "DA.Building.Pieces.Shown", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDAPartShownTest::RunTest(const FString& Parameters)
{
	TArray<FDAStructurePart> Parts;
	FDATestCastle::Make(3000, Parts);
	FDAStructureLooks Looks;
	Looks.Seed = 77;
	Looks.NumParts = static_cast<uint16>(Parts.Num());
	const auto Count = [&](EDAStructureState State, int32 Step, bool bRoofsOnly = false)
	{
		Looks.State = State;
		Looks.ProgressStep = static_cast<uint8>(Step);
		int32 Num = 0;
		for (int32 Index = 0; Index < Parts.Num(); ++Index)
		{
			Num += (!bRoofsOnly || Parts[Index].Kind == EDAPartKind::Roof) && FDAPartShape::IsShown(Parts[Index], Index, Looks) ? 1 : 0;
		}
		return Num;
	};
	TestEqual(TEXT("Nothing while staked"), Count(EDAStructureState::Staked, 0), 0);
	TestEqual(TEXT("Half way up"), Count(EDAStructureState::Building, 10), 1500);
	TestEqual(TEXT("Whole when finished"), Count(EDAStructureState::Standing, 20), 3000);
	const int32 Roofs = Count(EDAStructureState::Standing, 20, true);
	const int32 Left = Count(EDAStructureState::Derelict, 20, true);
	TestTrue(TEXT("An abandoned one has holes in the roof"), Left < Roofs && Left > Roofs / 2);
	TestEqual(TEXT("...and nowhere else"), Count(EDAStructureState::Derelict, 20), 3000 - (Roofs - Left));

	TArray<FDAStructurePart> Ruin;
	Looks.State = EDAStructureState::Ruined;
	for (int32 Index = 0; Index < Parts.Num(); ++Index)
	{
		if (FDAPartShape::IsShown(Parts[Index], Index, Looks))
		{
			Ruin.Add(Parts[Index]);
		}
	}
	TArray<int32> Hanging;
	FDAStructureParts::FindUnsupported(Ruin, FDAPartRules(), Hanging);
	TestTrue(TEXT("A ruin leaves something, and nothing in the air"), Ruin.Num() > 500 && Ruin.Num() < 1500 && Hanging.Num() == 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDATestCastleTest, "DA.Building.Pieces.TestCastle", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDATestCastleTest::RunTest(const FString& Parameters)
{
	const FDAPartRules Rules;
	const double Half = (FDATestCastle::HalfCells + 0.5) * Rules.CellSize;
	TArray<FDAStructurePart> Parts;
	FString Reason;
	bool bAllStand = true;
	for (const int32 Count : { 0, 1, 500, 1191, 2000, 100000 })
	{
		FDATestCastle::Make(Count, Parts);
		bAllStand &= Parts.Num() <= Count && FDAStructureParts::Validate(Parts, FVector2D(Half, Half), Rules, &Reason);
	}
	TestTrue(TEXT("A castle of any size stands"), bAllStand);
	FDATestCastle::Make(3000, Parts);
	TestEqual(TEXT("Three thousand pieces"), Parts.Num(), 3000);
	TestTrue(TEXT("...that the rules accept"), FDAStructureParts::Validate(Parts, FVector2D(Half, Half), Rules, &Reason));
	return true;
}

#endif

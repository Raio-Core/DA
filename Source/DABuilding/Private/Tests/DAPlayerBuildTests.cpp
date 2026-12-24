// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for building by hand: single pieces, upkeep, aiming and the bookkeeping of what is drawn. No world, no assets.
// Run: Automation RunTests DA.Building

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DABuildAim.h"
#include "DABuildPreview.h"
#include "DABuildTypes.h"
#include "DAPartList.h"
#include "DAPartShape.h"
#include "DAPieceCopies.h"
#include "DAStructureLedger.h"
#include "DAStructurePersistence.h"
#include "DAStructureSettings.h"

namespace DAPlayerBuildTests
{
	constexpr int64 Day = 86400;

	FDAStructurePart MakePart(EDAPartKind Kind, int32 X, int32 Y, int32 Z, int32 Turn = 0, EDAPartMaterial Material = EDAPartMaterial::Timber)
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

	FDAStructureId Stake(FDAStructureLedger& Ledger, const TCHAR* Key = TEXT("Plot"), double X = 0.0)
	{
		FDAStructureRequest Request;
		Request.CallerKey = Key;
		Request.Purpose = TEXT("Homestead");
		Request.OwnerKind = EDAStructureOwnerKind::Player;
		Request.OwnerKey = TEXT("Someone");
		Request.Transform = FTransform(FVector(X, 0.0, 0.0));
		Request.PlotHalfExtent = FVector2D(1600.0, 1600.0);
		FDAStructureId Id;
		Ledger.RequestStructure(Request, 0.0, Id);
		return Id;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPlayerPiecesTest, "DA.Building.Player.Pieces", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDAPlayerPiecesTest::RunTest(const FString& Parameters)
{
	using namespace DAPlayerBuildTests;
	FDAStructureLedger Ledger;
	const FDAStructureId Id = Stake(Ledger);
	const FDAStructurePart Base = MakePart(EDAPartKind::Foundation, 0, 0, 0);
	const FDAStructurePart Wall = MakePart(EDAPartKind::Wall, 0, 0, 0, 0);
	const FDAStructurePart Upper = MakePart(EDAPartKind::Wall, 0, 0, 1, 0);
	const auto Add = [&](const FDAStructurePart& Part) { EDAPartProblem Problem = EDAPartProblem::None; Ledger.AddPart(Id, Part, 5.0, &Problem); return Problem; };
	const auto Remove = [&](const FDAStructurePart& Part) { EDAPartProblem Problem = EDAPartProblem::None; Ledger.RemovePart(Id, FDAPartList::Pack(Part), 6.0, &Problem); return Problem; };

	TestTrue(TEXT("The first piece goes up"), Add(Base) == EDAPartProblem::None);
	TestTrue(TEXT("...and the plot stands"), Ledger.Find(Id)->View.State == EDAStructureState::Standing && Ledger.Find(Id)->View.Progress == 1.f);
	TestTrue(TEXT("Same place twice"), Add(Base) == EDAPartProblem::Taken);
	TestTrue(TEXT("In the air"), Add(Upper) == EDAPartProblem::NoSupport);
	TestTrue(TEXT("Beyond the plot"), Add(MakePart(EDAPartKind::Foundation, 5, 0, 0)) == EDAPartProblem::OutsidePlot);
	TestTrue(TEXT("A foundation upstairs"), Add(MakePart(EDAPartKind::Foundation, 1, 0, 1)) == EDAPartProblem::BadStorey);
	TestTrue(TEXT("The same wall from its other side"), Add(Wall) == EDAPartProblem::None && Add(MakePart(EDAPartKind::Wall, 1, 0, 0, 2)) == EDAPartProblem::Taken);
	TestTrue(TEXT("A wall holds the next one"), Add(Upper) == EDAPartProblem::None);
	TestEqual(TEXT("Three pieces counted"), Ledger.GetNumParts(), 3);

	TestTrue(TEXT("What holds others stays"), Remove(Wall) == EDAPartProblem::HoldsOthers);
	TestTrue(TEXT("What is not there"), Remove(MakePart(EDAPartKind::Roof, 0, 0, 1)) == EDAPartProblem::NotFound);
	TestTrue(TEXT("From the top down"), Remove(Upper) == EDAPartProblem::None && Remove(Wall) == EDAPartProblem::None && Remove(Base) == EDAPartProblem::None);
	TestTrue(TEXT("An empty plot is staked again"), Ledger.Find(Id)->View.State == EDAStructureState::Staked && Ledger.GetNumParts() == 0);
	TestTrue(TEXT("...and can be given up"), Ledger.Clear(Id) == EDAStructureResult::Ok);
	TestTrue(TEXT("Nothing goes on a plot that is gone"), Ledger.AddPart(Id, Base, 7.0) == EDAStructureResult::UnknownStructure);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPlayerPieceStatesTest, "DA.Building.Player.StatesAndLimits", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDAPlayerPieceStatesTest::RunTest(const FString& Parameters)
{
	using namespace DAPlayerBuildTests;
	FDAStructureLedger Ledger;
	Ledger.Limits.MaxPartsByPurpose.Add(TEXT("Homestead"), 3);
	const FDAStructureId Id = Stake(Ledger);
	for (int32 X = 0; X < 3; ++X)
	{
		Ledger.AddPart(Id, MakePart(EDAPartKind::Foundation, X, 0, 0), 1.0);
	}
	TestTrue(TEXT("The piece limit holds"), Ledger.AddPart(Id, MakePart(EDAPartKind::Foundation, 3, 0, 0), 1.0) == EDAStructureResult::LimitReached);

	Ledger.RemovePart(Id, FDAPartList::Pack(MakePart(EDAPartKind::Foundation, 0, 0, 0)), 2.0);
	const TArray<FDAStructurePart>& Parts = Ledger.Find(Id)->Parts;
	TestTrue(TEXT("The last piece fills the gap, the rest stay put"), Parts.Num() == 2 && Parts[0].X == 2 && Parts[1].X == 1);
	TestTrue(TEXT("Order still grows"), Parts[0].BuildOrder < Parts[1].BuildOrder);

	Ledger.SetState(Id, EDAStructureState::Derelict, 3.0);
	TestTrue(TEXT("Nobody builds on a boarded-up house"), Ledger.AddPart(Id, MakePart(EDAPartKind::Foundation, 0, 0, 0), 4.0) == EDAStructureResult::BadStateChange);
	TestTrue(TEXT("...or takes it apart"), Ledger.RemovePart(Id, FDAPartList::Pack(Parts[0]), 4.0) == EDAStructureResult::BadStateChange);

	const FDAStructureId House = Stake(Ledger, TEXT("House"), 9000.0);
	Ledger.SetProgress(House, 1.f, 5.0);
	TestTrue(TEXT("A plain house takes no pieces"), Ledger.AddPart(House, MakePart(EDAPartKind::Foundation, 0, 0, 0), 6.0) == EDAStructureResult::BadStateChange);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPlayerUpkeepTest, "DA.Building.Player.Upkeep", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDAPlayerUpkeepTest::RunTest(const FString& Parameters)
{
	using namespace DAPlayerBuildTests;
	const FDAUpkeepRules Rules;
	const int64 Paid = 1000 * Day;
	TestEqual(TEXT("Nothing owed while paid"), Rules.GetWeeksOwed(Paid, Paid - 1), 0);
	TestEqual(TEXT("One week as soon as it runs out"), Rules.GetWeeksOwed(Paid, Paid), 1);
	TestEqual(TEXT("...but none missed yet"), Rules.GetWeeksMissed(Paid, Paid + 7 * Day - 1), 0);
	TestEqual(TEXT("Two missed after two weeks"), Rules.GetWeeksMissed(Paid, Paid + 14 * Day), 2);
	TestEqual(TEXT("...three to pay"), Rules.GetWeeksToPay(Paid, Paid + 14 * Day), 3);
	TestEqual(TEXT("A week ahead"), Rules.GetWeeksToPay(Paid, Paid - Day), 1);
	TestEqual(TEXT("Not further than allowed"), Rules.GetWeeksToPay(Paid, Paid - 27 * Day), 0);
	TestEqual(TEXT("No upkeep, nothing owed"), Rules.GetWeeksOwed(0, Paid), 0);

	FDAStructureLedger Ledger;
	const FDAStructureId Id = Stake(Ledger);
	const FDAStructureId Free = Stake(Ledger, TEXT("Free"), 9000.0);
	Ledger.SetUpkeepPaidUntil(Id, Paid);
	Ledger.AdvanceUpkeepClock(Paid - 1000, 300);
	Ledger.AdvanceUpkeepClock(Paid - 800, 300);
	TestEqual(TEXT("Normal running gives nothing back"), Ledger.Find(Id)->View.UpkeepPaidUntil, Paid);
	Ledger.AdvanceUpkeepClock(Paid - 800 + 5 * Day, 300);
	TestEqual(TEXT("Five days of downtime are given back"), Ledger.Find(Id)->View.UpkeepPaidUntil, Paid + 5 * Day);
	TestEqual(TEXT("Plots without upkeep stay without"), Ledger.Find(Free)->View.UpkeepPaidUntil, static_cast<int64>(0));
	TestTrue(TEXT("No negative times"), Ledger.SetUpkeepPaidUntil(Id, -1) == EDAStructureResult::BadRequest);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPlayerSaveTest, "DA.Building.Player.Saving", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDAPlayerSaveTest::RunTest(const FString& Parameters)
{
	using namespace DAPlayerBuildTests;
	FDAStructureLedger Ledger;
	const FDAStructureId Id = Stake(Ledger);
	Ledger.AddPart(Id, MakePart(EDAPartKind::Foundation, 0, 0, 0), 1.0);
	Ledger.SetUpkeepPaidUntil(Id, 123456);
	Ledger.AdvanceUpkeepClock(777, 300);
	TArray<uint8> Data;
	DAStructurePersistence::Write(Ledger, Data);

	TArray<FDAStructureRecord> Records;
	int64 NextId = 0;
	int64 Clock = 0;
	FString Error;
	TestTrue(TEXT("Reads back"), DAStructurePersistence::Read(DAStructurePersistence::SectionVersion, Data, Records, NextId, Error, &Clock));
	TestTrue(TEXT("Paid time and clock survive"), Records.Num() == 1 && Records[0].View.UpkeepPaidUntil == 123456 && Clock == 777);
	FDAStructureLedger Loaded;
	Loaded.Restore(MoveTemp(Records), NextId, Clock);
	TestTrue(TEXT("Building goes on after a restart"), Loaded.AddPart(Id, MakePart(EDAPartKind::Wall, 0, 0, 0), 2.0) == EDAStructureResult::Ok);

	// Version 1 had neither the clock (after the next id) nor the paid time (before the count of the one 9-byte piece).
	TArray<uint8> Old = Data;
	Old.RemoveAt(Old.Num() - 9 - 4 - 8, 8);
	Old.RemoveAt(8, 8);
	Records.Reset();
	Clock = -1;
	TestTrue(TEXT("Saves from before upkeep still load"), DAStructurePersistence::Read(1, Old, Records, NextId, Error, &Clock));
	TestTrue(TEXT("...with no upkeep"), Records.Num() == 1 && Records[0].View.UpkeepPaidUntil == 0 && Records[0].Parts.Num() == 1 && Clock == 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPieceCopiesTest, "DA.Building.Player.Copies", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDAPieceCopiesTest::RunTest(const FString& Parameters)
{
	// Two pretend meshes. Each copy remembers the piece it was drawn for, as an instance would its place.
	TArray<uint32> Drawn[2];
	FDAPieceCopies Copies;
	FRandomStream Random(7);
	TMap<uint32, TPair<int32, int32>> Expected;
	bool bSame = true;
	for (uint32 Step = 1; Step <= 400; ++Step)
	{
		if (Expected.Num() == 0 || Random.FRand() < 0.6f)
		{
			const TPair<int32, int32> Counts(Random.RandRange(0, 3), Random.RandRange(1, 2));
			for (int32 Mesh = 0; Mesh < 2; ++Mesh)
			{
				const int32 Count = Mesh == 0 ? Counts.Key : Counts.Value;
				Copies.Add(Step, Mesh, Count);
				for (int32 Copy = 0; Copy < Count; ++Copy)
				{
					Drawn[Mesh].Add(Step);
				}
			}
			Expected.Add(Step, Counts);
		}
		else
		{
			TArray<uint32> Pieces;
			Expected.GetKeys(Pieces);
			const uint32 Piece = Pieces[Random.RandRange(0, Pieces.Num() - 1)];
			Copies.Remove(Piece, [&](int32 Mesh, int32 Index, int32 Last)
			{
				bSame &= Last == Drawn[Mesh].Num() - 1 && Drawn[Mesh][Index] == Piece;
				Drawn[Mesh][Index] = Drawn[Mesh][Last];
				Drawn[Mesh].Pop();
			});
			Expected.Remove(Piece);
		}
		bSame &= Copies.NumPieces() == Expected.Num() && Copies.NumCopies(0) == Drawn[0].Num() && Copies.NumCopies(1) == Drawn[1].Num();
	}
	for (const TPair<uint32, TPair<int32, int32>>& Pair : Expected)
	{
		const uint32 Piece = Pair.Key;
		const auto CountIn = [Piece](const TArray<uint32>& Mesh) { int32 Count = 0; for (const uint32 Copy : Mesh) { Count += Copy == Piece ? 1 : 0; } return Count; };
		bSame &= CountIn(Drawn[0]) == Pair.Value.Key && CountIn(Drawn[1]) == Pair.Value.Value;
	}
	TestTrue(TEXT("Only the copies of the piece taken out go"), bSame);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDABuildAimTest, "DA.Building.Player.Aim", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDABuildAimTest::RunTest(const FString& Parameters)
{
	using namespace DAPlayerBuildTests;
	const FDAPartRules Rules;
	const FVector2D Plot(1600.0, 1600.0);
	const EDAPartMaterial Timber = EDAPartMaterial::Timber;

	FDAStructurePart Part = FDABuildAim::GetPartAt(FVector(420.0, 10.0, 5.0), EDAPartKind::Wall, Timber, 0, Rules);
	TestTrue(TEXT("A wall goes to the nearest edge"), Part.X == 1 && Part.Y == 0 && Part.Z == 0 && Part.Turn == 0);
	const FDAStructurePart Turned = FDABuildAim::GetPartAt(FVector(420.0, 10.0, 5.0), EDAPartKind::Wall, Timber, 1, Rules);
	TestTrue(TEXT("Turned, it is the same edge facing the other way"), Turned.X == 2 && Turned.Turn == 2 && FDAStructureParts::GetSlot(Turned) == FDAStructureParts::GetSlot(Part));
	Part = FDABuildAim::GetPartAt(FVector(-290.0, 0.0, 290.0), EDAPartKind::Roof, Timber, 3, Rules);
	TestTrue(TEXT("A roof goes on the nearest level, turned as asked"), Part.X == -1 && Part.Z == 1 && Part.Turn == 3);

	TArray<FDAStructurePart> Parts = { MakePart(EDAPartKind::Foundation, 0, 0, 0) };
	TestTrue(TEXT("Ground beside a foundation"), FDABuildAim::Pick(FVector(300.0, 0.0, 170.0), FVector(300.0, 0.0, 0.0), 450.0, EDAPartKind::Foundation, Timber, 0, Parts, Plot, Rules, Part)
		== EDAPartProblem::None && Part.X == 1);
	TestTrue(TEXT("Looking at what is there, it snaps to the free place in front"), FDABuildAim::Pick(FVector(900.0, 0.0, 100.0), FVector(100.0, 0.0, 10.0), 450.0,
		EDAPartKind::Foundation, Timber, 0, Parts, Plot, Rules, Part) == EDAPartProblem::None && Part.X == 1);
	TestTrue(TEXT("With no free place the reason is told"), FDABuildAim::Pick(FVector(0.0, 0.0, 170.0), FVector(0.0, 0.0, 10.0), 450.0, EDAPartKind::Foundation, Timber, 0,
		Parts, Plot, Rules, Part) == EDAPartProblem::Taken);

	Parts.Add(MakePart(EDAPartKind::Wall, 0, 0, 0, 0));
	const FVector OnWall = FDAPartShape::GetPlace(Parts[1], Rules).TransformPosition(FDAPartShape::GetFrame(Parts[1], Rules).GetCenter());
	TestEqual(TEXT("Finds the wall looked at"), FDABuildAim::FindPiece(OnWall, Parts, Rules), 1);
	TestEqual(TEXT("Finds nothing in the open"), FDABuildAim::FindPiece(FVector(1200.0, 1200.0, 50.0), Parts, Rules), static_cast<int32>(INDEX_NONE));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDABuildRulesTest, "DA.Building.Player.Rules", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDABuildRulesTest::RunTest(const FString& Parameters)
{
	using namespace DAPlayerBuildTests;
	FDAPlayerBuildRules Rules;
	FDAPartRules PartRules;
	FDAPartCost& Cost = PartRules.Costs.AddDefaulted_GetRef();
	Cost.Kind = EDAPartKind::Wall;
	Cost.Material = EDAPartMaterial::Timber;
	Cost.Items.Emplace(TEXT("Item_Plank"), 5);
	Cost.Items.Emplace(TEXT("Item_Nail"), 1);
	TArray<FDAItemAmount> Refund;
	Rules.GetRefund(MakePart(EDAPartKind::Wall, 0, 0, 0), PartRules, Refund);
	TestTrue(TEXT("Half back, rounded down, nothing for less than one"), Refund.Num() == 1 && Refund[0].GetItemId() == FName(TEXT("Item_Plank")) && Refund[0].Count == 2);
	Rules.RefundShare = 5.0;
	Rules.GetRefund(MakePart(EDAPartKind::Wall, 0, 0, 0), PartRules, Refund);
	TestTrue(TEXT("Never more than was paid"), Refund.Num() == 2 && Refund[0].Count + Refund[1].Count == 6);
	Rules.bUseMaterials = false;
	Rules.GetRefund(MakePart(EDAPartKind::Wall, 0, 0, 0), PartRules, Refund);
	TestEqual(TEXT("Free pieces give nothing back"), Refund.Num(), 0);

	const FDAPlayerBuildRules& Defaults = GetDefault<UDAStructureSettings>()->Players;
	bool bPlotsFit = Defaults.Plots.Num() > 0;
	for (const FDAPlotKind& Kind : Defaults.Plots)
	{
		bPlotsFit &= !Kind.Purpose.IsNone() && Kind.HalfExtent.GetMax() <= GetDefault<UDAStructureSettings>()->Limits.MaxPlotHalfExtent;
	}
	TestTrue(TEXT("The project's plots are sound"), bPlotsFit);
	TestTrue(TEXT("The project offers pieces"), Defaults.Palette.Num() > 0);

	TArray<FTransform> Beams;
	FDAShapeBox Box;
	Box.Size = FVector(300.0, 200.0, 100.0);
	ADABuildPreview::AddBeams(Box, FTransform::Identity, 4.0, Beams);
	FBox Reach(ForceInit);
	for (const FTransform& Beam : Beams)
	{
		Reach += FBox(FVector(-50.0), FVector(50.0)).TransformBy(Beam);
	}
	TestTrue(TEXT("The outline has twelve edges around the box"), Beams.Num() == 12 && Reach.GetSize().Equals(FVector(304.0, 204.0, 104.0), 0.1));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS

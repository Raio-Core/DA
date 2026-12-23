// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for the building record, its pieces, its save section and the plain house. No world, no assets.
// Run: Automation RunTests DA.Building

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DAPartList.h"
#include "DAStructureLedger.h"
#include "DAStructureParts.h"
#include "DAStructurePersistence.h"
#include "DAStructureShape.h"

namespace DAStructureTests
{
	FDAStructureRequest MakeHome(const TCHAR* Key, double X, double Y, double Yaw = 0.0)
	{
		FDAStructureRequest Request;
		Request.CallerKey = Key;
		Request.Purpose = TEXT("Home");
		Request.Region = TEXT("Region_Test");
		Request.Transform = FTransform(FRotator(0.0, Yaw, 0.0), FVector(X, Y, 50.0));
		return Request;
	}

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

	FDAStructureId Ask(FDAStructureLedger& Ledger, const FDAStructureRequest& Request)
	{
		FDAStructureId Id;
		Ledger.RequestStructure(Request, 0.0, Id);
		return Id;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAStructureKeyTest, "DA.Building.Ledger.KeysAndIds", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDAStructureKeyTest::RunTest(const FString& Parameters)
{
	using namespace DAStructureTests;
	FDAStructureLedger Ledger;
	FDAStructureId First, Again, Reused;
	TestTrue(TEXT("New key is built"), Ledger.RequestStructure(MakeHome(TEXT("A"), 0.0, 0.0), 5.0, First) == EDAStructureResult::Ok);
	TestTrue(TEXT("Known key returns the same building"), Ledger.RequestStructure(MakeHome(TEXT("A"), 9000.0, 0.0), 6.0, Again) == EDAStructureResult::AlreadyExists);
	TestTrue(TEXT("...with its id"), Again == First);
	TestEqual(TEXT("...and nothing added"), Ledger.Num(), 1);
	TestTrue(TEXT("A staked plot can be cancelled"), Ledger.Clear(First) == EDAStructureResult::Ok);
	TestTrue(TEXT("Its key and ground are free again"), Ledger.RequestStructure(MakeHome(TEXT("A"), 0.0, 0.0), 7.0, Reused) == EDAStructureResult::Ok);
	TestTrue(TEXT("The id is never reused"), Reused.Value > First.Value);
	TestTrue(TEXT("Unknown id"), Ledger.SetProgress(First, 0.5f, 8.0) == EDAStructureResult::UnknownStructure);

	FDAStructureRequest Bad = MakeHome(TEXT("B"), 9000.0, 0.0);
	Bad.Purpose = NAME_None;
	FDAStructureId None;
	TestTrue(TEXT("No purpose is refused"), Ledger.RequestStructure(Bad, 0.0, None) == EDAStructureResult::BadRequest && !None.IsValid());
	Bad = MakeHome(TEXT("B"), 9000.0, 0.0);
	Bad.bProtected = true;
	TestTrue(TEXT("Protected but unfinished is refused"), Ledger.RequestStructure(Bad, 0.0, None) == EDAStructureResult::BadRequest);
	Bad = MakeHome(TEXT("B"), 9000.0, 0.0);
	Bad.PlotHalfExtent = FVector2D(90000.0, 800.0);
	TestTrue(TEXT("A plot over the limit is refused"), Ledger.RequestStructure(Bad, 0.0, None) == EDAStructureResult::BadRequest);

	Ledger.Limits.MaxStructures = 1;
	TestTrue(TEXT("The server limit holds"), Ledger.RequestStructure(MakeHome(TEXT("C"), 9000.0, 0.0), 0.0, None) == EDAStructureResult::LimitReached);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAStructureMovesTest, "DA.Building.Ledger.Moves", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDAStructureMovesTest::RunTest(const FString& Parameters)
{
	using namespace DAStructureTests;
	FDAStructureLedger Ledger;
	const FDAStructureId Id = Ask(Ledger, MakeHome(TEXT("A"), 0.0, 0.0));
	const auto State = [&] { return Ledger.Find(Id)->View.State; };

	TestTrue(TEXT("Nobody can skip the work"), Ledger.SetState(Id, EDAStructureState::Standing, 1.0) == EDAStructureResult::BadStateChange);
	Ledger.SetProgress(Id, 0.4f, 10.0);
	TestTrue(TEXT("Progress starts building"), State() == EDAStructureState::Building);
	TestTrue(TEXT("A half-built house cannot be cleared"), Ledger.Clear(Id) == EDAStructureResult::BadStateChange);
	Ledger.SetProgress(Id, 0.2f, 11.0);
	TestEqual(TEXT("Progress never goes down"), Ledger.Find(Id)->View.Progress, 0.4f);

	TestTrue(TEXT("Half-built can be abandoned"), Ledger.SetState(Id, EDAStructureState::Derelict, 20.0) == EDAStructureResult::Ok);
	TestTrue(TEXT("No work while abandoned"), Ledger.SetProgress(Id, 0.6f, 21.0) == EDAStructureResult::BadStateChange);
	TestTrue(TEXT("It cannot come back finished"), Ledger.SetState(Id, EDAStructureState::Standing, 22.0) == EDAStructureResult::BadStateChange);
	TestTrue(TEXT("It can be resumed"), Ledger.SetState(Id, EDAStructureState::Building, 23.0) == EDAStructureResult::Ok);
	TestEqual(TEXT("...with its progress kept"), Ledger.Find(Id)->View.Progress, 0.4f);

	Ledger.SetProgress(Id, 1.f, 30.0);
	TestTrue(TEXT("Full progress finishes it"), State() == EDAStructureState::Standing);
	TestEqual(TEXT("The change is timed"), Ledger.Find(Id)->View.StateChangedAt, 30.0);
	Ledger.SetState(Id, EDAStructureState::Derelict, 40.0);
	TestTrue(TEXT("A finished house does not go back to building"), Ledger.SetState(Id, EDAStructureState::Building, 41.0) == EDAStructureResult::BadStateChange);
	TestTrue(TEXT("It can be lived in again"), Ledger.SetState(Id, EDAStructureState::Standing, 42.0) == EDAStructureResult::Ok);
	TestTrue(TEXT("Standing does not fall straight to ruin"), Ledger.SetState(Id, EDAStructureState::Ruined, 43.0) == EDAStructureResult::BadStateChange);

	Ledger.ChangeIntegrity(Id, -60.f, 50.0);
	Ledger.ChangeIntegrity(Id, 500.f, 51.0);
	TestEqual(TEXT("Repair stops at 100"), Ledger.Find(Id)->View.Integrity, 100.f);
	Ledger.ChangeIntegrity(Id, -100.f, 52.0);
	TestTrue(TEXT("No integrity left is a ruin"), State() == EDAStructureState::Ruined);
	TestTrue(TEXT("A ruin is not repaired"), Ledger.ChangeIntegrity(Id, 50.f, 53.0) == EDAStructureResult::BadStateChange);
	TestTrue(TEXT("A ruin can be cleared"), Ledger.Clear(Id) == EDAStructureResult::Ok && Ledger.Num() == 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAStructureDeliverTest, "DA.Building.Ledger.Deliveries", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDAStructureDeliverTest::RunTest(const FString& Parameters)
{
	using namespace DAStructureTests;
	FDAStructureLedger Ledger;
	FDAStructureRequest Request = MakeHome(TEXT("A"), 0.0, 0.0);
	Request.Bill.Emplace(TEXT("Item_Plank"), 30);
	Request.Bill.Emplace(TEXT("Item_Stone"), 10);
	const FDAStructureId Id = Ask(Ledger, Request);
	TArray<FDAItemAmount> Offered, Accepted;

	TestTrue(TEXT("A bill cannot be skipped with progress"), Ledger.SetProgress(Id, 1.f, 1.0) == EDAStructureResult::BadRequest);
	Offered.Emplace(TEXT("Item_Plank"), 20);
	Offered.Emplace(TEXT("Item_Plank"), 20);
	Offered.Emplace(TEXT("Item_Egg"), 5);
	TestTrue(TEXT("Delivery"), Ledger.DeliverMaterials(Id, Offered, 2.0, Accepted) == EDAStructureResult::Ok);
	TestTrue(TEXT("Takes only what is needed, and one line"), Accepted.Num() == 1 && Accepted[0].Count == 30);
	TestEqual(TEXT("Three quarters done"), Ledger.Find(Id)->View.Progress, 0.75f);

	Offered.Reset();
	Offered.Emplace(TEXT("Item_Stone"), -5);
	TestTrue(TEXT("Negative counts are refused"), Ledger.DeliverMaterials(Id, Offered, 3.0, Accepted) == EDAStructureResult::BadRequest && Accepted.Num() == 0);
	Offered[0].Count = 10;
	Ledger.DeliverMaterials(Id, Offered, 4.0, Accepted);
	TestTrue(TEXT("The last stone finishes it"), Ledger.Find(Id)->View.State == EDAStructureState::Standing);
	TestTrue(TEXT("A finished house takes nothing"), Ledger.DeliverMaterials(Id, Offered, 5.0, Accepted) == EDAStructureResult::BadStateChange && Accepted.Num() == 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAStructureProtectedTest, "DA.Building.Ledger.Protected", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDAStructureProtectedTest::RunTest(const FString& Parameters)
{
	using namespace DAStructureTests;
	FDAStructureLedger Ledger;
	FDAStructureRequest Request = MakeHome(TEXT("Start"), 0.0, 0.0);
	Request.bProtected = true;
	Request.bStartStanding = true;
	const FDAStructureId Id = Ask(Ledger, Request);
	TestTrue(TEXT("Stands at once"), Id.IsValid() && Ledger.Find(Id)->View.State == EDAStructureState::Standing);
	TestTrue(TEXT("No damage"), Ledger.ChangeIntegrity(Id, -50.f, 1.0) == EDAStructureResult::Protected);
	TestTrue(TEXT("No state change"), Ledger.SetState(Id, EDAStructureState::Derelict, 1.0) == EDAStructureResult::Protected);
	TestTrue(TEXT("No new owner"), Ledger.SetOwner(Id, EDAStructureOwnerKind::Player, TEXT("P1")) == EDAStructureResult::Protected);
	TestTrue(TEXT("No clearing"), Ledger.Clear(Id) == EDAStructureResult::Protected);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAStructureFootprintTest, "DA.Building.Ledger.Footprints", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDAStructureFootprintTest::RunTest(const FString& Parameters)
{
	using namespace DAStructureTests;
	FDAStructureLedger Ledger;
	Ask(Ledger, MakeHome(TEXT("A"), 0.0, 0.0));
	const FVector2D Half(800.0, 800.0);
	const auto Clear = [&](double X, double Y, double Yaw, FName* OutBlocker = nullptr)
	{
		return Ledger.IsFootprintClear(FDAFootprint(FTransform(FRotator(0.0, Yaw, 0.0), FVector(X, Y, 0.0)), Half), OutBlocker);
	};
	FName Blocker;
	TestFalse(TEXT("On top"), Clear(500.0, 500.0, 0.0, &Blocker));
	TestTrue(TEXT("Names what is in the way"), Blocker == FName(TEXT("A")));
	TestTrue(TEXT("Plots may share an edge"), Clear(1600.0, 0.0, 0.0));
	TestFalse(TEXT("...but not once turned, when a corner sticks out"), Clear(1600.0, 0.0, 45.0));
	TestTrue(TEXT("Turned corner to corner, circles touch but plots do not"), Clear(1620.0, 1620.0, 0.0));
	TestFalse(TEXT("Across a tile border"), Clear(-1500.0, -1500.0, 0.0));

	Ledger.SetKeepClear(TEXT("Road"), FDAFootprint(FTransform(FRotator(0.0, 30.0, 0.0), FVector(20000.0, 0.0, 0.0)), FVector2D(9000.0, 300.0)));
	TestFalse(TEXT("On the road"), Clear(20000.0, 0.0, 0.0, &Blocker));
	TestTrue(TEXT("The road is named"), Blocker == FName(TEXT("Road")));
	TestTrue(TEXT("Beside it"), Clear(20000.0, 2500.0, 30.0));
	FDAStructureId None;
	TestTrue(TEXT("A request on the road is refused"), Ledger.RequestStructure(MakeHome(TEXT("B"), 20000.0, 0.0), 0.0, None) == EDAStructureResult::NotClear);

	// A castle spans many tiles and must be found from any of them.
	FDAStructureRequest Castle = MakeHome(TEXT("Castle"), 0.0, 50000.0, 20.0);
	Castle.PlotHalfExtent = FVector2D(7500.0, 7500.0);
	TestTrue(TEXT("Castle"), Ask(Ledger, Castle).IsValid());
	TestFalse(TEXT("Its far corner blocks"), Clear(7000.0, 50000.0, 0.0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAStructureRegionTest, "DA.Building.Ledger.Regions", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDAStructureRegionTest::RunTest(const FString& Parameters)
{
	using namespace DAStructureTests;
	FDAStructureLedger Ledger;
	const FDAStructureId A = Ask(Ledger, MakeHome(TEXT("A"), 0.0, 0.0));
	const FDAStructureId B = Ask(Ledger, MakeHome(TEXT("B"), 3000.0, 0.0));
	FDAStructureRequest Elsewhere = MakeHome(TEXT("C"), 6000.0, 0.0);
	Elsewhere.Region = TEXT("Region_Other");
	Ask(Ledger, Elsewhere);
	TArray<const FDAStructureRecord*> Found;
	Ledger.GetInRegion(TEXT("Region_Test"), Found);
	TestTrue(TEXT("Two, in order"), Found.Num() == 2 && Found[0]->View.Id == A && Found[1]->View.Id == B);
	Ledger.Clear(A);
	Ledger.GetInRegion(TEXT("Region_Test"), Found);
	TestTrue(TEXT("Cleared ones leave"), Found.Num() == 1 && Found[0]->View.Id == B);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAStructureSupportTest, "DA.Building.Parts.Support", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDAStructureSupportTest::RunTest(const FString& Parameters)
{
	using namespace DAStructureTests;
	const FDAPartRules Rules;
	const FVector2D Plot(3000.0, 3000.0);
	TArray<FDAStructurePart> Parts;
	Parts.Add(MakePart(EDAPartKind::Foundation, 0, 0, 0));
	Parts.Add(MakePart(EDAPartKind::Wall, 0, 0, 0, 0));
	Parts.Add(MakePart(EDAPartKind::Floor, 0, 0, 1));
	Parts.Add(MakePart(EDAPartKind::Floor, -1, 0, 1));
	Parts.Add(MakePart(EDAPartKind::Floor, -2, 0, 1));
	TestTrue(TEXT("Timber floors reach two cells from the wall"), FDAStructureParts::Validate(Parts, Plot, Rules));

	Parts.Add(MakePart(EDAPartKind::Floor, -3, 0, 1));
	TArray<int32> Falling;
	FDAStructureParts::FindUnsupported(Parts, Rules, Falling);
	TestTrue(TEXT("Three is too far"), Falling.Num() == 1 && Falling[0] == 5);
	Parts.Add(MakePart(EDAPartKind::Pillar, -3, 0, 0));
	TestTrue(TEXT("A pillar under it holds it"), FDAStructureParts::Validate(Parts, Plot, Rules));

	// Stone reaches one cell; a wall standing on an overhang hangs with it.
	TArray<FDAStructurePart> Tower;
	Tower.Add(MakePart(EDAPartKind::Wall, 0, 0, 0, 0, EDAPartMaterial::Stone));
	Tower.Add(MakePart(EDAPartKind::Wall, 0, 0, 1, 0, EDAPartMaterial::Stone));
	Tower.Add(MakePart(EDAPartKind::Floor, 0, 0, 2, 0, EDAPartMaterial::Stone));
	Tower.Add(MakePart(EDAPartKind::Floor, -1, 0, 2, 0, EDAPartMaterial::Stone));
	Tower.Add(MakePart(EDAPartKind::Battlement, -1, 0, 2, 2, EDAPartMaterial::Stone));
	Tower.Add(MakePart(EDAPartKind::Roof, 0, 0, 2, 0, EDAPartMaterial::Thatch));
	TestTrue(TEXT("Tower stands"), FDAStructureParts::Validate(Tower, Plot, Rules));
	Tower.RemoveAt(0);
	FDAStructureParts::FindUnsupported(Tower, Rules, Falling);
	TestEqual(TEXT("Knock out the bottom and everything falls"), Falling.Num(), 5);

	// Four cells of floor with something upright under the second.
	TArray<FDAStructurePart> Late;
	Late.Add(MakePart(EDAPartKind::Wall, 0, 0, 0, 2));
	Late.Add(MakePart(EDAPartKind::Floor, 0, 0, 1));
	Late.Add(MakePart(EDAPartKind::Floor, 1, 0, 1));
	Late.Add(MakePart(EDAPartKind::Pillar, 1, 0, 0));
	Late.Add(MakePart(EDAPartKind::Floor, 2, 0, 1));
	Late.Add(MakePart(EDAPartKind::Floor, 3, 0, 1));
	TestTrue(TEXT("Reach is counted from the nearest support"), FDAStructureParts::Validate(Late, Plot, Rules));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAStructurePartsTest, "DA.Building.Parts.Placement", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDAStructurePartsTest::RunTest(const FString& Parameters)
{
	using namespace DAStructureTests;
	const FDAPartRules Rules;
	const FVector2D Plot(1000.0, 1000.0);
	const TArray<FDAStructurePart> Shared = { MakePart(EDAPartKind::Wall, 0, 0, 0, 0), MakePart(EDAPartKind::Window, 1, 0, 0, 2) };
	TestFalse(TEXT("The same edge seen from both cells is one place"), FDAStructureParts::Validate(Shared, Plot, Rules));
	TestFalse(TEXT("Outside the plot"), FDAStructureParts::Validate({ MakePart(EDAPartKind::Foundation, 3, 0, 0) }, Plot, Rules));
	TestTrue(TEXT("At its edge"), FDAStructureParts::Validate({ MakePart(EDAPartKind::Foundation, 2, -2, 0) }, Plot, Rules));
	TestFalse(TEXT("A foundation upstairs"), FDAStructureParts::Validate({ MakePart(EDAPartKind::Foundation, 0, 0, 1) }, Plot, Rules));

	FDAStructureLedger Ledger;
	const FDAStructureId Id = Ask(Ledger, MakeHome(TEXT("A"), 0.0, 0.0));
	Ledger.Limits.MaxPartsPerStructure = 1;
	TestTrue(TEXT("Piece limit"), Ledger.SetParts(Id, Shared) == EDAStructureResult::LimitReached);
	TestTrue(TEXT("One is fine"), Ledger.SetParts(Id, { Shared[0] }) == EDAStructureResult::Ok);
	Ledger.Limits.MaxPartsPerStructure = 1000000;
	TArray<FDAStructurePart> TooMany;
	TooMany.SetNum(FDAPartList::MaxPieces + 1);
	TestTrue(TEXT("No setting allows more than can be sent to a player"), Ledger.SetParts(Id, TooMany) == EDAStructureResult::LimitReached);
	TestEqual(TEXT("Counted"), Ledger.GetNumParts(), 1);
	Ledger.SetProgress(Id, 0.5f, 1.0);
	TestTrue(TEXT("Fixed once work starts"), Ledger.SetParts(Id, {}) == EDAStructureResult::BadStateChange);

	TArray<FDAItemAmount> Bill;
	FDAStructureParts::MakeBill({ Shared[0], Shared[1], MakePart(EDAPartKind::Wall, 0, 0, 0, 1, EDAPartMaterial::Stone) }, Rules, Bill);
	TestTrue(TEXT("Bill adds up by item"), Bill.Num() == 2 && Bill[0].GetItemId() == FName(TEXT("Item_Plank")) && Bill[0].Count == 4 && Bill[1].Count == 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAStructureSaveTest, "DA.Building.Persistence.RoundTrip", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDAStructureSaveTest::RunTest(const FString& Parameters)
{
	using namespace DAStructureTests;
	FDAStructureLedger Ledger;
	FDAStructureRequest Request = MakeHome(TEXT("A"), 123456.789, -98765.4321, 33.25);
	Request.OwnerKind = EDAStructureOwnerKind::Household;
	Request.OwnerKey = TEXT("77");
	Request.Seed = -5;
	Request.Bill.Emplace(TEXT("Item_Plank"), 4);
	const FDAStructureId Id = Ask(Ledger, Request);
	Ledger.SetParts(Id, { MakePart(EDAPartKind::Foundation, -1, 1, 0), MakePart(EDAPartKind::Wall, -1, 1, 0, 3) });
	TArray<FDAItemAmount> Accepted;
	Ledger.DeliverMaterials(Id, { FDAItemAmount(TEXT("Item_Plank"), 3) }, 12.5, Accepted);
	Ledger.SetState(Id, EDAStructureState::Derelict, 99.0);
	const FDAStructureId Gone = Ask(Ledger, MakeHome(TEXT("Gone"), 0.0, 0.0));
	Ledger.Clear(Gone);

	TArray<uint8> Data;
	DAStructurePersistence::Write(Ledger, Data);
	TArray<FDAStructureRecord> Records;
	int64 NextId = 0;
	FString Error;
	TestTrue(TEXT("Reads back"), DAStructurePersistence::Read(DAStructurePersistence::SectionVersion, Data, Records, NextId, Error));
	FDAStructureLedger Loaded;
	Loaded.Restore(MoveTemp(Records), NextId);

	const FDAStructureRecord* Record = Loaded.FindByKey(TEXT("A"));
	TestTrue(TEXT("Found by key"), Record && Record->View.Id == Id);
	if (Record)
	{
		TestTrue(TEXT("Exact place"), Record->View.Request.Transform.GetLocation().X == 123456.789 && Record->View.Request.Transform.GetLocation().Y == -98765.4321);
		TestTrue(TEXT("State, progress and delivery"), Record->View.State == EDAStructureState::Derelict && Record->View.Progress == 0.75f
			&& Record->View.Delivered.Num() == 1 && Record->View.Delivered[0].Count == 3 && Record->View.StateChangedAt == 99.0);
		TestTrue(TEXT("Owner and seed"), Record->View.Request.OwnerKey == TEXT("77") && Record->View.Request.Seed == -5);
		TestTrue(TEXT("Pieces"), Record->Parts.Num() == 2 && Record->Parts[1].Turn == 3 && Record->Parts[1].X == -1);
	}
	TArray<uint8> Second;
	DAStructurePersistence::Write(Loaded, Second);
	TestTrue(TEXT("Saving again gives the same bytes"), Data == Second);
	TestTrue(TEXT("A cleared id stays retired after a restart"), Ask(Loaded, MakeHome(TEXT("New"), 0.0, 0.0)).Value > Gone.Value);
	TestTrue(TEXT("The loaded building still blocks its ground"), !Loaded.IsFootprintClear(FDAFootprint(Request.Transform, Request.PlotHalfExtent)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAStructureBadSaveTest, "DA.Building.Persistence.RefusesDamage", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDAStructureBadSaveTest::RunTest(const FString& Parameters)
{
	using namespace DAStructureTests;
	FDAStructureLedger Ledger;
	const FDAStructureId Id = Ask(Ledger, MakeHome(TEXT("A"), 0.0, 0.0));
	Ledger.SetParts(Id, { MakePart(EDAPartKind::Foundation, 0, 0, 0) });
	TArray<uint8> Data;
	DAStructurePersistence::Write(Ledger, Data);

	TArray<FDAStructureRecord> Records;
	int64 NextId = -7;
	FString Error;
	TestFalse(TEXT("Unknown version"), DAStructurePersistence::Read(DAStructurePersistence::SectionVersion + 1, Data, Records, NextId, Error));
	bool bAnyShortAccepted = false;
	for (int32 Length = 0; Length < Data.Num(); ++Length)
	{
		TArray<uint8> Short = Data;
		Short.SetNum(Length);
		bAnyShortAccepted |= DAStructurePersistence::Read(DAStructurePersistence::SectionVersion, Short, Records, NextId, Error);
	}
	TestFalse(TEXT("Cut off anywhere"), bAnyShortAccepted);
	TArray<uint8> Long = Data;
	Long.Add(0);
	TestFalse(TEXT("Extra bytes"), DAStructurePersistence::Read(DAStructurePersistence::SectionVersion, Long, Records, NextId, Error));
	TArray<uint8> BadPart = Data;
	BadPart[BadPart.Num() - 9] = 200;
	TestFalse(TEXT("Unknown piece"), DAStructurePersistence::Read(DAStructurePersistence::SectionVersion, BadPart, Records, NextId, Error));
	TArray<uint8> BadNext = Data;
	BadNext[0] = 1;
	TestFalse(TEXT("Next id already used"), DAStructurePersistence::Read(DAStructurePersistence::SectionVersion, BadNext, Records, NextId, Error));
	TestTrue(TEXT("Nothing was handed out"), Records.Num() == 0 && NextId == -7);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAStructureShapeTest, "DA.Building.Shape.House", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDAStructureShapeTest::RunTest(const FString& Parameters)
{
	const FDAHouseShapeRules Rules;
	FDAStructureView View;
	View.Request.Purpose = TEXT("Home");
	View.Request.PlotHalfExtent = FVector2D(800.0, 600.0);
	const auto Make = [&](EDAStructureState State, float Progress)
	{
		View.State = State;
		View.Progress = Progress;
		TArray<FDAShapeBox> Boxes;
		FDAStructureShape::MakeHouse(FDAStructureLooks::From(View), Rules, Boxes);
		return Boxes;
	};
	const auto Count = [](const TArray<FDAShapeBox>& Boxes, EDAShapeLook Look)
	{
		int32 Num = 0;
		for (const FDAShapeBox& Box : Boxes)
		{
			Num += Box.Look == Look ? 1 : 0;
		}
		return Num;
	};

	bool bInside = true;
	bool bSizes = true;
	double LastWidth = 0.0;
	int32 Different = 0;
	for (int64 Seed = 1; Seed <= 200; ++Seed)
	{
		View.Id = FDAStructureId(Seed);
		View.Request.Seed = Seed;
		for (const float Progress : { 0.05f, 0.3f, 0.6f, 0.9f, 1.f })
		{
			for (const FDAShapeBox& Box : Make(Progress < 1.f ? EDAStructureState::Building : EDAStructureState::Standing, Progress))
			{
				bSizes &= Box.Size.X > 0.0 && Box.Size.Y > 0.0 && Box.Size.Z > 0.0;
				const FTransform Placed(Box.Rotation, Box.Middle);
				for (int32 Corner = 0; Corner < 8; ++Corner)
				{
					const FVector Local((Corner & 1 ? 0.5 : -0.5) * Box.Size.X, (Corner & 2 ? 0.5 : -0.5) * Box.Size.Y, (Corner & 4 ? 0.5 : -0.5) * Box.Size.Z);
					const FVector At = Placed.TransformPosition(Local);
					bInside &= FMath::Abs(At.X) <= 800.0 && FMath::Abs(At.Y) <= 600.0;
				}
			}
		}
		const double Width = Make(EDAStructureState::Standing, 1.f)[0].Size.X;
		Different += FMath::Abs(Width - LastWidth) > 5.0 ? 1 : 0;
		LastWidth = Width;
	}
	TestTrue(TEXT("Every house stays inside its plot, eaves and all"), bInside);
	TestTrue(TEXT("No box is inside out"), bSizes);
	TestTrue(TEXT("Neighbours differ"), Different > 150);

	const TArray<FDAShapeBox> Standing = Make(EDAStructureState::Standing, 1.f);
	TestEqual(TEXT("A finished roof is whole"), Count(Standing, EDAShapeLook::Thatch), 10);
	TestEqual(TEXT("A boarded-up one has holes"), Count(Make(EDAStructureState::Derelict, 1.f), EDAShapeLook::Thatch), 8);
	TestEqual(TEXT("A ruin has no roof"), Count(Make(EDAStructureState::Ruined, 1.f), EDAShapeLook::Thatch), 0);
	TestEqual(TEXT("A half-built one has none yet"), Count(Make(EDAStructureState::Building, 0.5f), EDAShapeLook::Thatch), 0);
	TestEqual(TEXT("Staked is stakes only"), Count(Make(EDAStructureState::Staked, 0.f), EDAShapeLook::Stone), 0);
	TestEqual(TEXT("Same looks, same house"), Make(EDAStructureState::Standing, 1.f).Num(), Standing.Num());
	return true;
}

#endif

// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for templates turned into pieces, and for what is brought to a site. No world, no assets.
// Run: Automation RunTests DA.Building.Plans

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DABuildPlan.h"
#include "DAStructureLedger.h"

namespace DABuildPlanTests
{
	/** A town plot: room for three cells each way. */
	const FVector2D Plot(550.0, 500.0);

	int32 CountKind(const TArray<FDAStructurePart>& Parts, EDAPartKind Kind, int32 Storey = INDEX_NONE)
	{
		int32 Count = 0;
		for (const FDAStructurePart& Part : Parts)
		{
			Count += Part.Kind == Kind && (Storey == INDEX_NONE || Part.Z == Storey) ? 1 : 0;
		}
		return Count;
	}

	/** Which pieces, wherever the order. */
	FString Describe(const TArray<FDAStructurePart>& Parts)
	{
		FString Out;
		for (const FDAStructurePart& Part : Parts)
		{
			Out += FString::Printf(TEXT("%d:%d:%d:%d:%d:%d "), static_cast<int32>(Part.Kind), static_cast<int32>(Part.Material),
				static_cast<int32>(Part.X), static_cast<int32>(Part.Y), static_cast<int32>(Part.Z), static_cast<int32>(Part.Turn));
		}
		return Out;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDABuildPlanShapeTest, "DA.Building.Plans.Shape", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDABuildPlanShapeTest::RunTest(const FString& Parameters)
{
	using namespace DABuildPlanTests;
	const FDAPartRules Rules;
	const FDABuildMaterials Materials;
	TSet<FString> Different;
	int32 NumRefused = 0;
	int32 NumFallingOver = 0;
	int32 NumWithoutDoor = 0;
	for (const EDABuildBackRow BackRow : { EDABuildBackRow::None, EDABuildBackRow::Yard, EDABuildBackRow::LeanTo })
	{
		for (int32 Storeys = 1; Storeys <= 4; ++Storeys)
		{
			for (int32 Seed = 0; Seed < 20; ++Seed)
			{
				FDABuildTemplate Template;
				Template.MinWidth = 1;
				Template.MinStoreys = Storeys;
				Template.MaxStoreys = Storeys;
				Template.BackRow = BackRow;
				TArray<FDAStructurePart> Parts;
				if (!FDABuildPlans::MakeParts(Template, Materials, Seed * 7919, Plot, Rules, 200, Parts))
				{
					++NumRefused;
					continue;
				}
				Different.Add(Describe(Parts));
				NumWithoutDoor += CountKind(Parts, EDAPartKind::Doorway, 0) < 1 ? 1 : 0;

				// Half built, it must stand as well as finished.
				TArray<FDAStructurePart> SoFar;
				for (const FDAStructurePart& Part : Parts)
				{
					SoFar.Add(Part);
					TArray<int32> Unsupported;
					FDAStructureParts::FindUnsupported(SoFar, Rules, Unsupported);
					NumFallingOver += Unsupported.Num() > 0 ? 1 : 0;
				}
			}
		}
	}
	TestEqual(TEXT("Everything that fits is allowed by the piece rules"), NumRefused, 0);
	TestEqual(TEXT("and holds itself up after every piece"), NumFallingOver, 0);
	TestEqual(TEXT("and has a door"), NumWithoutDoor, 0);
	TestTrue(TEXT("Buildings differ"), Different.Num() > 80);

	FDABuildTemplate Tall;
	Tall.MinWidth = 3;
	Tall.MinStoreys = 2;
	Tall.MaxStoreys = 2;
	Tall.BackRow = EDABuildBackRow::LeanTo;
	TArray<FDAStructurePart> First, Second;
	TestTrue(TEXT("A town house"), FDABuildPlans::MakeParts(Tall, Materials, 5, Plot, Rules, 150, First));
	TestTrue(TEXT("Again"), FDABuildPlans::MakeParts(Tall, Materials, 5, Plot, Rules, 150, Second));
	TestEqual(TEXT("comes out the same"), Describe(First), Describe(Second));
	TestEqual(TEXT("Nine cells of foundation"), CountKind(First, EDAPartKind::Foundation), 9);
	TestEqual(TEXT("stairs"), CountKind(First, EDAPartKind::Stairs), 1);
	TestEqual(TEXT("and a floor above, open over them"), CountKind(First, EDAPartKind::Floor, 1), 5);
	TestEqual(TEXT("Six roof pieces on top"), CountKind(First, EDAPartKind::Roof, 2), 6);
	TestEqual(TEXT("and three over the lean-to"), CountKind(First, EDAPartKind::Roof, 1), 3);

	TestFalse(TEXT("Too many pieces"), FDABuildPlans::MakeParts(Tall, Materials, 5, Plot, Rules, 20, Second));
	TestTrue(TEXT("leaves nothing"), Second.IsEmpty());
	Tall.MinWidth = 5;
	Tall.MaxWidth = 5;
	FString Reason;
	TestFalse(TEXT("Too wide for the plot"), FDABuildPlans::MakeParts(Tall, Materials, 5, Plot, Rules, 150, Second, &Reason));
	TestFalse(TEXT("says why"), Reason.IsEmpty());
	Tall.MinStoreys = 3;
	Tall.MaxStoreys = 3;
	TestTrue(TEXT("but it fits a big one"), FDABuildPlans::MakeParts(Tall, Materials, 5, FVector2D(1600.0, 1600.0), Rules, 500, Second));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDABuildPlanByHandTest, "DA.Building.Plans.ByHand", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDABuildPlanByHandTest::RunTest(const FString& Parameters)
{
	using namespace DABuildPlanTests;
	const FDAPartRules Rules;
	FDABuildTemplate Shrine;
	const auto Lay = [&Shrine](EDAPartKind Kind, const FIntVector& Cell)
	{
		FDABuildTemplatePiece& Piece = Shrine.Pieces.AddDefaulted_GetRef();
		Piece.Kind = Kind;
		Piece.Material = EDAPartMaterial::Stone;
		Piece.Cell = Cell;
	};
	Lay(EDAPartKind::Foundation, FIntVector(0, 0, 0));
	Lay(EDAPartKind::Pillar, FIntVector(0, 0, 0));
	Lay(EDAPartKind::Floor, FIntVector(0, 0, 1));
	TArray<FDAStructurePart> Parts;
	TestTrue(TEXT("Laid out by hand"), FDABuildPlans::MakeParts(Shrine, FDABuildMaterials(), 1, Plot, Rules, 150, Parts));
	TestTrue(TEXT("Piece for piece, in order, in its own material"), Parts.Num() == 3 && Parts[1].Kind == EDAPartKind::Pillar && Parts[2].BuildOrder == 2
		&& Parts[0].Material == EDAPartMaterial::Stone);

	Lay(EDAPartKind::Floor, FIntVector(1, 1, 2));
	TestFalse(TEXT("A floating piece is refused"), FDABuildPlans::MakeParts(Shrine, FDABuildMaterials(), 1, Plot, Rules, 150, Parts));
	Shrine.Pieces.Last().Cell = FIntVector(257, 0, 0);
	TestFalse(TEXT("A cell that would wrap round is refused"), FDABuildPlans::MakeParts(Shrine, FDABuildMaterials(), 1, Plot, Rules, 150, Parts));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDABuildPlanDeliveryTest, "DA.Building.Plans.Delivery", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDABuildPlanDeliveryTest::RunTest(const FString& Parameters)
{
	using namespace DABuildPlanTests;
	const FName Stone(TEXT("Item_Stone"));
	const FName Plank(TEXT("Item_Plank"));
	const FName Log(TEXT("Item_Log"));

	FDAStructureLedger Ledger;
	FDABuildTemplate Cottage;
	Cottage.MinWidth = 3;
	TArray<FDAStructurePart> Parts;
	FDAStructureRequest Request;
	Request.CallerKey = TEXT("Test");
	Request.Purpose = TEXT("Home");
	Request.PlotHalfExtent = Plot;
	if (!TestTrue(TEXT("Drawn up"), FDABuildPlans::MakeParts(Cottage, FDABuildMaterials(), 3, Plot, Ledger.PartRules, 150, Parts)))
	{
		return false;
	}
	FDAStructureParts::MakeBill(Parts, Ledger.PartRules, Request.Bill);
	FDAStructureId Id;
	TestTrue(TEXT("Staked"), Ledger.RequestStructure(Request, 0.0, Id) == EDAStructureResult::Ok && Ledger.SetParts(Id, Parts) == EDAStructureResult::Ok);
	const FDAStructureRecord* Site = Ledger.Find(Id);

	TestTrue(TEXT("Nothing in store, nothing brought"), FDABuildPlans::PickDelivery(*Site, Ledger.PartRules, 1.f, {}).IsEmpty());
	TMap<FName, int32> Store;
	Store.Add(Plank, 500);
	Store.Add(Log, 500);
	TestTrue(TEXT("Walls are not brought before there is stone for the foundations"), FDABuildPlans::PickDelivery(*Site, Ledger.PartRules, 1.f, Store).IsEmpty());
	TestTrue(TEXT("Part of the bill is covered"), FDABuildPlans::GetCovered(Request.Bill, Store) > 0.5f && FDABuildPlans::GetCovered(Request.Bill, Store) < 1.f);
	TestEqual(TEXT("No bill, no worry"), FDABuildPlans::GetCovered({}, Store), 1.f);
	Store.Add(Stone, 500);

	int32 Before = 0;
	for (const TPair<FName, int32>& Item : Store)
	{
		Before += Item.Value;
	}
	int32 Days = 0;
	while (Site->View.State != EDAStructureState::Standing && Days < 20)
	{
		++Days;
		const float Target = Site->View.Progress + 0.25f;
		TArray<FDAItemAmount> Accepted;
		const TArray<FDAItemAmount> Offer = FDABuildPlans::PickDelivery(*Site, Ledger.PartRules, Target >= 0.999f ? 1.f : Target, Store);
		TestTrue(TEXT("Something is brought every day"), Offer.Num() > 0);
		TestTrue(TEXT("Delivered"), Ledger.DeliverMaterials(Id, Offer, Days, Accepted) == EDAStructureResult::Ok);
		for (const FDAItemAmount& Line : Accepted)
		{
			Store.FindOrAdd(Line.GetItemId()) -= Line.Count;
		}
	}
	TestTrue(TEXT("Up in four or five days"), Days >= 4 && Days <= 5);
	int32 After = 0;
	int32 Billed = 0;
	for (const TPair<FName, int32>& Item : Store)
	{
		After += Item.Value;
	}
	for (const FDAItemAmount& Line : Request.Bill)
	{
		Billed += Line.Count;
	}
	TestEqual(TEXT("The store is short of the bill, no more and no less"), Before - After, Billed);

	// Prices changed while a house was going up: the old bill still finishes it.
	Request.CallerKey = TEXT("Test2");
	Request.Transform = FTransform(FVector(5000.0, 0.0, 0.0));
	TestTrue(TEXT("Another"), Ledger.RequestStructure(Request, 0.0, Id) == EDAStructureResult::Ok && Ledger.SetParts(Id, Parts) == EDAStructureResult::Ok);
	Site = Ledger.Find(Id);
	Ledger.PartRules.DefaultCostCount = 0;
	TArray<FDAItemAmount> Accepted;
	Ledger.DeliverMaterials(Id, FDABuildPlans::PickDelivery(*Site, Ledger.PartRules, 0.25f, Store), 1.0, Accepted);
	TestTrue(TEXT("Finished on the old bill"), Site->View.State == EDAStructureState::Standing);
	return true;
}

#endif

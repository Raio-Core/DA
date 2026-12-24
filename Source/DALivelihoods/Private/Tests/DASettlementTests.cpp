// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Settlements/DASettlement.h"
#include "Tests/DALivelihoodTestCatalog.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASettlementPlanHomesTest, "DA.Livelihoods.Settlements.PlanHomes", DALivelihoodTests::Flags)

bool FDASettlementPlanHomesTest::RunTest(const FString& Parameters)
{
	const FVector Centre(1000.f, -500.f, 200.f);
	const TArray<FVector> A = FDASettlementPlanner::PlanHomes(Centre, 3000.f, 13, 42);
	const TArray<FVector> B = FDASettlementPlanner::PlanHomes(Centre, 3000.f, 13, 42);
	const TArray<FVector> C = FDASettlementPlanner::PlanHomes(Centre, 3000.f, 13, 43);

	TestEqual(TEXT("One home per NPC"), A.Num(), 13);
	bool bSame = A.Num() == B.Num();
	bool bAnyDifferent = false;
	for (int32 i = 0; i < A.Num(); ++i)
	{
		bSame &= A[i].Equals(B[i]);
		bAnyDifferent |= C.IsValidIndex(i) && !A[i].Equals(C[i]);
		TestTrue(TEXT("Home inside the settlement radius"), FVector::Dist2D(A[i], Centre) <= 3000.f + 1.f);
		TestTrue(TEXT("Home keeps the settlement height"), FMath::IsNearlyEqual(A[i].Z, Centre.Z));
	}
	TestTrue(TEXT("Same seed, same plan"), bSame);
	TestTrue(TEXT("Different seed, different plan"), bAnyDifferent);
	TestEqual(TEXT("Zero count plans nothing"), FDASettlementPlanner::PlanHomes(Centre, 3000.f, 0, 1).Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASettlementPlanWorkingsTest, "DA.Livelihoods.Settlements.PlanWorkings", DALivelihoodTests::Flags)

bool FDASettlementPlanWorkingsTest::RunTest(const FString& Parameters)
{
	const FName Village(TEXT("Region_Village"));
	const FVector Centre(1000.f, -500.f, 200.f);
	TArray<FDAFarmPlot> Workings;
	FDASettlementPlanner::PlanWorkings(Village, Centre, {FDASettlementRole(TEXT("Labourer"), 3), FDASettlementRole(TEXT("Farmer"), 2),
		FDASettlementRole(TEXT("Smith"), 1), FDASettlementRole(TEXT("Carpenter"), 1)}, Workings);
	TestEqual(TEXT("A village with a smith and a carpenter gets a seam and a woodlot"), Workings.Num(), 2);
	const FDAFarmPlot* Seam = Workings.FindByPredicate([](const FDAFarmPlot& P) { return P.CropId == FName(TEXT("Working_IronSeam")); });
	const FDAFarmPlot* Lot = Workings.FindByPredicate([](const FDAFarmPlot& P) { return P.CropId == FName(TEXT("Working_Woodlot")); });
	if (TestNotNull(TEXT("The seam"), Seam) && TestNotNull(TEXT("The woodlot"), Lot))
	{
		TestTrue(TEXT("Keyed by region, so a saved world finds it again"), Seam->Key == FName(TEXT("Region_Village_OreSeam")) && Lot->Key == FName(TEXT("Region_Village_Woodlot")));
		TestTrue(TEXT("Village ground, in the region"), Seam->Ownership == EDAFarmOwnership::Village && Seam->Region == Village);
		TestTrue(TEXT("Near the centre"), FVector::Dist2D(Seam->Location, Centre) < 2500.f && FVector::Dist2D(Lot->Location, Centre) < 2500.f);
		const FDAFarmRules Rules = FDAFarmRules::MakeDefaults();
		const FDACropSpec* Spec = Rules.FindCrop(Seam->CropId);
		TestTrue(TEXT("The farm rules know the seam and it gives ore"), Spec && Spec->bWorkedYearRound && Spec->YieldItem == FName(TEXT("Item_IronOre")));
	}

	// No smith, no seam; and a hold of soldiers with four field hands keeps them all on the fields.
	TArray<FDAFarmPlot> NoSmith;
	FDASettlementPlanner::PlanWorkings(Village, Centre, {FDASettlementRole(TEXT("Labourer"), 5), FDASettlementRole(TEXT("Carpenter"), 1)}, NoSmith);
	TestTrue(TEXT("Only a woodlot without a smith"), NoSmith.Num() == 1 && NoSmith[0].CropId == FName(TEXT("Working_Woodlot")));
	TArray<FDAFarmPlot> Hold;
	FDASettlementPlanner::PlanWorkings(Village, Centre, {FDASettlementRole(TEXT("Labourer"), 2), FDASettlementRole(TEXT("Farmer"), 2),
		FDASettlementRole(TEXT("Smith"), 1), FDASettlementRole(TEXT("Soldier"), 8)}, Hold);
	TestEqual(TEXT("Too few field hands: no workings"), Hold.Num(), 0);
	return true;
}

#endif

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

#endif

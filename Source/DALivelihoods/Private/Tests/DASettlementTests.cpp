// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Settlements/DASettlement.h"
#include "Settlements/DASettlementLaw.h"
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASettlementLawMarketDayTest, "DA.Livelihoods.Settlements.Law.MarketDay", DALivelihoodTests::Flags)

bool FDASettlementLawMarketDayTest::RunTest(const FString& Parameters)
{
	FDALawSite Site;
	Site.MarketDayInterval = 7;
	Site.MarketDayOffset = 2;
	TestTrue(TEXT("Day 2"), FDASettlementLaw::IsMarketDay(Site, 2));
	TestTrue(TEXT("Day 9"), FDASettlementLaw::IsMarketDay(Site, 9));
	TestFalse(TEXT("Day 3"), FDASettlementLaw::IsMarketDay(Site, 3));
	TestFalse(TEXT("Before the world began"), FDASettlementLaw::IsMarketDay(Site, -5));
	Site.MarketDayOffset = 9;
	TestTrue(TEXT("An offset past the interval wraps"), FDASettlementLaw::IsMarketDay(Site, 2));
	Site.MarketDayInterval = 0;
	TestFalse(TEXT("Interval 0: no market day"), FDASettlementLaw::IsMarketDay(Site, 0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASettlementLawResolveTest, "DA.Livelihoods.Settlements.Law.Resolve", DALivelihoodTests::Flags)

bool FDASettlementLawResolveTest::RunTest(const FString& Parameters)
{
	TArray<FDALawSite> Sites;
	FDALawSite& West = Sites.AddDefaulted_GetRef();
	West.Region = TEXT("Region_West");
	West.FactionId = TEXT("Faction_EmberCrown");
	West.TownRadius = 3000.f;
	West.MarketDayInterval = 1;
	FDALawSite& East = Sites.AddDefaulted_GetRef();
	East.Region = TEXT("Region_East");
	East.FactionId = TEXT("Faction_Wyrdkin");
	East.Centre = FVector(100000.0, 0.0, 0.0);
	East.TownRadius = 3000.f;
	constexpr float Reach = 80000.f;

	const FDALawContext Town = FDASettlementLaw::Resolve(Sites, FVector(1000.0, 0.0, 9000.0), Reach, 0);
	TestEqual(TEXT("In the western town, however high up"), Town.Region, FName(TEXT("Region_West")));
	TestEqual(TEXT("Its faction holds it"), Town.Jurisdiction, FName(TEXT("Faction_EmberCrown")));
	TestTrue(TEXT("In town on market day"), Town.bInTown && Town.bMarketDay);

	const FDALawContext Road = FDASettlementLaw::Resolve(Sites, FVector(60000.0, 0.0, 0.0), Reach, 0);
	TestEqual(TEXT("On the road: the nearest settlement's region"), Road.Region, FName(TEXT("Region_East")));
	TestFalse(TEXT("Not in town, so no market day"), Road.bInTown || Road.bMarketDay);

	const FDALawContext Wilds = FDASettlementLaw::Resolve(Sites, FVector(0.0, 500000.0, 0.0), Reach, 0);
	TestTrue(TEXT("Far out it is no one's land"), Wilds.Region.IsNone() && Wilds.Jurisdiction.IsNone() && !Wilds.bInTown);
	return true;
}

#endif

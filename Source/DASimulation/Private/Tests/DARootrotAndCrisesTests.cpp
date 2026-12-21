// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Misc/AutomationTest.h"
#include "World/DARootrotAndCrises.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDARootrotGraphSpreadTest, "DA.Simulation.World.RootrotSpreadAndSalt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDARootrotGraphSpreadTest::RunTest(const FString& Parameters)
{
	TMap<FName, FDARootrotNode> Graph;
	FDARootrotNode& Verge = Graph.Add(FName("Verge_01"));
	Verge.NodeId = FName("Verge_01");
	Verge.Kind = EDARootrotSiteKind::RoadVerge;
	Verge.Infestation = 0.8f;
	Verge.Neighbors = { FName("Drain_01"), FName("Well_01") };

	FDARootrotNode& Drain = Graph.Add(FName("Drain_01"));
	Drain.NodeId = FName("Drain_01");
	Drain.Kind = EDARootrotSiteKind::Drain;
	Drain.Infestation = 0.f;

	FDARootrotNode& Well = Graph.Add(FName("Well_01"));
	Well.NodeId = FName("Well_01");
	Well.Kind = EDARootrotSiteKind::WellRing;
	Well.bSalted = true;

	FDARootrotAndCrisesLogic::StepRootrotGraph(Graph, 0.25f, 1.0f);
	TestTrue(TEXT("Unsalted drain receives Rootrot spread"), Graph[FName("Drain_01")].Infestation > 0.2f);
	TestEqual(TEXT("Salted well ring blocks Rootrot spread"), Graph[FName("Well_01")].Infestation, 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAWorldCrisisResolutionTest, "DA.Simulation.World.CrisisResolution",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDAWorldCrisisResolutionTest::RunTest(const FString& Parameters)
{
	FDAWorldCrisisEvent Warlord;
	Warlord.CrisisId = 1;
	Warlord.Kind = EDAWorldCrisisKind::WarlordRises;
	Warlord.RegionId = FName("Region_Sundered");
	Warlord.Severity = 0.9f;

	TestFalse(TEXT("Partial contribution does not resolve"),
		FDARootrotAndCrisesLogic::AdvanceCrisisResolution(Warlord, 0.6f));
	TestTrue(TEXT("Full contribution resolves crisis"),
		FDARootrotAndCrisesLogic::AdvanceCrisisResolution(Warlord, 0.5f));
	TestTrue(TEXT("Resolved flag set"), Warlord.bResolved);
	return true;
}

#endif

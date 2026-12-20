// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for NPC activities (work loops and props at the errand's spot): reading the Activities section of
// NpcLooks.json and picking one per NPC. No world, no assets.
// Run: Automation RunTests DA.Simulation.NpcBody.Activities

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "SimulationNpc/DANpcActivities.h"

namespace DANpcActivitiesTests
{
	const TCHAR* SampleJson = TEXT(R"json({
		"Activities": [
			{ "Role": "Labourer", "Weight": 1, "Clips": [ "/Game/T/Dig.Dig", "/Game/T/Dig.Dig", "/Game/T/Rest.Rest" ],
			  "Prop": "/Game/T/Pickaxe.Pickaxe", "PropLocation": { "X": 1, "Y": 2, "Z": 3 }, "PropRotation": { "Pitch": 0, "Yaw": 90, "Roll": 0 } },
			{ "Role": "Labourer", "Weight": 1, "Clips": [ "/Game/T/Chop.Chop" ], "Prop": "/Game/T/Axe.Axe", "Socket": "hand_l" },
			{ "Role": "Smith", "Weight": 0, "Clips": [ "/Game/T/Never.Never" ] },
			{ "Clips": [ "/Game/T/Stand.Stand" ] },
			{ "Errand": "Market", "Clips": [ "/Game/T/Talk.Talk" ] }
		]
	})json");
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcActivitiesParseTest, "DA.Simulation.NpcBody.Activities.Parse",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDANpcActivitiesParseTest::RunTest(const FString& Parameters)
{
	TArray<FDANpcActivity> Activities;
	FString Error;
	TestTrue(TEXT("Sample parses"), FDANpcActivities::ParseJson(DANpcActivitiesTests::SampleJson, Activities, Error));
	if (!TestEqual(TEXT("Five activities"), Activities.Num(), 5))
	{
		return false;
	}
	TestEqual(TEXT("Errand defaults to Work"), Activities[0].Errand, EDANpcBodyErrand::Work);
	TestEqual(TEXT("Role read"), Activities[0].Role, FName(TEXT("Labourer")));
	TestEqual(TEXT("Repeated clips kept (weighting)"), Activities[0].Clips.Num(), 3);
	TestEqual(TEXT("Prop path"), Activities[0].Prop.ToString(), FString(TEXT("/Game/T/Pickaxe.Pickaxe")));
	TestEqual(TEXT("Socket defaults to the right hand"), Activities[0].Socket, FName(TEXT("hand_r")));
	TestEqual(TEXT("Own socket"), Activities[1].Socket, FName(TEXT("hand_l")));
	TestTrue(TEXT("Prop offset"), Activities[0].PropTransform.GetLocation().Equals(FVector(1.f, 2.f, 3.f)));
	TestTrue(TEXT("Prop turn"), FMath::IsNearlyEqual(Activities[0].PropTransform.Rotator().Yaw, 90.f, 0.01f));
	TestTrue(TEXT("No Role = any trade"), Activities[3].Role.IsNone());
	TestTrue(TEXT("No prop = hands free"), Activities[3].Prop.IsNull());
	TestEqual(TEXT("Market errand"), Activities[4].Errand, EDANpcBodyErrand::Market);

	TestFalse(TEXT("Unknown errand refused"), FDANpcActivities::ParseJson(TEXT(R"({"Activities":[{"Errand":"Sleep"}]})"), Activities, Error));
	TestTrue(TEXT("Empty file section is fine"), FDANpcActivities::ParseJson(TEXT("{}"), Activities, Error));
	TestEqual(TEXT("...and has nothing"), Activities.Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcActivitiesResolveTest, "DA.Simulation.NpcBody.Activities.Resolve",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDANpcActivitiesResolveTest::RunTest(const FString& Parameters)
{
	TArray<FDANpcActivity> Activities;
	FString Error;
	FDANpcActivities::ParseJson(DANpcActivitiesTests::SampleJson, Activities, Error);
	const FName Labourer(TEXT("Labourer"));

	int32 Diggers = 0;
	int32 Choppers = 0;
	for (int64 Id = 1; Id <= 400; ++Id)
	{
		const FDANpcActivity* A = FDANpcActivities::Resolve(Activities, Id, EDANpcBodyErrand::Work, Labourer);
		if (!TestNotNull(TEXT("Every labourer works"), A))
		{
			return false;
		}
		TestEqual(TEXT("Labourers get a labourer entry"), A->Role, Labourer);
		Diggers += A == &Activities[0] ? 1 : 0;
		Choppers += A == &Activities[1] ? 1 : 0;
		TestTrue(TEXT("Same NPC, same work every shift"), A == FDANpcActivities::Resolve(Activities, Id, EDANpcBodyErrand::Work, Labourer));
	}
	TestTrue(TEXT("Both labourer jobs are used"), Diggers > 100 && Choppers > 100);

	// Smith's only entry has weight 0, so smiths fall back to the catch-all.
	const FDANpcActivity* Smith = FDANpcActivities::Resolve(Activities, 7, EDANpcBodyErrand::Work, TEXT("Smith"));
	TestTrue(TEXT("Weight 0 never picked; catch-all instead"), Smith == &Activities[3]);
	TestTrue(TEXT("Unknown trade: catch-all"), FDANpcActivities::Resolve(Activities, 7, EDANpcBodyErrand::Work, TEXT("Bard")) == &Activities[3]);
	TestTrue(TEXT("Market errand gets the market entry"), FDANpcActivities::Resolve(Activities, 7, EDANpcBodyErrand::Market, Labourer) == &Activities[4]);
	TestNull(TEXT("Nothing for Home"), FDANpcActivities::Resolve(Activities, 7, EDANpcBodyErrand::Home, Labourer));
	TestNull(TEXT("No data: nothing"), FDANpcActivities::Resolve(TArray<FDANpcActivity>(), 7, EDANpcBodyErrand::Work, Labourer));
	return true;
}

#endif

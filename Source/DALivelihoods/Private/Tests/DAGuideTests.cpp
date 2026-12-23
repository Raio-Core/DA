// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// First-hour guide progress rules. Run: Automation RunTests DA.Livelihoods.Guide

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Guide/DAGuideLogic.h"

namespace DAGuideTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAGuideProgressTest, "DA.Livelihoods.Guide.Progress", DAGuideTests::Flags)
bool FDAGuideProgressTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("With no homeland screen, setting out comes first"), FDAGuideLogic::CurrentStep(0, false) == EDAGuideStep::SetOut);
	TestTrue(TEXT("With one, the homeland does"), FDAGuideLogic::CurrentStep(0, true) == EDAGuideStep::Homeland);

	// Any order: a craft before anything else also means they have set out.
	const uint8 Crafted = FDAGuideLogic::WithDone(0, EDAGuideStep::Craft);
	TestTrue(TEXT("Craft is done"), FDAGuideLogic::IsDone(Crafted, EDAGuideStep::Craft));
	TestTrue(TEXT("So is setting out"), FDAGuideLogic::IsDone(Crafted, EDAGuideStep::SetOut));
	TestFalse(TEXT("The homeland is not implied"), FDAGuideLogic::IsDone(Crafted, EDAGuideStep::Homeland));
	TestTrue(TEXT("The shopkeeper is next"), FDAGuideLogic::CurrentStep(Crafted, false) == EDAGuideStep::Shopkeeper);

	int32 Done = 0;
	int32 Total = 0;
	FDAGuideLogic::CountSteps(Crafted, false, Done, Total);
	TestEqual(TEXT("Two done"), Done, 2);
	TestEqual(TEXT("Out of five without the homeland"), Total, 5);

	uint8 All = Crafted;
	for (const EDAGuideStep Step : { EDAGuideStep::Shopkeeper, EDAGuideStep::Gather, EDAGuideStep::Job })
	{
		TestFalse(TEXT("Not finished early"), FDAGuideLogic::IsFinished(All, false));
		All = FDAGuideLogic::WithDone(All, Step);
	}
	TestTrue(TEXT("Finished"), FDAGuideLogic::IsFinished(All, false));
	TestFalse(TEXT("Not once a homeland is asked for"), FDAGuideLogic::IsFinished(All, true));
	TestTrue(TEXT("Picking one finishes it"), FDAGuideLogic::IsFinished(FDAGuideLogic::WithDone(All, EDAGuideStep::Homeland), true));

	TestEqual(TEXT("Count is not a step"), static_cast<int32>(FDAGuideLogic::WithDone(0, EDAGuideStep::Count)), 0);
	TestEqual(TEXT("Unknown saved bits are dropped"), static_cast<int32>(FDAGuideLogic::Sanitize(0xFF)), 0x3F);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAGuideSetOutTest, "DA.Livelihoods.Guide.SetOut", DAGuideTests::Flags)
bool FDAGuideSetOutTest::RunTest(const FString& Parameters)
{
	const FVector Start(1000.f, 1000.f, 0.f);
	const FVector Near = Start + FVector(500.f, 0.f, 0.f);
	const FVector Below = Start + FVector(0.f, 0.f, -5000.f);
	const FVector Far = Start + FVector(4000.f, 0.f, 0.f);

	TestFalse(TEXT("A few steps are not setting out"), FDAGuideLogic::HasSetOut(Start, Near, 3000.f, true, true, true));
	TestFalse(TEXT("Falling is not setting out"), FDAGuideLogic::HasSetOut(Start, Below, 3000.f, true, true, true));
	TestTrue(TEXT("Woke in town: walking off is enough"), FDAGuideLogic::HasSetOut(Start, Far, 3000.f, true, true, false));
	TestFalse(TEXT("Woke outside: they still have to reach a town"), FDAGuideLogic::HasSetOut(Start, Far, 3000.f, false, true, false));
	TestTrue(TEXT("Reached it"), FDAGuideLogic::HasSetOut(Start, Far, 3000.f, false, true, true));
	TestTrue(TEXT("A map with no town asks only for the walk"), FDAGuideLogic::HasSetOut(Start, Far, 3000.f, false, false, false));
	return true;
}

#endif

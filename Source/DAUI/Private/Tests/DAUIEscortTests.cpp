// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// The escort line on the HUD: which quest it guides, where the arrow points and what it says. No world is needed.
// Run: Automation RunTests DA.UI.Escort

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DAUIQuestLogic.h"

namespace DAUIEscortTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	FDAQuestView MakeEscort(int64 Id, EDAEscortStage Stage)
	{
		FDAQuestView Quest;
		Quest.QuestId = Id;
		Quest.Kind = EDAQuestKind::Escort;
		Quest.Status = EDAQuestStatus::Active;
		Quest.GiverName = TEXT("Edda");
		Quest.DestinationName = TEXT("Fell");
		Quest.DestinationLocation = FVector(1000.0, 0.0, 0.0);
		Quest.EscortedLocation = FVector(0.0, 500.0, 0.0);
		Quest.EscortStage = Stage;
		return Quest;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIEscortGuideTest, "DA.UI.Escort.StepAndTarget", DAUIEscortTests::TestFlags)
bool FDAUIEscortGuideTest::RunTest(const FString& Parameters)
{
	using namespace DAUIEscortTests;
	FDAQuestView Hunt;
	Hunt.Kind = EDAQuestKind::Hunt;
	Hunt.Status = EDAQuestStatus::Active;
	TestNull(TEXT("No escort, no guide"), DAUIQuestLogic::PickEscort({ Hunt }));
	TestTrue(TEXT("Nor a step"), DAUIQuestLogic::EscortStep(Hunt).IsEmpty());

	const TArray<FDAQuestView> Log = { Hunt, MakeEscort(1, EDAEscortStage::NotStarted), MakeEscort(2, EDAEscortStage::Following) };
	const FDAQuestView* Picked = DAUIQuestLogic::PickEscort(Log);
	TestTrue(TEXT("The one on the road comes first"), Picked && Picked->QuestId == 2);

	const FVector NpcAt(0.0, 900.0, 0.0);
	TestTrue(TEXT("Following: to the destination"), DAUIQuestLogic::EscortTarget(Log[2], &NpcAt).Equals(FVector(1000.0, 0.0, 0.0)));
	TestTrue(TEXT("Not started: to the NPC's body"), DAUIQuestLogic::EscortTarget(Log[1], &NpcAt).Equals(NpcAt));
	TestTrue(TEXT("Or where they were last"), DAUIQuestLogic::EscortTarget(Log[1], nullptr).Equals(Log[1].EscortedLocation));
	TestTrue(TEXT("Waiting: back to the NPC"), DAUIQuestLogic::EscortTarget(MakeEscort(3, EDAEscortStage::Waiting), &NpcAt).Equals(NpcAt));

	TestTrue(TEXT("Says where to"), DAUIQuestLogic::EscortStep(Log[2]).ToString().Contains(TEXT("Fell")));
	TestTrue(TEXT("Says whom to talk to"), DAUIQuestLogic::EscortStep(Log[1]).ToString().Contains(TEXT("Edda")));
	for (const EDAQuestResult Result : { EDAQuestResult::EscortStarted, EDAQuestResult::EscortUnavailable, EDAQuestResult::TooFarFromEscort,
		EDAQuestResult::EscortStopped, EDAQuestResult::EscortArrived })
	{
		TestTrue(TEXT("Every escort result has words"), DAUIQuestLogic::IsEscortResult(Result) && !DAUIQuestLogic::QuestResult(Result).IsEmpty());
	}
	TestFalse(TEXT("Losing them is bad news"), DAUIQuestLogic::IsGoodResult(EDAQuestResult::EscortStopped));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIEscortArrowTest, "DA.UI.Escort.ArrowAndDistance", DAUIEscortTests::TestFlags)
bool FDAUIEscortArrowTest::RunTest(const FString& Parameters)
{
	const FVector From = FVector::ZeroVector;
	const auto Points = [&](const FVector& Target, float Yaw, float Expected)
	{
		return FMath::Abs(FMath::UnwindDegrees(DAUIQuestLogic::ArrowDegrees(From, Target, Yaw) - Expected)) < 0.01f;
	};
	TestTrue(TEXT("Ahead"), Points(FVector(100.0, 0.0, 0.0), 0.f, 0.f));
	TestTrue(TEXT("To the right"), Points(FVector(0.0, 100.0, 0.0), 0.f, 90.f));
	TestTrue(TEXT("To the left once turned"), Points(FVector(100.0, 0.0, 0.0), 90.f, -90.f));
	TestTrue(TEXT("Behind"), Points(FVector(-100.0, 0.0, 0.0), 0.f, 180.f));
	TestTrue(TEXT("Height does not matter, nor a full turn"), Points(FVector(100.0, 0.0, 5000.0), 360.f, 0.f));
	TestTrue(TEXT("Standing on it"), Points(From, 45.f, 0.f));
	TestEqual(TEXT("Metres"), DAUIQuestLogic::Distance(24000.0).ToString(), FString(TEXT("240 m")));
	TestTrue(TEXT("Kilometres"), DAUIQuestLogic::Distance(130000.0).ToString().Contains(TEXT("km")));
	return true;
}

#endif

// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Words and directions of the first-hour guide. Run: Automation RunTests DA.UI.Guide

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DADialogue.h"
#include "Guide/DAUIGuideHintQueue.h"
#include "Guide/DAUIGuideText.h"

namespace DAUIGuideTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	FDADialogueResult MakeTalk(EDADialogueTopic Second)
	{
		FDADialogueResult Talk;
		Talk.Lines.SetNum(2);
		Talk.Lines[0].Text = TEXT("Well met.");
		Talk.Lines[1].Topic = Second;
		Talk.Lines[1].Text = TEXT("Second.");
		return Talk;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIGuideWayTest, "DA.UI.Guide.Way", DAUIGuideTests::TestFlags)
bool FDAUIGuideWayTest::RunTest(const FString& Parameters)
{
	const FVector Here(5000.f, 5000.f, 0.f);
	TestEqual(TEXT("Near"), DAUIGuideText::Way(Here, Here + FVector(900.f, 0.f, 0.f)).ToString(), FString(TEXT("close by")));
	TestEqual(TEXT("+X is north"), DAUIGuideText::Way(Here, Here + FVector(12100.f, 0.f, 0.f)).ToString(), FString(TEXT("about 120 paces north")));
	TestEqual(TEXT("+Y is east"), DAUIGuideText::Way(Here, Here + FVector(0.f, 5000.f, 0.f)).ToString(), FString(TEXT("about 50 paces east")));
	TestEqual(TEXT("-Y is west"), DAUIGuideText::Way(Here, Here + FVector(0.f, -5000.f, 0.f)).ToString(), FString(TEXT("about 50 paces west")));
	TestTrue(TEXT("South-west"), DAUIGuideText::Way(Here, Here + FVector(-5000.f, -5000.f, 0.f)).ToString().EndsWith(TEXT("south-west")));
	TestTrue(TEXT("Just west of north is still north"), DAUIGuideText::Way(Here, Here + FVector(10000.f, -500.f, 0.f)).ToString().EndsWith(TEXT("paces north")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIGuideWordsTest, "DA.UI.Guide.Words", DAUIGuideTests::TestFlags)
bool FDAUIGuideWordsTest::RunTest(const FString& Parameters)
{
	for (uint8 Index = 0; Index < static_cast<uint8>(EDAGuideStep::Count); ++Index)
	{
		const EDAGuideStep Step = static_cast<EDAGuideStep>(Index);
		TestFalse(TEXT("Every step has a title"), DAUIGuideText::StepTitle(Step).IsEmpty());
		TestFalse(TEXT("Every step has a hint"), DAUIGuideText::StepHint(Step, false).IsEmpty());
	}
	TestTrue(TEXT("Nothing to say once it is over"), DAUIGuideText::NpcLineWithWay(EDAGuideStep::Count, 0, FText::FromString(TEXT("north"))).IsEmpty());
	TestTrue(TEXT("Directions are added when known"), DAUIGuideText::NpcLineWithWay(EDAGuideStep::Job, 0, FText::FromString(TEXT("close by"))).ToString().EndsWith(TEXT("Look close by.")));
	TestFalse(TEXT("The hostile don't help"), DAUIGuideText::WouldHelp(EDANpcGreeting::Hostile));

	const FText Hint = FText::FromString(TEXT("Try the board."));
	FDADialogueResult Friendly = DAUIGuideTests::MakeTalk(EDADialogueTopic::Quest);
	DAUIGuideText::AddHint(Friendly, Hint);
	TestEqual(TEXT("One line added"), Friendly.Lines.Num(), 3);
	TestEqual(TEXT("Right after the greeting"), Friendly.Lines[1].Text, Hint.ToString());
	TestTrue(TEXT("The quest line still follows"), Friendly.Lines[2].Topic == EDADialogueTopic::Quest);

	FDADialogueResult Angry = DAUIGuideTests::MakeTalk(EDADialogueTopic::Accusation);
	DAUIGuideText::AddHint(Angry, Hint);
	TestEqual(TEXT("No help for someone they accuse"), Angry.Lines.Num(), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIGuideHintQueueTest, "DA.UI.Guide.Hints", DAUIGuideTests::TestFlags)
bool FDAUIGuideHintQueueTest::RunTest(const FString& Parameters)
{
	auto Make = [](const TCHAR* Id, float Seconds, int32 Priority) { return FDAUIGuideHint{FName(Id), FText::FromString(Id), Seconds, Priority}; };
	auto Shows = [this](const TCHAR* What, const FDAUIGuideHint* Hint, const TCHAR* Id)
	{
		TestEqual(What, Hint ? Hint->Id : FName(NAME_None), FName(Id));
	};

	FDAUIGuideHintQueue Queue;
	TestTrue(TEXT("Nothing to show"), Queue.Tick(1.f) == nullptr);
	Queue.Add(Make(TEXT("First"), 5.f, 0));
	Queue.Add(Make(TEXT("Second"), 0.f, 0));
	Queue.Add(Make(TEXT("First"), 5.f, 0));
	TestEqual(TEXT("The same hint is not queued twice"), Queue.Num(), 2);
	Shows(TEXT("In the order they came"), Queue.Tick(4.f), TEXT("First"));

	Queue.Add(Make(TEXT("Urgent"), 5.f, 10));
	Shows(TEXT("An urgent one goes in front"), Queue.Tick(1.f), TEXT("Urgent"));
	Queue.Dismiss();
	Shows(TEXT("The other comes back with its full time"), Queue.Tick(4.f), TEXT("First"));
	Shows(TEXT("Then its time is up"), Queue.Tick(2.f), TEXT("Second"));
	Shows(TEXT("No time limit"), Queue.Tick(1000.f), TEXT("Second"));
	Queue.Dismiss();
	TestTrue(TEXT("Dismissed"), Queue.Tick(1.f) == nullptr);

	TestFalse(TEXT("Key names are filled in"), DAUIGuideText::WithKeys(FText::FromString(TEXT("Press {Map}."))).ToString().Contains(TEXT("{")));
	return true;
}

#endif

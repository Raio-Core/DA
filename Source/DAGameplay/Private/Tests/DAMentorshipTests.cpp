// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Misc/AutomationTest.h"
#include "Skills/DAMentorship.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAMentorshipSparringTest, "DA.Gameplay.Skills.MentorshipSparring",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDAMentorshipSparringTest::RunTest(const FString& Parameters)
{
	const FDASparringOutcome Invalid = FDAMentorshipLogic::ComputeSparringGain(15.f, 20.f, 1.0f, true);
	TestFalse(TEXT("Lower-level mentor cannot teach higher-level student"), Invalid.bValid);

	const FDASparringOutcome Valid = FDAMentorshipLogic::ComputeSparringGain(40.f, 10.f, 1.0f, true);
	TestTrue(TEXT("Higher-level mentor teaches apprentice"), Valid.bValid);
	TestTrue(TEXT("Apprentice receives boosted gain"), Valid.ApprenticeGain > 1.5f);
	TestTrue(TEXT("Mentor receives mutual practice insight"), Valid.MentorGain > 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASkillTreatiseTest, "DA.Gameplay.Skills.SkillTreatises",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDASkillTreatiseTest::RunTest(const FString& Parameters)
{
	FDASkillTreatise Treatise;
	TestFalse(TEXT("Novice under level 10 cannot author treatise"),
		FDAMentorshipLogic::AuthorTreatise(FName("Skill_Smithing"), TEXT("Aldric"), 5.f, 3, Treatise));

	TestTrue(TEXT("Master level 60 authors 2-chapter treatise"),
		FDAMentorshipLogic::AuthorTreatise(FName("Skill_Smithing"), TEXT("Aldric"), 60.f, 2, Treatise));
	TestEqual(TEXT("Max teachable level is 85% of author level"), Treatise.MaxTeachableLevel, 51.f);

	const float Gain1 = FDAMentorshipLogic::StudyTreatise(Treatise, 20.f, 2.0f);
	TestEqual(TEXT("First study grants 2.0"), Gain1, 2.0f);
	TestEqual(TEXT("1 chapter remains"), Treatise.ChaptersRemaining, 1);

	const float TooHigh = FDAMentorshipLogic::StudyTreatise(Treatise, 51.f, 2.0f);
	TestEqual(TEXT("Cannot study past treatise cap"), TooHigh, 0.f);
	TestEqual(TEXT("Refused study does not consume chapter"), Treatise.ChaptersRemaining, 1);
	return true;
}

#endif

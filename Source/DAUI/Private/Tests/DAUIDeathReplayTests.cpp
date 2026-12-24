// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// What the death replay says and where it draws things. No world or widget is needed.
// Run: Window > Test Automation, filter "DA.UI.DeathReplay".

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DAUIDeathReplayLogic.h"

namespace DAUIDeathReplayTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	FDAReplayHit MakeHit(EDACombatHitOutcome Outcome, uint16 TimeMs = 5000)
	{
		FDAReplayHit Hit;
		Hit.Outcome = static_cast<uint8>(Outcome);
		Hit.TimeMs = TimeMs;
		Hit.Damage = 28.f;
		Hit.Maths.Base = 40.f;
		return Hit;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIDeathReplayChoiceTest, "DA.UI.DeathReplay.Choice", DAUIDeathReplayTests::Flags)
bool FDAUIDeathReplayChoiceTest::RunTest(const FString& Parameters)
{
	using namespace DAUIDeathReplayLogic;
	TestFalse(TEXT("Off is off"), IsWanted(EDADeathReplayChoice::Off, false));
	TestTrue(TEXT("Enemies only: an enemy"), IsWanted(EDADeathReplayChoice::AgainstEnemies, false));
	TestFalse(TEXT("Enemies only: a player"), IsWanted(EDADeathReplayChoice::AgainstEnemies, true));
	TestTrue(TEXT("Always: a player"), IsWanted(EDADeathReplayChoice::Always, true));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIDeathReplayMotionTest, "DA.UI.DeathReplay.Motion", DAUIDeathReplayTests::Flags)
bool FDAUIDeathReplayMotionTest::RunTest(const FString& Parameters)
{
	using namespace DAUIDeathReplayLogic;
	FDAReplayBody Body;
	FDAReplayStep Step;
	Step.TimeMs = 1000;
	Body.Steps.Add(Step);
	Step.TimeMs = 2000;
	Step.X = 200;
	Body.Steps.Add(Step);

	FVector2D Place;
	float Yaw = 0.f;
	EDAReplayPose Pose = EDAReplayPose::None;
	TestFalse(TEXT("Nobody is shown before their first record"), StepAt(Body, 0.5f, Place, Yaw, Pose));
	TestTrue(TEXT("Between two records"), StepAt(Body, 1.5f, Place, Yaw, Pose));
	TestTrue(TEXT("they are in between"), Place.Equals(FVector2D(100.0, 0.0), 0.5));
	TestTrue(TEXT("After the last"), StepAt(Body, 9.f, Place, Yaw, Pose));
	TestTrue(TEXT("they stay put"), Place.Equals(FVector2D(200.0, 0.0), 0.5));

	TestTrue(TEXT("The middle is the middle"), ToPlan(FVector2D::ZeroVector, 1000.0, 300.0).Equals(FVector2D(150.0, 150.0), 0.01));
	TestTrue(TEXT("North is up"), ToPlan(FVector2D(1000.0, 0.0), 1000.0, 300.0).Equals(FVector2D(150.0, 0.0), 0.01));
	TestTrue(TEXT("East is right"), ToPlan(FVector2D(0.0, 1000.0), 1000.0, 300.0).Equals(FVector2D(300.0, 150.0), 0.01));
	TestTrue(TEXT("Too far off sticks to the edge"), ToPlan(FVector2D(9000.0, 0.0), 1000.0, 300.0).Equals(FVector2D(150.0, 0.0), 0.01));

	FDADeathReplay Replay;
	TestEqual(TEXT("No blows: from the start"), StartSeconds(Replay, 1.5f), 0.f);
	Replay.Hits.Add(DAUIDeathReplayTests::MakeHit(EDACombatHitOutcome::Hit, 5000));
	TestEqual(TEXT("The quiet before the first blow is skipped"), StartSeconds(Replay, 1.5f), 3.5f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIDeathReplayMathsTest, "DA.UI.DeathReplay.Maths", DAUIDeathReplayTests::Flags)
bool FDAUIDeathReplayMathsTest::RunTest(const FString& Parameters)
{
	using namespace DAUIDeathReplayLogic;
	FDAReplayHit Hit = DAUIDeathReplayTests::MakeHit(EDACombatHitOutcome::Hit);
	Hit.Maths.Armour = 0.7f;
	Hit.Armour = EDAArmourClass::Mail;
	FString Text = Maths(Hit).ToString();
	TestTrue(TEXT("Starts from the weapon"), Text.StartsWith(TEXT("40")));
	TestTrue(TEXT("names the armour"), Text.Contains(TEXT("your mail")));
	TestTrue(TEXT("ends with what got through"), Text.EndsWith(TEXT("= 28")));
	TestFalse(TEXT("and says nothing of steps that changed nothing"), Text.Contains(TEXT("critical")));

	Hit.Maths.Base = 0.f;
	Text = Maths(Hit).ToString();
	TestTrue(TEXT("A player's strength stays unknown"), Text.StartsWith(TEXT("?")));
	TestTrue(TEXT("A dodge has no sum"), Maths(DAUIDeathReplayTests::MakeHit(EDACombatHitOutcome::Avoided)).IsEmpty());

	Hit.HealthBefore = 28.f;
	Hit.StaminaBefore = 10.f;
	Hit.StaminaAfter = 10.f;
	const FString Spent = Cost(Hit).ToString();
	TestTrue(TEXT("Lost health is told"), Spent.Contains(TEXT("health 28 to 0")));
	TestFalse(TEXT("unspent stamina isn't"), Spent.Contains(TEXT("stamina")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIDeathReplayLessonTest, "DA.UI.DeathReplay.Lesson", DAUIDeathReplayTests::Flags)
bool FDAUIDeathReplayLessonTest::RunTest(const FString& Parameters)
{
	using namespace DAUIDeathReplayLogic;
	using DAUIDeathReplayTests::MakeHit;
	FDADeathReplay Replay;
	Replay.Hits.Add(MakeHit(EDACombatHitOutcome::Hit));
	TestTrue(TEXT("One plain blow teaches nothing, so nothing is said"), Lesson(Replay).IsEmpty());

	Replay.Hits.Add(MakeHit(EDACombatHitOutcome::Hit));
	TestTrue(TEXT("Never defending"), Lesson(Replay).ToString().Contains(TEXT("never blocked")));

	Replay.Hits.Last().bPastGuardArc = true;
	TestTrue(TEXT("Struck from the side"), Lesson(Replay).ToString().Contains(TEXT("outside your guard")));

	Replay.Hits.Last().Maths.Stance = 1.5f;
	TestTrue(TEXT("Caught reeling"), Lesson(Replay).ToString().Contains(TEXT("reeling")));

	FDAReplayHit Broken = MakeHit(EDACombatHitOutcome::GuardBroken);
	Broken.StaminaBefore = 8.f;
	Replay.Hits.Insert(Broken, 0);
	TestTrue(TEXT("Running out of stamina comes first"), Lesson(Replay).ToString().Contains(TEXT("stamina ran out")));

	Replay.Hits = { MakeHit(EDACombatHitOutcome::Blocked), MakeHit(EDACombatHitOutcome::Hit) };
	Replay.Bodies.SetNum(4);
	TestTrue(TEXT("Three against one"), Lesson(Replay).ToString().Contains(TEXT("3 of them")));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS

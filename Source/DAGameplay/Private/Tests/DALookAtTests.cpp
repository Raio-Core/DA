// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for the look-at math NPC bodies turn their heads with. No world needed.
// Run: Automation RunTests DA.Gameplay.Animation.LookAt

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Animation/DALookAt.h"

namespace DALookAtTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDALookAtAnglesTest, "DA.Gameplay.Animation.LookAt.Angles", DALookAtTests::TestFlags)
bool FDALookAtAnglesTest::RunTest(const FString& Parameters)
{
	const FVector Eye(0.0, 0.0, 160.0);
	const FDALookAngles Ahead = FDALookAtMath::AnglesTo(Eye, 0.f, FVector(500.0, 0.0, 160.0));
	TestEqual(TEXT("Straight ahead: no yaw"), Ahead.Yaw, 0.f, 0.01f);
	TestEqual(TEXT("Straight ahead: no pitch"), Ahead.Pitch, 0.f, 0.01f);

	const FDALookAngles Right = FDALookAtMath::AnglesTo(Eye, 0.f, FVector(0.0, 500.0, 160.0));
	TestEqual(TEXT("+Y is to the right: yaw +90"), Right.Yaw, 90.f, 0.01f);

	const FDALookAngles Left = FDALookAtMath::AnglesTo(Eye, 0.f, FVector(0.0, -500.0, 160.0));
	TestEqual(TEXT("-Y is to the left: yaw -90"), Left.Yaw, -90.f, 0.01f);

	const FDALookAngles Up = FDALookAtMath::AnglesTo(Eye, 0.f, FVector(100.0, 0.0, 260.0));
	TestEqual(TEXT("Up 45 degrees"), Up.Pitch, 45.f, 0.01f);

	// Facing matters: a body facing +Y sees +Y straight ahead and +X on its left.
	const FDALookAngles FacingRight = FDALookAtMath::AnglesTo(Eye, 90.f, FVector(0.0, 500.0, 160.0));
	TestEqual(TEXT("Facing the target: no yaw"), FacingRight.Yaw, 0.f, 0.01f);
	const FDALookAngles SeenLeft = FDALookAtMath::AnglesTo(Eye, 90.f, FVector(500.0, 0.0, 160.0));
	TestEqual(TEXT("+X is on the left of a body facing +Y"), SeenLeft.Yaw, -90.f, 0.01f);

	// Wraps through 180: facing 170, target at world yaw -170 is 20 degrees to the right, not 340 to the left.
	const FDALookAngles Wrapped = FDALookAtMath::AnglesTo(Eye, 170.f, Eye + FVector(-984.8, -173.6, 0.0));
	TestEqual(TEXT("Yaw wraps through 180"), Wrapped.Yaw, 20.f, 0.05f);

	const FDALookAngles Same = FDALookAtMath::AnglesTo(Eye, 33.f, Eye);
	TestTrue(TEXT("Same point: no turn"), Same.IsNearlyZero());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDALookAtSplitTest, "DA.Gameplay.Animation.LookAt.SplitHeadAndEyes", DALookAtTests::TestFlags)
bool FDALookAtSplitTest::RunTest(const FString& Parameters)
{
	FDALookAtLimits Limits;
	Limits.MaxHeadYaw = 60.f;
	Limits.MaxHeadPitch = 20.f;
	Limits.MaxEyeYaw = 20.f;
	Limits.MaxEyePitch = 10.f;
	Limits.ReleaseMargin = 10.f;

	FDALookAngles Head;
	FDALookAngles Eyes;
	FDALookAtMath::Split(FDALookAngles(30.f, -10.f), Limits, 1.f, Head, Eyes);
	TestEqual(TEXT("Within head reach: head takes it all (yaw)"), Head.Yaw, 30.f);
	TestEqual(TEXT("Within head reach: head takes it all (pitch)"), Head.Pitch, -10.f);
	TestTrue(TEXT("Within head reach: eyes stay"), Eyes.IsNearlyZero());

	FDALookAtMath::Split(FDALookAngles(75.f, 25.f), Limits, 1.f, Head, Eyes);
	TestEqual(TEXT("Beyond head reach: head at its limit"), Head.Yaw, 60.f);
	TestEqual(TEXT("Beyond head reach: eyes take the rest"), Eyes.Yaw, 15.f);
	TestEqual(TEXT("Head pitch limit"), Head.Pitch, 20.f);
	TestEqual(TEXT("Eyes take the rest of the pitch"), Eyes.Pitch, 5.f);

	FDALookAtMath::Split(FDALookAngles(-150.f, -80.f), Limits, 1.f, Head, Eyes);
	TestEqual(TEXT("Far left: head clamped"), Head.Yaw, -60.f);
	TestEqual(TEXT("Far left: eyes clamped"), Eyes.Yaw, -20.f);
	TestEqual(TEXT("Far down: eyes clamped"), Eyes.Pitch, -10.f);

	FDALookAtMath::Split(FDALookAngles(50.f, 0.f), Limits, 0.5f, Head, Eyes);
	TestEqual(TEXT("Walking: head yaw limit scaled"), Head.Yaw, 30.f);
	TestEqual(TEXT("Walking: eyes take the rest"), Eyes.Yaw, 20.f);

	TestTrue(TEXT("Reach: 85 = 60 + 20 + 5 margin"), FDALookAtMath::CanReach(FDALookAngles(85.f, 0.f), Limits));
	TestFalse(TEXT("Reach: 95 is past head, eyes and margin"), FDALookAtMath::CanReach(FDALookAngles(95.f, 0.f), Limits));
	TestFalse(TEXT("Reach: behind"), FDALookAtMath::CanReach(FDALookAngles(-170.f, 0.f), Limits));
	TestFalse(TEXT("Reach: straight up"), FDALookAtMath::CanReach(FDALookAngles(0.f, 70.f), Limits));
	TestFalse(TEXT("Reach: walking shrinks it"), FDALookAtMath::CanReach(FDALookAngles(85.f, 0.f), Limits, 0.5f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDALookAtStepTest, "DA.Gameplay.Animation.LookAt.EasesAndCapsSpeed", DALookAtTests::TestFlags)
bool FDALookAtStepTest::RunTest(const FString& Parameters)
{
	const FDALookAngles Target(60.f, -20.f);
	FDALookAngles Current;
	float LastGap = 1000.f;
	bool bAlwaysCloser = true;
	bool bNeverOvershoots = true;
	bool bCapRespected = true;
	for (int32 Frame = 0; Frame < 240; ++Frame)
	{
		const FDALookAngles Next = FDALookAtMath::StepToward(Current, Target, 5.f, 90.f, 1.f / 60.f);
		bCapRespected &= FMath::Abs(Next.Yaw - Current.Yaw) <= 1.5f + 1.e-3f && FMath::Abs(Next.Pitch - Current.Pitch) <= 1.5f + 1.e-3f;
		bNeverOvershoots &= Next.Yaw <= Target.Yaw + 1.e-3f && Next.Pitch >= Target.Pitch - 1.e-3f;
		const float Gap = FMath::Abs(Target.Yaw - Next.Yaw) + FMath::Abs(Target.Pitch - Next.Pitch);
		bAlwaysCloser &= Gap < LastGap || Gap == 0.f;
		LastGap = Gap;
		Current = Next;
	}
	TestTrue(TEXT("Each frame closer"), bAlwaysCloser);
	TestTrue(TEXT("Never past the target"), bNeverOvershoots);
	TestTrue(TEXT("At most 90 deg/s (1.5 per frame at 60 fps)"), bCapRespected);
	TestEqual(TEXT("Arrives (yaw)"), Current.Yaw, Target.Yaw);
	TestEqual(TEXT("Arrives (pitch)"), Current.Pitch, Target.Pitch);

	const FDALookAngles Still = FDALookAtMath::StepToward(FDALookAngles(10.f, 5.f), Target, 5.f, 90.f, 0.f);
	TestEqual(TEXT("No time, no move"), Still.Yaw, 10.f);

	// A long hitch can't swing the head past the target.
	const FDALookAngles Hitch = FDALookAtMath::StepToward(FDALookAngles(), Target, 5.f, 10000.f, 2.f);
	TestEqual(TEXT("Big step lands on the target"), Hitch.Yaw, Target.Yaw);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS

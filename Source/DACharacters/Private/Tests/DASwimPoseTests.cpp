// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Misc/AutomationTest.h"
#include "DASwimPose.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASwimPoseTest, "DA.Characters.Movement.SwimPose",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDASwimPoseTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("On land the body is upright"), FDASwimPose::TargetLean(false, 220.0, 220.0), 0.f);
	TestEqual(TEXT("Treading water is upright"), FDASwimPose::TargetLean(true, 10.0, 220.0), 0.f);
	TestEqual(TEXT("At speed the body lies down"), FDASwimPose::TargetLean(true, 220.0, 220.0), 1.f);
	TestEqual(TEXT("No speed limit, no lean"), FDASwimPose::TargetLean(true, 220.0, 0.0), 0.f);

	// As the player Blueprint has it: feet at the bottom of the capsule, mesh facing its own +Y.
	const FVector Feet(0.0, 0.0, -96.0);
	const FQuat Facing = FRotator(0.f, -90.f, 0.f).Quaternion();
	const FTransform Upright = FDASwimPose::MeshTransform(Feet, Facing, 0.f);
	TestTrue(TEXT("Upright changes nothing"), Upright.GetLocation().Equals(Feet, 0.01) && Upright.GetRotation().Equals(Facing, 0.001));

	const FTransform Lying = FDASwimPose::MeshTransform(Feet, Facing, 1.f);
	const FVector Head = Lying.TransformPosition(FVector(0.0, 0.0, 170.0));
	TestTrue(TEXT("The feet trail behind"), Lying.GetLocation().X < -100.0);
	TestTrue(TEXT("The feet rise"), Lying.GetLocation().Z > -20.0);
	TestTrue(TEXT("The head leads"), Head.X > 20.0);
	TestTrue(TEXT("The head stays near the surface, above the shoulders"), Head.Z > 45.0);
	return true;
}

#endif

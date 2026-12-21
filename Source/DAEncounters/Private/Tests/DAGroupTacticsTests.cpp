// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Misc/AutomationTest.h"
#include "Enemies/DAGroupTacticsAndBoss.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAGroupTacticsAndBossTest, "DA.Encounters.AI.GroupTacticsAndBossPhases",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDAGroupTacticsAndBossTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Member 0 is Vanguard"),
		FDAGroupTacticsAndBossLogic::AssignPackRole(0, 1.0f, 4, 4), EDAPackRole::Vanguard);
	TestEqual(TEXT("Member 1 is FlankLeft"),
		FDAGroupTacticsAndBossLogic::AssignPackRole(1, 1.0f, 4, 4), EDAPackRole::FlankLeft);
	TestEqual(TEXT("Member 2 is FlankRight"),
		FDAGroupTacticsAndBossLogic::AssignPackRole(2, 1.0f, 4, 4), EDAPackRole::FlankRight);
	TestEqual(TEXT("Sole wounded survivor retreats"),
		FDAGroupTacticsAndBossLogic::AssignPackRole(0, 0.40f, 1, 4), EDAPackRole::Retreating);

	const FVector FlankPos = FDAGroupTacticsAndBossLogic::ComputeTacticalPosition(
		FVector::ZeroVector, FVector::ForwardVector, EDAPackRole::FlankRight, 200.f);
	TestTrue(TEXT("FlankRight offsets along +Y"), FMath::IsNearlyEqual(FlankPos.Y, 200.f, 0.1f));

	TestEqual(TEXT("Boss 80% HP is Phase 1"),
		FDAGroupTacticsAndBossLogic::EvaluateBossPhase(0.80f), EDABossPhase::Phase1_Guarded);
	TestEqual(TEXT("Boss 50% HP is Phase 2"),
		FDAGroupTacticsAndBossLogic::EvaluateBossPhase(0.50f), EDABossPhase::Phase2_Enraged);
	TestEqual(TEXT("Boss 20% HP is Phase 3"),
		FDAGroupTacticsAndBossLogic::EvaluateBossPhase(0.20f), EDABossPhase::Phase3_Desperate);

	float HpMult = 0.f;
	float DmgMult = 0.f;
	FDAGroupTacticsAndBossLogic::ComputeDelveBossScaling(5, HpMult, DmgMult);
	TestTrue(TEXT("5-player delve scales boss HP above 3x"), HpMult >= 3.1f);
	TestTrue(TEXT("5-player delve keeps damage scaling modest"), DmgMult <= 1.5f);
	return true;
}

#endif

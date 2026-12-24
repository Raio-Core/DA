// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Crows gather over distressed settlements: bird density and where new flocks land. Pure: no world.
// Run: Automation RunTests DA.Encounters.Wildlife.Crows

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Wildlife/DACrowAttraction.h"

namespace DACrowAttractionTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACrowDensityTest, "DA.Encounters.Wildlife.Crows.Density", DACrowAttractionTests::Flags)

bool FDACrowDensityTest::RunTest(const FString& Parameters)
{
	FDACrowRules Rules;
	Rules.CalmDensity = 0.5f;
	Rules.PeakDensity = 1.5f;
	Rules.RangeCm = 10000.f;
	TArray<FDACrowAttractor> None;
	TestTrue(TEXT("Nothing near: calm density"), FMath::IsNearlyEqual(FDACrowAttraction::DensityAt(None, FVector::ZeroVector, Rules), 0.5f));

	TArray<FDACrowAttractor> Dying;
	Dying.Emplace(FVector(20000.f, 0.f, 0.f), 3000.f, 1.f);
	TestTrue(TEXT("Inside a dying village: peak density"), FMath::IsNearlyEqual(FDACrowAttraction::DensityAt(Dying, FVector(19000.f, 0.f, 0.f), Rules), 1.5f));
	TestTrue(TEXT("Halfway out of range: half strength"), FMath::IsNearlyEqual(FDACrowAttraction::StrengthAt(Dying, FVector(12000.f, 0.f, 0.f), Rules), 0.5f, 0.01f));
	TestTrue(TEXT("Far beyond range: calm"), FMath::IsNearlyEqual(FDACrowAttraction::DensityAt(Dying, FVector(-50000.f, 0.f, 0.f), Rules), 0.5f));

	TArray<FDACrowAttractor> Uneasy;
	Uneasy.Emplace(FVector::ZeroVector, 3000.f, 0.3f);
	TestTrue(TEXT("A merely uneasy village draws fewer crows"), FDACrowAttraction::DensityAt(Uneasy, FVector::ZeroVector, Rules) < 1.f);
	Uneasy.Emplace(FVector::ZeroVector, 3000.f, 0.f);
	TestTrue(TEXT("A weightless attractor adds nothing"), FMath::IsNearlyEqual(FDACrowAttraction::StrengthAt(Uneasy, FVector::ZeroVector, Rules), 0.3f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACrowFlockCentreTest, "DA.Encounters.Wildlife.Crows.FlockCentre", DACrowAttractionTests::Flags)

bool FDACrowFlockCentreTest::RunTest(const FString& Parameters)
{
	FDACrowRules Rules;
	Rules.RangeCm = 10000.f;
	Rules.DrawChance = 1.f;
	TArray<FDACrowAttractor> Attractors;
	Attractors.Emplace(FVector(5000.f, 0.f, 0.f), 1000.f, 1.f);
	const FVector Player = FVector::ZeroVector;

	FVector Centre;
	TestTrue(TEXT("Drawn to the dying village"), FDACrowAttraction::PickFlockCentre(Attractors, Player, Rules, 2000.f, 4000.f, 20000.f, 0.1f, 0.5f, 0.25f, 1.f, Centre));
	TestTrue(TEXT("Lands inside its radius"), FVector::Dist2D(Centre, Attractors[0].Location) <= 1000.f + 1.f);

	TestTrue(TEXT("Pulled in to the keep distance"), FDACrowAttraction::PickFlockCentre(Attractors, Player, Rules, 2000.f, 4000.f, 3000.f, 0.f, 0.f, 0.f, 0.f, Centre));
	TestTrue(TEXT("No further than the keep distance"), FVector::Dist2D(Centre, Player) <= 3000.f + 1.f);

	TestFalse(TEXT("A failed draw roll falls back to the ring"), FDACrowAttraction::PickFlockCentre(Attractors, Player, Rules, 2000.f, 4000.f, 20000.f, 1.f, 0.f, 0.f, 0.5f, Centre));
	TestTrue(TEXT("Ring distance as before"), FMath::IsNearlyEqual(static_cast<float>(FVector::Dist2D(Centre, Player)), 3000.f, 1.f));

	TArray<FDACrowAttractor> None;
	TestFalse(TEXT("No attractors: plain ring"), FDACrowAttraction::PickFlockCentre(None, Player, Rules, 2000.f, 4000.f, 20000.f, 0.f, 0.f, 0.f, 0.f, Centre));
	TestTrue(TEXT("Nearest ring distance"), FMath::IsNearlyEqual(static_cast<float>(FVector::Dist2D(Centre, Player)), 2000.f, 1.f));

	// Two attractors: the pick roll chooses by strength.
	TArray<FDACrowAttractor> Two;
	Two.Emplace(FVector(4000.f, 0.f, 0.f), 100.f, 1.f);
	Two.Emplace(FVector(-4000.f, 0.f, 0.f), 100.f, 1.f);
	FVector First;
	FVector Second;
	FDACrowAttraction::PickFlockCentre(Two, Player, Rules, 0.f, 0.f, 20000.f, 0.f, 0.1f, 0.f, 0.f, First);
	FDACrowAttraction::PickFlockCentre(Two, Player, Rules, 0.f, 0.f, 20000.f, 0.f, 0.9f, 0.f, 0.f, Second);
	TestTrue(TEXT("Low roll: first attractor"), First.X > 0.f);
	TestTrue(TEXT("High roll: second attractor"), Second.X < 0.f);
	return true;
}

#endif

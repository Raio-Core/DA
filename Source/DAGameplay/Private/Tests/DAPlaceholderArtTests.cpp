// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Placeholder art: which meshes count as stand-ins, which row wins, and where the pack mesh is put.
// Run: filter "DA.Gameplay.Art".

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Art/DAPlaceholderArtRules.h"

namespace DAPlaceholderArtTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	/** An engine shape: 100 cm across, pivot in the middle. */
	const FBox EngineCube(FVector(-50.0), FVector(50.0));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPlaceholderArtPathsTest, "DA.Gameplay.Art.Paths", DAPlaceholderArtTests::TestFlags)
bool FDAPlaceholderArtPathsTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("Engine cube"), FDAPlaceholderArtRules::IsPlaceholderMeshPath(TEXT("/Engine/BasicShapes/Cube.Cube")));
	TestTrue(TEXT("Template prototype cube"), FDAPlaceholderArtRules::IsPlaceholderMeshPath(TEXT("/Game/LevelPrototyping/Meshes/SM_Cube.SM_Cube")));
	TestFalse(TEXT("Pack mesh"), FDAPlaceholderArtRules::IsPlaceholderMeshPath(TEXT("/Game/DarkMedieval/Meshes/SM_Crate_01.SM_Crate_01")));
	TestFalse(TEXT("Own mesh"), FDAPlaceholderArtRules::IsPlaceholderMeshPath(TEXT("/Game/DarkAge/Art/Meshes/SM_DA_StakeTip.SM_DA_StakeTip")));

	TestTrue(TEXT("Empty value matches anything"), FDAPlaceholderArtRules::ValueMatches(TEXT("Tree"), TEXT("")));
	TestTrue(TEXT("Tag text, case ignored"), FDAPlaceholderArtRules::ValueMatches(TEXT("(TagName=\"Station.Forge\")"), TEXT("station.forge")));
	TestFalse(TEXT("Other tag"), FDAPlaceholderArtRules::ValueMatches(TEXT("(TagName=\"Station.Hearth\")"), TEXT("Station.Forge")));
	TestTrue(TEXT("Enum name"), FDAPlaceholderArtRules::ValueMatches(TEXT("IronVein"), TEXT("IronVein")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPlaceholderArtSpecificityTest, "DA.Gameplay.Art.Specificity", DAPlaceholderArtTests::TestFlags)
bool FDAPlaceholderArtSpecificityTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("A child class beats its parent"), FDAPlaceholderArtRules::Specificity(3, false) > FDAPlaceholderArtRules::Specificity(2, false));
	TestTrue(TEXT("A property match beats a deeper class"), FDAPlaceholderArtRules::Specificity(1, true) > FDAPlaceholderArtRules::Specificity(40, false));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPlaceholderArtFitTest, "DA.Gameplay.Art.Fit", DAPlaceholderArtTests::TestFlags)
bool FDAPlaceholderArtFitTest::RunTest(const FString& Parameters)
{
	using namespace DAPlaceholderArtTests;
	// A 2 m x 1 m x 1.5 m pack mesh with its pivot on the floor, like most pack props.
	const FBox Forge(FVector(-100.0, -50.0, 0.0), FVector(100.0, 50.0, 150.0));

	FDAPlaceholderArt Art;
	FTransform Dress = FDAPlaceholderArtRules::ComputeDressTransform(EngineCube, FVector::OneVector, Forge, Art);
	TestTrue(TEXT("None keeps the pack size"), Dress.GetScale3D().Equals(FVector::OneVector));
	TestEqual(TEXT("Stood on the cube's floor"), Dress.GetLocation().Z, -50.0);
	TestEqual(TEXT("Centred"), Dress.GetLocation().X, 0.0);

	Art.Fit = EDAPlaceholderFit::Footprint;
	Dress = FDAPlaceholderArtRules::ComputeDressTransform(EngineCube, FVector::OneVector, Forge, Art);
	TestTrue(TEXT("Footprint: 2 m wide into 1 m"), Dress.GetScale3D().Equals(FVector(0.5)));

	Art.Fit = EDAPlaceholderFit::Height;
	Dress = FDAPlaceholderArtRules::ComputeDressTransform(EngineCube, FVector(1.0, 1.0, 3.0), Forge, Art);
	TestTrue(TEXT("Height: 1.5 m into a 3 m tall shape"), Dress.GetScale3D().Equals(FVector(2.0)));
	TestEqual(TEXT("Floor of a stretched shape"), Dress.GetLocation().Z, -150.0);

	Art.Fit = EDAPlaceholderFit::Stretch;
	Art.Rotation = FRotator(0.0, 90.0, 0.0);
	Dress = FDAPlaceholderArtRules::ComputeDressTransform(EngineCube, FVector::OneVector, Forge, Art);
	TestTrue(TEXT("Stretch with a quarter turn scales the mesh's own axes"), Dress.GetScale3D().Equals(FVector(0.5, 1.0, 1.0 / 1.5), 0.001));

	Art = FDAPlaceholderArt();
	Art.bStandOnFloor = false;
	Art.Offset = FVector(0.0, 0.0, 10.0);
	Dress = FDAPlaceholderArtRules::ComputeDressTransform(EngineCube, FVector::OneVector, Forge, Art);
	TestTrue(TEXT("Pivots meet, then the nudge"), Dress.GetLocation().Equals(FVector(0.0, 0.0, 10.0)));

	// The shape is scaled (1, 0.6, 0.6) like a barrow chest; as its child the mesh must undo that scale.
	const FTransform Relative = FDAPlaceholderArtRules::ToRelative(FTransform(FQuat::Identity, FVector(0.0, 0.0, -30.0), FVector::OneVector), FVector(1.0, 0.6, 0.6));
	TestTrue(TEXT("Relative scale undoes the parent"), Relative.GetScale3D().Equals(FVector(1.0, 1.0 / 0.6, 1.0 / 0.6), 0.001));
	TestEqual(TEXT("Relative location undoes the parent"), Relative.GetLocation().Z, -50.0, 0.001);

	// A part is measured from the middle of the shape's floor and keeps its own size, whatever the shape's scale.
	FDAPlaceholderPart Part;
	Part.Location = FVector(60.0, 0.0, 45.0);
	const FTransform Anvil = FDAPlaceholderArtRules::ComputePartTransform(EngineCube, FVector(1.0, 1.0, 3.0), Part);
	TestTrue(TEXT("Part stands from the floor"), Anvil.GetLocation().Equals(FVector(60.0, 0.0, -105.0)));
	TestTrue(TEXT("Part keeps its size"), Anvil.GetScale3D().Equals(FVector::OneVector));
	return true;
}

#endif

// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Tests for the extra admin commands' rules (which roles, which ship), grid snapping and the built-in prefabs.
// Plain C++, no world needed. Run with the filter "DA.Admin".

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DAAdminBuildPresets.h"
#include "DAAdminExtras.h"

namespace DAAdminExtrasTests
{
	constexpr EAutomationTestFlags ExtrasTestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	/** Names and aliases of the core commands in DAAdminBuiltins.cpp; extras must not take them over. */
	const TCHAR* const CoreNames[] = {
		TEXT("help"), TEXT("?"), TEXT("commands"), TEXT("whoami"), TEXT("where"), TEXT("loc"), TEXT("pos"), TEXT("players"), TEXT("who"),
		TEXT("goto"), TEXT("bring"), TEXT("summon"), TEXT("kick"), TEXT("role"), TEXT("setrole"), TEXT("tp"), TEXT("teleport"), TEXT("tpf"),
		TEXT("forward"), TEXT("fly"), TEXT("ghost"), TEXT("noclip"), TEXT("walk"), TEXT("speed"), TEXT("heal"), TEXT("god"), TEXT("kill"),
		TEXT("slay"), TEXT("takecoin"), TEXT("coin"), TEXT("givecoin"), TEXT("money"), TEXT("give"), TEXT("item"),
	};

	bool IsRoleAtLeast(EDAAdminRole Have, EDAAdminRole Need) { return static_cast<uint8>(Have) >= static_cast<uint8>(Need); }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAdminExtrasRulesTest, "DA.Admin.Extras.Rules", DAAdminExtrasTests::ExtrasTestFlags)
bool FDAAdminExtrasRulesTest::RunTest(const FString& Parameters)
{
	using namespace DAAdminExtrasTests;
	const TConstArrayView<FDAAdminExtraSpec> Specs = DAAdminExtras::GetSpecs();
	TestTrue(TEXT("there are extra commands"), Specs.Num() >= 20);
	for (int32 Index = 0; Index < Specs.Num(); ++Index)
	{
		const FDAAdminExtraSpec& Spec = Specs[Index];
		const FString CommandName(Spec.Name);
		TestTrue(FString::Printf(TEXT("%s is lower case"), *CommandName), CommandName == CommandName.ToLower() && !CommandName.IsEmpty());
		TestTrue(FString::Printf(TEXT("%s has help"), *CommandName), FString(Spec.Help).Len() > 0 && FString(Spec.Category).Len() > 0);
		// No extra command is open to ordinary players.
		TestTrue(FString::Printf(TEXT("%s needs a staff role"), *CommandName), IsRoleAtLeast(Spec.MinRole, EDAAdminRole::Moderator));
		if (Spec.bChangesWorld)
		{
			TestTrue(FString::Printf(TEXT("%s changes the game so needs game master or more"), *CommandName), IsRoleAtLeast(Spec.MinRole, EDAAdminRole::GameMaster));
			// Only moderation ships; everything else that changes the world is compiled out of Shipping.
			if (!CommandName.Equals(TEXT("take")))
			{
				TestTrue(FString::Printf(TEXT("%s changes the world so is development only"), *CommandName), Spec.bDevOnly);
			}
		}
		if (Spec.bDevOnly)
		{
			TestEqual(FString::Printf(TEXT("%s is a developer cheat"), *CommandName), Spec.MinRole, EDAAdminRole::Developer);
		}
		for (const TCHAR* Core : CoreNames)
		{
			TestFalse(FString::Printf(TEXT("%s does not take over a core command"), *CommandName), CommandName.Equals(Core));
		}
		for (int32 Other = Index + 1; Other < Specs.Num(); ++Other)
		{
			TestFalse(FString::Printf(TEXT("%s is unique"), *CommandName), CommandName.Equals(Specs[Other].Name));
		}
	}
	const FDAAdminExtraSpec* Take = DAAdminExtras::FindSpec(TEXT("TAKE"));
	TestTrue(TEXT("take ships for game masters"), Take && !Take->bDevOnly && Take->MinRole == EDAAdminRole::GameMaster);
	const FDAAdminExtraSpec* Stats = DAAdminExtras::FindSpec(TEXT("stats"));
	TestTrue(TEXT("views ship for moderators"), Stats && !Stats->bDevOnly && !Stats->bChangesWorld && Stats->MinRole == EDAAdminRole::Moderator);
	const FDAAdminExtraSpec* Block = DAAdminExtras::FindSpec(TEXT("block"));
	TestTrue(TEXT("building is development only"), Block && Block->bDevOnly && Block->bNeedsCaller);
	TestNull(TEXT("unknown"), DAAdminExtras::FindSpec(TEXT("nothing")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAdminBuildMathTest, "DA.Admin.Extras.BuildMath", DAAdminExtrasTests::ExtrasTestFlags)
bool FDAAdminBuildMathTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("snaps down"), FDAAdminBuildMath::Snap(149.0, 100.0), 100.0);
	TestEqual(TEXT("half rounds away"), FDAAdminBuildMath::Snap(150.0, 100.0), 200.0);
	TestEqual(TEXT("negative"), FDAAdminBuildMath::Snap(-149.0, 100.0), -100.0);
	TestEqual(TEXT("negative half"), FDAAdminBuildMath::Snap(-150.0, 100.0), -200.0);
	TestEqual(TEXT("grid off"), FDAAdminBuildMath::Snap(123.4, 0.0), 123.4);
	TestEqual(TEXT("yaw snaps"), FDAAdminBuildMath::SnapYaw(44.0, 90.0), 0.0);
	TestEqual(TEXT("yaw wraps"), FDAAdminBuildMath::SnapYaw(350.0, 90.0), 0.0);
	TestEqual(TEXT("negative yaw wraps"), FDAAdminBuildMath::SnapYaw(-100.0, 90.0), 270.0);
	TestEqual(TEXT("scale floor"), FDAAdminBuildMath::ClampScale(0.0), 0.1);
	TestEqual(TEXT("scale cap"), FDAAdminBuildMath::ClampScale(1000.0), 50.0);
	TestEqual(TEXT("scale kept"), FDAAdminBuildMath::ClampScale(2.5), 2.5);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAdminPresetsTest, "DA.Admin.Extras.BuildPresets", DAAdminExtrasTests::ExtrasTestFlags)
bool FDAAdminPresetsTest::RunTest(const FString& Parameters)
{
	for (const FString& PresetName : DAAdminBuildPresets::GetPresetNames())
	{
		TArray<FDAAdminPresetPart> Parts;
		if (!TestTrue(FString::Printf(TEXT("%s builds"), *PresetName), DAAdminBuildPresets::Build(PresetName, Parts)))
		{
			continue;
		}
		TestTrue(FString::Printf(TEXT("%s has parts"), *PresetName), Parts.Num() > 0);
		for (const FDAAdminPresetPart& Part : Parts)
		{
			// Every block sits on or above the prefab's floor and has a real size.
			TestTrue(FString::Printf(TEXT("%s part above ground"), *PresetName), Part.Z - Part.SizeZ * 0.5 >= -1.0);
			TestTrue(FString::Printf(TEXT("%s part has size"), *PresetName), Part.SizeX > 0.0 && Part.SizeY > 0.0 && Part.SizeZ > 0.0);
		}
	}
	TArray<FDAAdminPresetPart> Parts;
	TestTrue(TEXT("names ignore case"), DAAdminBuildPresets::Build(TEXT("STAIRS"), Parts) && Parts.Num() == 8);
	if (Parts.Num() == 8)
	{
		TestEqual(TEXT("each stair step is 25 cm"), Parts[1].SizeZ - Parts[0].SizeZ, 25.0);
	}
	Parts.Reset();
	TestTrue(TEXT("doorway is three blocks"), DAAdminBuildPresets::Build(TEXT("doorway"), Parts) && Parts.Num() == 3);
	Parts.Reset();
	TestFalse(TEXT("unknown preset"), DAAdminBuildPresets::Build(TEXT("castle"), Parts));
	TestEqual(TEXT("unknown adds nothing"), Parts.Num(), 0);
	EDAAdminShape Shape = EDAAdminShape::Cube;
	TestTrue(TEXT("shape parses"), DAAdminBuildPresets::ParseShape(TEXT("Cylinder"), Shape) && Shape == EDAAdminShape::Cylinder);
	TestFalse(TEXT("unknown shape"), DAAdminBuildPresets::ParseShape(TEXT("torus"), Shape));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS

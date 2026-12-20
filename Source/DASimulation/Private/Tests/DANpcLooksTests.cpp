// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for NPC looks: reading NpcLooks.json and picking a look by faction, trade and sex. No world, no assets.
// Run: Automation RunTests DA.Simulation.NpcBody.Looks

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "SimulationNpc/DANpcLooks.h"

namespace DANpcLooksTests
{
	const TCHAR* SampleJson = TEXT(R"json({
		"FemaleBody": "Quinn", "MaleBody": "Manny",
		"Rules": [
			{ "Role": "Soldier", "Looks": [ { "Outfit": [ "/Game/Pack/{Body}/Helm.Helm" ] } ] },
			{ "Faction": "Faction_Wyrdkin", "Role": "Soldier", "Looks": [ { "Outfit": [ "/Game/Pack/{Body}/Wolf.Wolf" ] } ] },
			{ "Faction": "Wyrdkin", "Looks": [ { "Sex": "Female", "Mesh": "/Game/Pack/Body_F.Body_F" } ] },
			{ "Role": "Cook", "Looks": [ { "Weight": 0, "Outfit": [ "/Game/Pack/Never.Never" ] } ] }
		]
	})json");

	TArray<FDANpcBodyLook> DefaultBodies()
	{
		FDANpcBodyLook Manny;
		Manny.Mesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/Template/Manny.Manny")));
		Manny.Sex = EDANpcLookSex::Male;
		FDANpcBodyLook Quinn;
		Quinn.Mesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/Template/Quinn.Quinn")));
		Quinn.Sex = EDANpcLookSex::Female;
		return { Manny, Quinn };
	}

	bool OutfitHas(const FDANpcResolvedLook& Look, const TCHAR* Path)
	{
		return Look.Outfit.ContainsByPredicate([Path](const TSoftObjectPtr<USkeletalMesh>& Piece) { return Piece.ToString() == Path; });
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcLooksParseTest, "DA.Simulation.NpcBody.Looks.ParseFile",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDANpcLooksParseTest::RunTest(const FString& Parameters)
{
	TArray<FDANpcLookRule> Rules;
	FString Error;
	TestTrue(TEXT("Sample parses"), FDANpcLooks::ParseJson(DANpcLooksTests::SampleJson, Rules, Error));
	TestEqual(TEXT("Four rules"), Rules.Num(), 4);
	if (Rules.Num() == 4)
	{
		TestEqual(TEXT("{Body} look splits into one per sex"), Rules[0].Looks.Num(), 2);
		TestTrue(TEXT("Female copy uses FemaleBody"), Rules[0].Looks[0].Sex == EDANpcLookSex::Female
			&& Rules[0].Looks[0].Outfit[0].ToString() == TEXT("/Game/Pack/Quinn/Helm.Helm"));
		TestTrue(TEXT("Male copy uses MaleBody"), Rules[0].Looks[1].Sex == EDANpcLookSex::Male
			&& Rules[0].Looks[1].Outfit[0].ToString() == TEXT("/Game/Pack/Manny/Helm.Helm"));
		TestEqual(TEXT("A look without {Body} stays one look"), Rules[2].Looks.Num(), 1);
	}

	TestFalse(TEXT("Not an object"), FDANpcLooks::ParseJson(TEXT("[1,2]"), Rules, Error));
	TestFalse(TEXT("Unknown sex refused"), FDANpcLooks::ParseJson(
		TEXT(R"({"Rules":[{"Role":"Cook","Looks":[{"Sex":"Neither","Outfit":["/Game/A.A"]}]}]})"), Rules, Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcLooksResolveTest, "DA.Simulation.NpcBody.Looks.MostSpecificRuleWins",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDANpcLooksResolveTest::RunTest(const FString& Parameters)
{
	using namespace DANpcLooksTests;
	TArray<FDANpcLookRule> Rules;
	FString Error;
	FDANpcLooks::ParseJson(SampleJson, Rules, Error);
	const TArray<FDANpcBodyLook> Bodies = DefaultBodies();
	const FName Soldier(TEXT("Soldier"));

	const FDANpcResolvedLook SteppeMan = FDANpcLooks::Resolve(Rules, Bodies, 11, TEXT("Faction_SteppeHosts"), Soldier, EDANpcSex::Male);
	TestTrue(TEXT("Any-faction soldier rule for other factions"), OutfitHas(SteppeMan, TEXT("/Game/Pack/Manny/Helm.Helm")));
	TestEqual(TEXT("Clothes go over the default male body"), SteppeMan.Mesh.ToString(), FString(TEXT("/Game/Template/Manny.Manny")));

	const FDANpcResolvedLook BarrowWoman = FDANpcLooks::Resolve(Rules, Bodies, 12, TEXT("Faction_Wyrdkin"), Soldier, EDANpcSex::Female);
	TestTrue(TEXT("Faction + trade beats trade alone"), OutfitHas(BarrowWoman, TEXT("/Game/Pack/Quinn/Wolf.Wolf")));
	TestEqual(TEXT("Female soldier on the default female body"), BarrowWoman.Mesh.ToString(), FString(TEXT("/Game/Template/Quinn.Quinn")));

	const FDANpcResolvedLook BarrowTanner = FDANpcLooks::Resolve(Rules, Bodies, 13, TEXT("Wyrdkin"), TEXT("Tanner"), EDANpcSex::Female);
	TestEqual(TEXT("Faction-only rule for a trade with no rule"), BarrowTanner.Mesh.ToString(), FString(TEXT("/Game/Pack/Body_F.Body_F")));

	const FDANpcResolvedLook BarrowMan = FDANpcLooks::Resolve(Rules, Bodies, 14, TEXT("Wyrdkin"), TEXT("Tanner"), EDANpcSex::Male);
	TestEqual(TEXT("No look fits his sex: any look of the rule is used"), BarrowMan.Mesh.ToString(), FString(TEXT("/Game/Pack/Body_F.Body_F")));

	const FDANpcResolvedLook Cook = FDANpcLooks::Resolve(Rules, Bodies, 15, TEXT("Faction_EmberCrown"), TEXT("Cook"), EDANpcSex::Male);
	TestEqual(TEXT("Weight 0 looks are never used"), Cook.Outfit.Num(), 0);
	TestEqual(TEXT("...so the default body shows"), Cook.Mesh.ToString(), FString(TEXT("/Game/Template/Manny.Manny")));

	TestEqual(TEXT("Same NPC, same look"),
		FDANpcLooks::Resolve(Rules, Bodies, 99, TEXT("Wyrdkin"), Soldier, EDANpcSex::Male).Outfit.Num(),
		FDANpcLooks::Resolve(Rules, Bodies, 99, TEXT("Wyrdkin"), Soldier, EDANpcSex::Male).Outfit.Num());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcLooksFileBodyTest, "DA.Simulation.NpcBody.Looks.FileBodyAndClips",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDANpcLooksFileBodyTest::RunTest(const FString& Parameters)
{
	using namespace DANpcLooksTests;
	const TCHAR* Json = TEXT(R"json({
		"FemaleBody": "CC_Female", "MaleBody": "CC_Male",
		"Body": {
			"Mesh": "/Game/Pack/{Body}/SK_{Body}.SK_{Body}",
			"IdleAnim": "/Game/Pack/{Body}/A_{Body}_Idle.A_{Body}_Idle",
			"WalkAnim": "/Game/Pack/{Body}/A_{Body}_Walk.A_{Body}_Walk",
			"WalkAnimSpeed": 140, "SetMeshPlacement": true, "MeshHeight": -90, "MeshYaw": 0
		},
		"Rules": [
			{ "Looks": [ { "Outfit": [ "/Game/Pack/Clothes/{Body}/Shirt.Shirt" ] } ] },
			{ "Role": "Smith", "Looks": [ { "Mesh": "/Game/Other/Smith.Smith" } ] }
		]
	})json");
	TArray<FDANpcLookRule> Rules;
	FString Error;
	TestTrue(TEXT("Parses"), FDANpcLooks::ParseJson(Json, Rules, Error));
	const TArray<FDANpcBodyLook> Bodies = DefaultBodies();

	const FDANpcResolvedLook Man = FDANpcLooks::Resolve(Rules, Bodies, 21, TEXT("Faction_EmberCrown"), TEXT("Cook"), EDANpcSex::Male);
	TestEqual(TEXT("Catch-all rule wears the file's body"), Man.Mesh.ToString(), FString(TEXT("/Game/Pack/CC_Male/SK_CC_Male.SK_CC_Male")));
	TestEqual(TEXT("...with its idle clip"), Man.IdleAnim.ToString(), FString(TEXT("/Game/Pack/CC_Male/A_CC_Male_Idle.A_CC_Male_Idle")));
	TestTrue(TEXT("...its walk speed and placement"), FMath::IsNearlyEqual(Man.WalkAnimSpeed, 140.f) && Man.bSetMeshPlacement
		&& FMath::IsNearlyEqual(Man.MeshHeight, -90.f) && FMath::IsNearlyEqual(Man.MeshYaw, 0.f));
	TestTrue(TEXT("...and the clothes for his body"), OutfitHas(Man, TEXT("/Game/Pack/Clothes/CC_Male/Shirt.Shirt")));
	TestTrue(TEXT("No run clip given"), Man.RunAnim.IsNull());

	const FDANpcResolvedLook Woman = FDANpcLooks::Resolve(Rules, Bodies, 22, NAME_None, TEXT("Cook"), EDANpcSex::Female);
	TestEqual(TEXT("Female body for women"), Woman.Mesh.ToString(), FString(TEXT("/Game/Pack/CC_Female/SK_CC_Female.SK_CC_Female")));

	const FDANpcResolvedLook Smith = FDANpcLooks::Resolve(Rules, Bodies, 23, NAME_None, TEXT("Smith"), EDANpcSex::Male);
	TestEqual(TEXT("A look's own Mesh beats the file's body"), Smith.Mesh.ToString(), FString(TEXT("/Game/Other/Smith.Smith")));
	TestTrue(TEXT("...and brings none of its clips"), Smith.IdleAnim.IsNull() && !Smith.bSetMeshPlacement);

	const FDANpcResolvedLook Fallback = FDANpcLooks::DefaultBody(Bodies, 21, EDANpcSex::Male);
	TestEqual(TEXT("Fallback is the default body for the sex"), Fallback.Mesh.ToString(), FString(TEXT("/Game/Template/Manny.Manny")));
	TestEqual(TEXT("...with no clothes"), Fallback.Outfit.Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcGaitsTest, "DA.Simulation.NpcBody.Looks.Gaits",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDANpcGaitsTest::RunTest(const FString& Parameters)
{
	const TCHAR* Json = TEXT(R"json({
		"GaitSpeedJitter": 0.1,
		"Gaits": [
			{ "Name": "Steady", "Weight": 3 },
			{ "Name": "Weary", "Weight": 1, "SpeedScale": 0.8, "Posture": [ { "Bone": "spine_02", "Yaw": 5 } ] },
			{ "Name": "Strut", "Weight": 1, "Sex": "Male", "SpeedScale": 1.2, "WalkAnim": "/Game/M/Walk.Walk", "WalkAnimSpeed": 180 },
			{ "Name": "Never", "Weight": 0 }
		]
	})json");
	FDANpcGaitSet Set;
	FString Error;
	TestTrue(TEXT("Gaits parse"), FDANpcLooks::ParseGaits(Json, Set, Error));
	TestEqual(TEXT("Four gaits"), Set.Gaits.Num(), 4);
	TestTrue(TEXT("Jitter read"), FMath::IsNearlyEqual(Set.SpeedJitter, 0.1f));
	if (Set.Gaits.Num() == 4)
	{
		TestEqual(TEXT("Posture bone"), Set.Gaits[1].Posture.Num(), 1);
		TestTrue(TEXT("Posture yaw"), FMath::IsNearlyEqual(Set.Gaits[1].Posture[0].Rotation.Yaw, 5.f));
		TestEqual(TEXT("Own walk clip"), Set.Gaits[2].WalkAnim.ToString(), FString(TEXT("/Game/M/Walk.Walk")));
	}

	TMap<FName, int32> Counts;
	float MinScale = 10.f;
	float MaxScale = 0.f;
	for (int64 Id = 1; Id <= 600; ++Id)
	{
		const FDANpcResolvedGait Female = FDANpcLooks::ResolveGait(Set, Id, EDANpcSex::Female);
		if (!TestNotNull(TEXT("Everyone gets a gait"), Female.Gait))
		{
			return false;
		}
		TestTrue(TEXT("Male-only gait never for women"), Female.Gait->Name != FName(TEXT("Strut")));
		TestTrue(TEXT("Weight 0 never picked"), Female.Gait->Name != FName(TEXT("Never")));
		Counts.FindOrAdd(Female.Gait->Name)++;
		const float Base = Female.Gait->SpeedScale;
		TestTrue(TEXT("Pace within jitter of the gait"), Female.SpeedScale >= Base * 0.9f - 0.001f && Female.SpeedScale <= Base * 1.1f + 0.001f);
		MinScale = FMath::Min(MinScale, Female.SpeedScale / Base);
		MaxScale = FMath::Max(MaxScale, Female.SpeedScale / Base);
	}
	TestTrue(TEXT("Steady most common"), Counts.FindRef(TEXT("Steady")) > Counts.FindRef(TEXT("Weary")));
	TestTrue(TEXT("Paces really vary"), MaxScale - MinScale > 0.1f);
	TestEqual(TEXT("Same NPC, same pace"), FDANpcLooks::ResolveGait(Set, 42, EDANpcSex::Male).SpeedScale,
		FDANpcLooks::ResolveGait(Set, 42, EDANpcSex::Male).SpeedScale);

	const FDANpcResolvedGait None = FDANpcLooks::ResolveGait(FDANpcGaitSet(), 5, EDANpcSex::Male);
	TestNull(TEXT("No gaits: none"), None.Gait);
	TestTrue(TEXT("...but the pace still varies"), None.SpeedScale > 0.9f && None.SpeedScale < 1.1f);

	TestFalse(TEXT("Bad sex refused"), FDANpcLooks::ParseGaits(TEXT(R"({"Gaits":[{"Name":"X","Sex":"Both"}]})"), Set, Error));
	return true;
}

#endif

// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for footstep, swing, breath and voice rules, and their entries in the shipped sound library.
// Run: UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.Audio;Quit" -unattended -nullrhi -nosound

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DAAudioSettings.h"
#include "DABodySounds.h"
#include "DANpcArchetypePresets.h"
#include "DASoundLibrary.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAudioSwingTest, "DA.Audio.Body.Swings",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FDAAudioSwingTest::RunTest(const FString& Parameters)
{
	const TMap<EDAWeaponKind, EDASwingWeight> None;
	TestTrue(TEXT("A dagger is light"), FDABodySoundRules::SwingWeight(EDAWeaponKind::Dagger, false, None, true) == EDASwingWeight::Light);
	TestTrue(TEXT("A heavy dagger stab is medium"), FDABodySoundRules::SwingWeight(EDAWeaponKind::Dagger, true, None, true) == EDASwingWeight::Medium);
	TestTrue(TEXT("Unless that is switched off"), FDABodySoundRules::SwingWeight(EDAWeaponKind::Dagger, true, None, false) == EDASwingWeight::Light);
	TestTrue(TEXT("A sword is medium"), FDABodySoundRules::SwingWeight(EDAWeaponKind::Sword, false, None, true) == EDASwingWeight::Medium);
	TestTrue(TEXT("An axe can't get heavier"), FDABodySoundRules::SwingWeight(EDAWeaponKind::Axe, true, None, true) == EDASwingWeight::Heavy);
	TestTrue(TEXT("A heavy bow shot is still a shot"), FDABodySoundRules::SwingWeight(EDAWeaponKind::Bow, true, None, true) == EDASwingWeight::Shot);
	TMap<EDAWeaponKind, EDASwingWeight> Own;
	Own.Add(EDAWeaponKind::Sword, EDASwingWeight::Light);
	TestTrue(TEXT("The settings win"), FDABodySoundRules::SwingWeight(EDAWeaponKind::Sword, false, Own, true) == EDASwingWeight::Light);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAudioSurfaceTest, "DA.Audio.Body.Surfaces",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FDAAudioSurfaceTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("Walk"), FDABodySoundRules::Gait(150.f, 250.f, 550.f) == EDAStepKind::Walk);
	TestTrue(TEXT("Jog"), FDABodySoundRules::Gait(400.f, 250.f, 550.f) == EDAStepKind::Jog);
	TestTrue(TEXT("Run"), FDABodySoundRules::Gait(600.f, 250.f, 550.f) == EDAStepKind::Run);

	const TArray<FDASurfaceNameRule>& Rules = GetDefault<UDAAudioSettings>()->SurfaceNames;
	const auto Named = [&Rules](const TCHAR* Name)
	{
		const FString Names[] = { FString(Name) };
		return FDABodySoundRules::SurfaceFromNames(Names, Rules);
	};
	TestTrue(TEXT("Planks are wood, any case"), Named(TEXT("SM_floor_PLANKS_02")) == TOptional<EDAFootSurface>(EDAFootSurface::Wood));
	TestTrue(TEXT("Crypt walls are stone"), Named(TEXT("SM_Wall_Stone_Crypt_01")) == TOptional<EDAFootSurface>(EDAFootSurface::Stone));
	TestFalse(TEXT("An environment is not made of iron"), Named(TEXT("M_Environment_Master")).IsSet());

	using ESurface = EDAFootSurface;
	TestTrue(TEXT("Dry grass is grass"), FDABodySoundRules::InWeather(ESurface::Grass, 0.2f, 0.f, 0.5f, 0.4f) == ESurface::Grass);
	TestTrue(TEXT("Rain makes mud of dirt"), FDABodySoundRules::InWeather(ESurface::Dirt, 0.8f, 0.f, 0.5f, 0.4f) == ESurface::Mud);
	TestTrue(TEXT("But not of stone"), FDABodySoundRules::InWeather(ESurface::Stone, 1.f, 0.f, 0.5f, 0.4f) == ESurface::Stone);
	TestTrue(TEXT("Snow lies on everything"), FDABodySoundRules::InWeather(ESurface::Stone, 0.f, 0.6f, 0.5f, 0.4f) == ESurface::Snow);
	TestTrue(TEXT("No weather, no change, even at a threshold of 0"), FDABodySoundRules::InWeather(ESurface::Grass, 0.f, 0.f, 0.f, 0.f) == ESurface::Grass);

	for (uint8 Index = 0; Index <= static_cast<uint8>(ESurface::Leaves); ++Index)
	{
		ESurface Surface = static_cast<ESurface>(Index);
		for (int32 Hop = 0; Hop < 4; ++Hop)
		{
			Surface = FDABodySoundRules::StandIn(Surface);
		}
		TestTrue(TEXT("Stand-ins come to an end"), FDABodySoundRules::StandIn(Surface) == Surface);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAudioBreathTest, "DA.Audio.Body.BreathAndVoices",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FDAAudioBreathTest::RunTest(const FString& Parameters)
{
	FDABreath Breath;
	TestFalse(TEXT("Fresh"), Breath.Update(1.f, 0.25f, 0.4f));
	TestFalse(TEXT("Between the two levels on the way down"), Breath.Update(0.3f, 0.25f, 0.4f));
	TestTrue(TEXT("Out of breath"), Breath.Update(0.2f, 0.25f, 0.4f));
	TestTrue(TEXT("Still, between the two on the way up"), Breath.Update(0.3f, 0.25f, 0.4f));
	TestFalse(TEXT("Recovered"), Breath.Update(0.45f, 0.25f, 0.4f));

	const TArray<FName> Voices = { FName(TEXT("A")), FName(TEXT("B")), FName(TEXT("C")) };
	const TArray<FName> Order = FDABodySoundRules::VoiceOrder(Voices, 4);
	TestTrue(TEXT("The seed picks the voice, the rest stand in"), Order.Num() == 3 && Order[0] == Voices[1] && Order[1] == Voices[2] && Order[2] == Voices[0]);
	TestEqual(TEXT("No voices, no order"), FDABodySoundRules::VoiceOrder(TArray<FName>(), 4).Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAudioEffectsTest, "DA.Audio.Body.Library",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FDAAudioEffectsTest::RunTest(const FString& Parameters)
{
	FDASoundLibrary Library;
	FString Error;
	TestFalse(TEXT("The same id twice is refused"), FDASoundLibrary::ParseJson(
		TEXT("{\"Effects\":[{\"Id\":\"A\",\"Sounds\":[\"/Game/A\"]},{\"Id\":\"A\",\"Sounds\":[\"/Game/B\"]}]}"), Library, Error));

	FString Json;
	if (!TestTrue(TEXT("Audio.json is there"), FFileHelper::LoadFileToString(Json, *(FPaths::ProjectContentDir() / TEXT("DarkAge/Data/Audio.json"))))
		|| !TestTrue(TEXT("Audio.json parses"), FDASoundLibrary::ParseJson(Json, Library, Error)))
	{
		AddError(Error);
		return false;
	}
	const auto Has = [this, &Library](FName Id)
	{
		TestTrue(*FString::Printf(TEXT("%s has sounds"), *Id.ToString()), Library.Effects.Contains(Id));
	};
	for (const EDASwingWeight Weight : { EDASwingWeight::Light, EDASwingWeight::Medium, EDASwingWeight::Heavy, EDASwingWeight::Shot })
	{
		Has(FDABodySoundRules::SwingId(Weight));
	}
	for (const EDAImpactMaterial Material : { EDAImpactMaterial::Flesh, EDAImpactMaterial::Metal, EDAImpactMaterial::Wood, EDAImpactMaterial::Stone, EDAImpactMaterial::Earth })
	{
		Has(FDABodySoundRules::ImpactId(Material));
	}
	Has(FDABodySoundRules::ParryId());
	for (uint8 Surface = 0; Surface <= static_cast<uint8>(EDAFootSurface::Leaves); ++Surface)
	{
		for (uint8 Kind = 0; Kind <= static_cast<uint8>(EDAStepKind::Land); ++Kind)
		{
			// Grass has no jump or landing of its own: leaves stand in.
			EDAFootSurface Under = static_cast<EDAFootSurface>(Surface);
			if (!Library.Effects.Contains(FDABodySoundRules::StepId(Under, static_cast<EDAStepKind>(Kind))))
			{
				Under = FDABodySoundRules::StandIn(Under);
			}
			Has(FDABodySoundRules::StepId(Under, static_cast<EDAStepKind>(Kind)));
		}
	}
	Has(FDABodySoundRules::ArmourId(EDAArmourClass::Mail));
	Has(FDABodySoundRules::ArmourId(EDAArmourClass::Plate));

	const UDAAudioSettings* Settings = GetDefault<UDAAudioSettings>();
	const FName Soldier(TEXT("Soldier"));
	TestTrue(TEXT("Soldier is still a trade townspeople have"), DANpcArchetypePresets::GetRoles().Contains(Soldier));
	TestTrue(TEXT("Soldiers in towns clatter"), Settings->NpcArmourByRole.Contains(Soldier));
	for (const TArray<FName>* Voices : { &Settings->MaleVoices, &Settings->FemaleVoices })
	{
		for (const EDAVoiceLine Line : { EDAVoiceLine::Dodge, EDAVoiceLine::Hurt, EDAVoiceLine::Death, EDAVoiceLine::Breath })
		{
			TestTrue(TEXT("Someone of each sex has every line"), Voices->ContainsByPredicate([&Library, Line](FName Voice)
			{
				return Library.Effects.Contains(FDABodySoundRules::VoiceId(Voice, Line));
			}));
		}
	}

	Library.KeepInstalled([](const FSoftObjectPath& Path) { return Path.ToString().Contains(TEXT("Wood")); });
	TestTrue(TEXT("Effects of missing packs drop out"), Library.Effects.Contains(FDABodySoundRules::StepId(EDAFootSurface::Wood, EDAStepKind::Walk))
		&& !Library.Effects.Contains(FDABodySoundRules::ParryId()));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS

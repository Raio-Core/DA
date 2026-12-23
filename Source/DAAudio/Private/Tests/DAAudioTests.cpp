// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for the ambience and music rules and the shipped sound library. No world, no sound device.
// Run: UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.Audio;Quit" -unattended -nullrhi -nosound

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DAAudioVolumes.h"
#include "DAMusic.h"
#include "DASoundLibrary.h"
#include "DASoundscape.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAudioPresenceTest, "DA.Audio.Soundscape.Presence",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FDAAudioPresenceTest::RunTest(const FString& Parameters)
{
	FDASoundRule Crickets;
	Crickets.Time = EDASoundTime::Night;
	Crickets.Place = EDASoundPlace::Country;
	Crickets.Seasons = { EDASeason::Summer };
	Crickets.WeatherHush = 1.f;

	FDASoundscapeInput SummerNight;
	SummerNight.Daylight = 0.f;
	SummerNight.Season = EDASeason::Summer;
	TestEqual(TEXT("Crickets on a summer night in the fields"), FDASoundscape::Presence(Crickets, SummerNight), 1.f);

	FDASoundscapeInput Changed = SummerNight;
	Changed.Daylight = 1.f;
	TestEqual(TEXT("No crickets at noon"), FDASoundscape::Presence(Crickets, Changed), 0.f);
	Changed = SummerNight;
	Changed.Town = 0.25f;
	TestEqual(TEXT("Fewer crickets at the edge of town"), FDASoundscape::Presence(Crickets, Changed), 0.75f);
	Changed = SummerNight;
	Changed.Rain = 1.f;
	TestEqual(TEXT("Rain hushes crickets"), FDASoundscape::Presence(Crickets, Changed), 0.f);
	Changed = SummerNight;
	Changed.Season = EDASeason::Winter;
	TestEqual(TEXT("No crickets in winter"), FDASoundscape::Presence(Crickets, Changed), 0.f);

	FDASoundRule Rain;
	Rain.Weather = EDASoundWeather::Rain;
	Changed = SummerNight;
	TestEqual(TEXT("No rain sound in dry weather"), FDASoundscape::Presence(Rain, Changed), 0.f);
	Changed.Rain = 0.4f;
	TestEqual(TEXT("Rain sound follows the rain"), FDASoundscape::Presence(Rain, Changed), 0.4f);

	FDASoundRule Wilds;
	Wilds.Place = EDASoundPlace::Wilds;
	TestEqual(TEXT("Wilds sounds stay out of safe country"), FDASoundscape::Presence(Wilds, SummerNight), 0.f);
	Changed = SummerNight;
	Changed.bWilds = true;
	TestEqual(TEXT("Wilds sounds play in the wilds"), FDASoundscape::Presence(Wilds, Changed), 1.f);

	TestEqual(TEXT("Inside town"), FDASoundscape::TownPresence(1000.f, 3000.f, 4000.f), 1.f);
	TestEqual(TEXT("Halfway out"), FDASoundscape::TownPresence(5000.f, 3000.f, 4000.f), 0.5f);
	TestEqual(TEXT("Well outside"), FDASoundscape::TownPresence(9000.f, 3000.f, 4000.f), 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAudioEnvelopeTest, "DA.Audio.Soundscape.Crossfade",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FDAAudioEnvelopeTest::RunTest(const FString& Parameters)
{
	for (float Time = 0.f; Time <= 5.f; Time += 0.5f)
	{
		const float Old = FDASoundscape::Envelope(60.f, 5.f - Time, 5.f, 5.f);
		const float New = FDASoundscape::Envelope(Time, 60.f, 5.f, 5.f);
		TestTrue(TEXT("Two crossing voices keep an even loudness"), FMath::IsNearlyEqual(Old * Old + New * New, 1.f, 0.001f));
	}
	TestEqual(TEXT("No fades means full from the first moment"), FDASoundscape::Envelope(0.f, 1.f, 0.f, 0.f), 1.f);

	FRandomStream Random(7);
	int32 Previous = INDEX_NONE;
	for (int32 Round = 0; Round < 50; ++Round)
	{
		const int32 Pick = FDASoundscape::PickOther(3, Previous, Random);
		TestTrue(TEXT("Picks are in range and never repeat"), Pick >= 0 && Pick < 3 && Pick != Previous);
		Previous = Pick;
	}
	TestEqual(TEXT("A single sound repeats"), FDASoundscape::PickOther(1, 0, Random), 0);
	TestEqual(TEXT("Nothing to pick from"), FDASoundscape::PickOther(0, 0, Random), static_cast<int32>(INDEX_NONE));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAudioMusicMoodTest, "DA.Audio.Music.Mood",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FDAAudioMusicMoodTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("A boss beats everything"), FDAMusicDirector::ChooseMood(true, true, 1.f, 1.f, true) == EDAMusicMood::Boss);
	TestTrue(TEXT("A fight in town is a fight"), FDAMusicDirector::ChooseMood(false, true, 1.f, 1.f, false) == EDAMusicMood::Combat);
	TestTrue(TEXT("Town by day"), FDAMusicDirector::ChooseMood(false, false, 1.f, 1.f, false) == EDAMusicMood::Town);
	TestTrue(TEXT("Town by night"), FDAMusicDirector::ChooseMood(false, false, 1.f, 0.f, false) == EDAMusicMood::TownNight);
	TestTrue(TEXT("Wilds"), FDAMusicDirector::ChooseMood(false, false, 0.f, 1.f, true) == EDAMusicMood::Wilds);
	TestTrue(TEXT("Country by night"), FDAMusicDirector::ChooseMood(false, false, 0.f, 0.f, false) == EDAMusicMood::ExploreNight);

	FDASoundLibrary Library;
	TestNull(TEXT("An empty library has no music"), Library.FindMusic(EDAMusicMood::Boss));
	Library.Music.Add(EDAMusicMood::Explore);
	TestNotNull(TEXT("Town music falls back to exploring"), Library.FindMusic(EDAMusicMood::TownNight));
	TestNull(TEXT("Fights never fall back to calm music"), Library.FindMusic(EDAMusicMood::Boss));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAudioMusicDirectorTest, "DA.Audio.Music.Director",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FDAAudioMusicDirectorTest::RunTest(const FString& Parameters)
{
	FDAMusicRules Rules;
	Rules.ArrivalQuiet = 5.f;
	Rules.QuietMin = Rules.QuietMax = 60.f;
	Rules.SettleSeconds = 6.f;
	FRandomStream Random(1);
	FDAMusicDirector Director;

	// Seconds until the director orders a start, one second at a time.
	const auto SecondsToStart = [&](EDAMusicMood Mood)
	{
		for (int32 Second = 1; Second <= 300; ++Second)
		{
			if (Director.Update(1.f, Mood, false, Rules, Random).bStart)
			{
				return Second;
			}
		}
		return 0;
	};
	TestEqual(TEXT("First track after the arrival quiet"), SecondsToStart(EDAMusicMood::Explore), 5);

	FDAMusicOrder Order;
	for (int32 Second = 0; Second < 20; ++Second)
	{
		Order = Director.Update(1.f, EDAMusicMood::ExploreNight, true, Rules, Random);
		TestFalse(TEXT("Nightfall lets the track finish"), Order.bStop || Order.bStart);
	}
	TestTrue(TEXT("The mood did turn to night"), Director.GetMood() == EDAMusicMood::ExploreNight);
	TestEqual(TEXT("A rest after the track"), SecondsToStart(EDAMusicMood::ExploreNight), 60);

	for (int32 Second = 0; Second < 4; ++Second)
	{
		Order = Director.Update(1.f, EDAMusicMood::Town, true, Rules, Random);
		TestFalse(TEXT("Brushing past a town changes nothing"), Order.bStop);
	}
	Order = Director.Update(1.f, EDAMusicMood::ExploreNight, true, Rules, Random);
	int32 Settled = 0;
	for (int32 Second = 1; Second <= 20 && Settled == 0; ++Second)
	{
		Settled = Director.Update(1.f, EDAMusicMood::Town, true, Rules, Random).bStop ? Second : 0;
	}
	TestTrue(TEXT("Staying in town changes the music"), Settled >= 6 && Settled <= 8);
	TestTrue(TEXT("Town music starts soon after"), SecondsToStart(EDAMusicMood::Town) <= 5);

	Order = Director.Update(0.1f, EDAMusicMood::Combat, true, Rules, Random);
	TestTrue(TEXT("A fight cuts in at once"), Order.bStop && Order.bStart && Order.Mood == EDAMusicMood::Combat);
	Order = Director.Update(0.1f, EDAMusicMood::Combat, true, Rules, Random);
	TestFalse(TEXT("And then plays on"), Order.bStop || Order.bStart);
	Order = Director.Update(0.1f, EDAMusicMood::Town, true, Rules, Random);
	TestTrue(TEXT("Fight music stops when the fight is over"), Order.bStop && !Order.bStart);
	TestTrue(TEXT("Then the world is quiet a while"), SecondsToStart(EDAMusicMood::Town) >= 59);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAudioFightMemoryTest, "DA.Audio.Music.Fights",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FDAAudioFightMemoryTest::RunTest(const FString& Parameters)
{
	FDAFightMemory Fights;
	FDAEnemySighting Bandit;
	Bandit.Id = 1;
	Bandit.TelegraphSerial = 4;
	Bandit.HealthFraction = 0.5f;
	Fights.Observe(Bandit, 100.0);
	TestFalse(TEXT("Coming upon a wounded enemy is not a fight"), Fights.IsFighting(100.0, 10.f));
	Bandit.TelegraphSerial = 5;
	Fights.Observe(Bandit, 101.0);
	TestTrue(TEXT("An attack is a fight"), Fights.IsFighting(101.0, 10.f));
	TestTrue(TEXT("It lingers"), Fights.IsFighting(110.0, 10.f));
	TestFalse(TEXT("Then it is over"), Fights.IsFighting(112.0, 10.f));

	FDAEnemySighting Deer;
	Deer.Id = 2;
	Deer.bAnimal = true;
	Fights.Observe(Deer, 200.0);
	Deer.HealthFraction = 0.4f;
	Fights.Observe(Deer, 201.0);
	TestFalse(TEXT("Hunting a deer is not a battle"), Fights.IsFighting(201.0, 10.f));

	FDAEnemySighting Boss;
	Boss.Id = 3;
	Boss.bBoss = true;
	Fights.Observe(Boss, 300.0);
	Boss.HealthFraction = 0.9f;
	Fights.Observe(Boss, 301.0);
	TestTrue(TEXT("Hitting a boss starts its music"), Fights.IsBossFight(301.0, 10.f));
	Boss.HealthFraction = 0.f;
	Boss.bDead = true;
	Fights.Observe(Boss, 302.0);
	TestFalse(TEXT("Its death ends it"), Fights.IsBossFight(302.0, 10.f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAudioLibraryTest, "DA.Audio.Library",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FDAAudioLibraryTest::RunTest(const FString& Parameters)
{
	FDASoundLibrary Library;
	FString Error;
	TestFalse(TEXT("An unknown time of day is refused"), FDASoundLibrary::ParseJson(
		TEXT("{\"Ambience\":[{\"Id\":\"A\",\"Time\":\"Teatime\",\"Sounds\":[\"/Game/A\"]}]}"), Library, Error));
	TestTrue(TEXT("The error names the entry"), Error.Contains(TEXT("'A'")));
	TestFalse(TEXT("An unknown mood is refused"), FDASoundLibrary::ParseJson(TEXT("{\"Music\":[{\"Mood\":\"Jolly\"}]}"), Library, Error));

	FString Json;
	if (!TestTrue(TEXT("Audio.json is there"), FFileHelper::LoadFileToString(Json, *(FPaths::ProjectContentDir() / TEXT("DarkAge/Data/Audio.json")))))
	{
		return false;
	}
	if (!TestTrue(TEXT("Audio.json parses"), FDASoundLibrary::ParseJson(Json, Library, Error)))
	{
		AddError(Error);
		return false;
	}
	for (int32 Index = 0; Index < static_cast<int32>(EDAMusicMood::Count); ++Index)
	{
		const FDAMusicList* List = Library.Music.Find(static_cast<EDAMusicMood>(Index));
		TestTrue(TEXT("Every mood has tracks of its own"), List && List->Tracks.Num() > 0);
	}
	TestTrue(TEXT("There are loops and one-off sounds"), Library.Ambience.Num() > 0 && Library.OneShots.Num() > 0);
	for (const FDASoundRule& Rule : Library.Ambience)
	{
		for (const FSoftObjectPath& Path : Rule.Sounds)
		{
			TestTrue(TEXT("Paths are whole asset paths"), Path.IsValid() && !Path.GetAssetName().IsEmpty());
		}
	}

	const int32 Loops = Library.Ambience.Num();
	const int32 Dropped = Library.KeepInstalled([](const FSoftObjectPath& Path) { return Path.ToString().Contains(TEXT("Rain")); });
	TestTrue(TEXT("Missing packs drop out and the rest stays"), Dropped > 0 && Library.Ambience.Num() > 0 && Library.Ambience.Num() < Loops);
	TestEqual(TEXT("Moods with no installed tracks are gone"), Library.Music.Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAudioVolumesTest, "DA.Audio.Volumes",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FDAAudioVolumesTest::RunTest(const FString& Parameters)
{
	const float MusicBefore = FDAAudioVolumes::Get(EDAAudioCategory::Music);
	const float AmbienceBefore = FDAAudioVolumes::Get(EDAAudioCategory::Ambience);
	FDAAudioVolumes::Set(EDAAudioCategory::Music, 0.3f);
	TestEqual(TEXT("A volume is kept"), FDAAudioVolumes::Get(EDAAudioCategory::Music), 0.3f);
	TestEqual(TEXT("Others are left alone"), FDAAudioVolumes::Get(EDAAudioCategory::Ambience), AmbienceBefore);
	FDAAudioVolumes::Set(EDAAudioCategory::Music, 7.f);
	TestEqual(TEXT("Volumes stop at full"), FDAAudioVolumes::Get(EDAAudioCategory::Music), 1.f);
	FDAAudioVolumes::Set(EDAAudioCategory::Music, MusicBefore);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS

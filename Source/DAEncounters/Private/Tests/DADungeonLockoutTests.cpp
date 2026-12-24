// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Boss lockouts: how long they last on either clock, who they are kept for, and saving them. The trip through a gate is in
// DADungeonGateTests.cpp. Run: Automation RunTests DA.Encounters.Dungeon.Lockout

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Dungeon/DADungeonLockout.h"
#include "Dungeon/DADungeonSettings.h"
#include "UObject/StrongObjectPtr.h"

namespace DADungeonLockoutTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
	constexpr int64 Hour = 3600;
	constexpr int64 Day = 86400;

	FDADungeonLockoutTime At(int64 Real, int64 World, double Ratio = 4.0)
	{
		FDADungeonLockoutTime Time;
		Time.Real = Real;
		Time.World = World;
		Time.WorldPerReal = Ratio;
		return Time;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDADungeonLockoutClockTest, "DA.Encounters.Dungeon.Lockout.Clocks", DADungeonLockoutTests::Flags)
bool FDADungeonLockoutClockTest::RunTest(const FString& Parameters)
{
	using namespace DADungeonLockoutTests;
	FDADungeonLockoutRules Rules;
	Rules.RealHours = 20.f;
	Rules.WorldDays = 7.f;
	FDADungeonBossKill Kill;
	Kill.Real = 1000000;
	Kill.World = 500000;
	const auto Left = [&](int64 RealPassed, int64 WorldPassed, double Ratio = 4.0)
	{
		return Kill.SecondsLeft(Rules, At(Kill.Real + RealPassed, Kill.World + WorldPassed, Ratio));
	};

	TestEqual(TEXT("At first, 20 real hours: a week takes 42"), Left(0, 0), 20.0 * Hour, 0.5);
	TestEqual(TEXT("Halfway"), Left(10 * Hour, 40 * Hour), 10.0 * Hour, 0.5);
	TestEqual(TEXT("Over after 20 real hours"), Left(20 * Hour, 80 * Hour), 0.0);
	TestEqual(TEXT("Over after an in-game week, however short"), Left(60, 7 * Day), 0.0);
	TestEqual(TEXT("A world that stands still leaves real time"), Left(Hour, 0, 0.0), 19.0 * Hour, 0.5);
	TestEqual(TEXT("A clock set back does not add to it"), Left(-50 * Hour, -Day), 20.0 * Hour, 0.5);

	Rules.Clock = EDADungeonLockoutClock::RealTime;
	TestEqual(TEXT("Real time ignores the world"), Left(Hour, 30 * Day), 19.0 * Hour, 0.5);
	Rules.Clock = EDADungeonLockoutClock::WorldTime;
	TestEqual(TEXT("World time ignores the hours, and is told in real time"), Left(100 * Hour, 3 * Day), 4.0 * Day / 4.0, 0.5);
	TestEqual(TEXT("Without a world clock, real time counts"), Kill.SecondsLeft(Rules, At(Kill.Real + Hour, -1)), 19.0 * Hour, 0.5);
	Rules.bLockout = false;
	TestEqual(TEXT("Switched off"), Left(0, 0), 0.0);

	const TStrongObjectPtr<UDADungeonSettings> Settings(NewObject<UDADungeonSettings>());
	Settings->Lockout.RealHours = 20.f;
	Settings->LockoutOverrides.Reset();
	Settings->LockoutOverrides.AddDefaulted();
	FDADungeonLockoutOverride& Override = Settings->LockoutOverrides.AddDefaulted_GetRef();
	Override.DungeonId = TEXT("Test_Deep");
	Override.Rules.RealHours = 100.f;
	TestEqual(TEXT("An override"), Settings->GetLockoutRules(TEXT("Test_Deep")).RealHours, 100.f);
	TestEqual(TEXT("Everyone else"), Settings->GetLockoutRules(TEXT("Test_Other")).RealHours, 20.f);
	TestEqual(TEXT("An unnamed override is for nobody"), Settings->GetLockoutRules(NAME_None).RealHours, 20.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDADungeonLockoutLedgerTest, "DA.Encounters.Dungeon.Lockout.Ledger", DADungeonLockoutTests::Flags)
bool FDADungeonLockoutLedgerTest::RunTest(const FString& Parameters)
{
	using namespace DADungeonLockoutTests;
	const FDAPlayerKey Ann(TEXT("NULL:ann"));
	const FDAPlayerKey Bob(TEXT("NULL:bob"));
	const FDAPlayerKey Guest(TEXT("Session:7"));
	const FName Barrow(TEXT("Barrow"));
	const FName Deep(TEXT("Test_Deep"));
	const auto KillAt = [](int64 Real)
	{
		FDADungeonBossKill Kill;
		Kill.Real = Real;
		Kill.World = Real * 4;
		return Kill;
	};
	FDADungeonLockoutLedger Ledger;
	Ledger.Add(Ann, Barrow, KillAt(1000));
	Ledger.Add(Ann, Barrow, KillAt(500));
	Ledger.Add(Ann, Deep, KillAt(2000));
	Ledger.Add(Bob, Barrow, KillAt(3000));
	Ledger.Add(Guest, Barrow, KillAt(3000));
	Ledger.Add(Bob, NAME_None, KillAt(3000));
	Ledger.Add(FDAPlayerKey(), Barrow, KillAt(3000));
	TestEqual(TEXT("Three players"), Ledger.GetAll().Num(), 3);
	TestTrue(TEXT("The later kill counts"), Ledger.Find(Ann, Barrow) && Ledger.Find(Ann, Barrow)->Real == 1000);
	TestNull(TEXT("A gate without an ID has no lockout"), Ledger.Find(Bob, NAME_None));

	TArray<uint8> Data;
	Ledger.Write(Data);
	FDADungeonLockoutLedger Loaded;
	FString Error;
	constexpr uint32 Version = FDADungeonLockoutLedger::SectionVersion;
	TestTrue(TEXT("Reads back"), Loaded.Read(Version, Data, Error));
	TestEqual(TEXT("Without the guest, whose ID goes to someone else next time"), Loaded.GetAll().Num(), 2);
	const FDADungeonBossKill* DeepKill = Loaded.Find(Ann, Deep);
	TestTrue(TEXT("Both clocks"), DeepKill && DeepKill->Real == 2000 && DeepKill->World == 8000);
	TestFalse(TEXT("Another version"), Loaded.Read(Version + 1, Data, Error));
	for (int32 Length = 0; Length < Data.Num(); ++Length)
	{
		const TArray<uint8> Cut(Data.GetData(), Length);
		if (Loaded.Read(Version, Cut, Error))
		{
			AddError(FString::Printf(TEXT("Cut to %d bytes it was still read"), Length));
		}
	}
	Data.Add(0);
	TestFalse(TEXT("Trailing bytes"), Loaded.Read(Version, Data, Error));
	TestEqual(TEXT("Damaged data changes nothing"), Loaded.GetAll().Num(), 2);

	FDADungeonLockoutRules Rules;
	Rules.Clock = EDADungeonLockoutClock::RealTime;
	Rules.RealHours = 1.f;
	const auto RulesFor = [&Rules](FName) -> const FDADungeonLockoutRules& { return Rules; };
	Rules.bLockout = false;
	Loaded.Prune(At(1000000, 1000000), RulesFor);
	TestEqual(TEXT("Nothing is forgotten while switched off"), Loaded.GetAll().Num(), 2);
	Rules.bLockout = true;
	Loaded.Prune(At(2500 + Hour, 0), RulesFor);
	TestTrue(TEXT("Those that are over are forgotten"), !Loaded.Find(Ann, Barrow) && !Loaded.Find(Ann, Deep) && Loaded.Find(Bob, Barrow));
	TestEqual(TEXT("...with players who have none left"), Loaded.GetAll().Num(), 1);

	TestEqual(TEXT("Lifting one player's for one dungeon"), Ledger.Clear(Ann, Deep), 1);
	TestNotNull(TEXT("...leaves the other"), Ledger.Find(Ann, Barrow));
	TestEqual(TEXT("Lifting one that is not there"), Ledger.Clear(Ann, Deep), 0);
	TestEqual(TEXT("Lifting everyone's for a dungeon"), Ledger.Clear(FDAPlayerKey(), Barrow), 3);
	TestTrue(TEXT("...leaves nobody"), Ledger.GetAll().IsEmpty());
	return true;
}

#endif

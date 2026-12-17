// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for saving the world clock. Plain data, no world needed.
// Run: Window > Test Automation, filter "DA.Simulation.World.Persistence", or
//   UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.Simulation.World.Persistence;Quit" -unattended -nullrhi -nosound

#include "Misc/AutomationTest.h"

#include <limits>

#if WITH_DEV_AUTOMATION_TESTS

#include "World/DAWorldClockPersistence.h"

namespace DAWorldClockPersistenceTests
{
	constexpr EAutomationTestFlags WcTestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
}

using namespace DAWorldClockPersistenceTests;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAWorldClockRoundTripTest, "DA.Simulation.World.Persistence.RoundTripIsExact", WcTestFlags)
bool FDAWorldClockRoundTripTest::RunTest(const FString& Parameters)
{
	FDAWorldClockSave Saved;
	Saved.WorldSeconds = 123456789.123456;
	Saved.SkyDayFraction = 0.3141592653589793;

	TArray<uint8> Bytes;
	DAWorldClockPersistence::Write(Saved, Bytes);

	TArray<uint8> Again;
	DAWorldClockPersistence::Write(Saved, Again);
	TestTrue(TEXT("Same data gives the same bytes"), Bytes == Again);

	FDAWorldClockSave Loaded;
	FString Error;
	TestTrue(TEXT("Reads back"), DAWorldClockPersistence::Read(DAWorldClockPersistence::SectionVersion, Bytes, Loaded, Error));
	TestTrue(TEXT("Values are bit-exact"), Loaded.WorldSeconds == Saved.WorldSeconds && Loaded.SkyDayFraction == Saved.SkyDayFraction);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAWorldClockRefuseTest, "DA.Simulation.World.Persistence.BadSectionsAreRefusedAndChangeNothing", WcTestFlags)
bool FDAWorldClockRefuseTest::RunTest(const FString& Parameters)
{
	FDAWorldClockSave Good;
	Good.WorldSeconds = 1000.0;
	Good.SkyDayFraction = 0.25;
	TArray<uint8> Bytes;
	DAWorldClockPersistence::Write(Good, Bytes);

	FDAWorldClockSave Out;
	Out.WorldSeconds = -7.0;
	Out.SkyDayFraction = 0.9;
	FString Error;
	const uint32 Version = DAWorldClockPersistence::SectionVersion;

	TestFalse(TEXT("Unknown version"), DAWorldClockPersistence::Read(Version + 1, Bytes, Out, Error));

	TArray<uint8> Short = Bytes;
	Short.SetNum(Short.Num() - 1);
	TestFalse(TEXT("Truncated"), DAWorldClockPersistence::Read(Version, Short, Out, Error));

	TArray<uint8> Long = Bytes;
	Long.Add(0);
	TestFalse(TEXT("Extra bytes"), DAWorldClockPersistence::Read(Version, Long, Out, Error));

	TArray<uint8> Empty;
	TestFalse(TEXT("Empty"), DAWorldClockPersistence::Read(Version, Empty, Out, Error));

	for (const FDAWorldClockSave& Bad : {
		FDAWorldClockSave{ -1.0, 0.5 },
		FDAWorldClockSave{ std::numeric_limits<double>::quiet_NaN(), 0.5 },
		FDAWorldClockSave{ std::numeric_limits<double>::infinity(), 0.5 },
		FDAWorldClockSave{ 10.0, 1.0 },
		FDAWorldClockSave{ 10.0, -0.1 },
		FDAWorldClockSave{ 10.0, std::numeric_limits<double>::quiet_NaN() } })
	{
		TArray<uint8> BadBytes;
		DAWorldClockPersistence::Write(Bad, BadBytes);
		TestFalse(*FString::Printf(TEXT("Rejects %f / %f"), Bad.WorldSeconds, Bad.SkyDayFraction), DAWorldClockPersistence::Read(Version, BadBytes, Out, Error));
		TestFalse(TEXT("A reason is given"), Error.IsEmpty());
	}

	TestTrue(TEXT("Failed reads leave the output alone"), Out.WorldSeconds == -7.0 && Out.SkyDayFraction == 0.9);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS

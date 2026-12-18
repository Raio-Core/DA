// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for lasting player identities in NPC memory. Plain data, no world needed.
// Run: filter "DA.Simulation.PlayerPersons".

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DAPlayerPersons.h"

namespace DAPlayerPersonsTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPlayerPersonsStableTest, "DA.Simulation.PlayerPersons.SameNumberAfterRestart", DAPlayerPersonsTests::Flags)

bool FDAPlayerPersonsStableTest::RunTest(const FString& Parameters)
{
	FDAPlayerPersonRegistry Registry;
	const int64 Robber = Registry.FindOrAssign(TEXT("Steam_76561198000000001"));
	const int64 Guest = Registry.FindOrAssign(TEXT("Session_256"));
	TestTrue(TEXT("A player gets a number"), Robber > 0);
	TestEqual(TEXT("Asking again gives the same number (a reconnect)"), Registry.FindOrAssign(TEXT("Steam_76561198000000001")), Robber);
	TestTrue(TEXT("Different players, different numbers"), Guest != Robber);
	TestEqual(TEXT("None gets no number"), Registry.FindOrAssign(NAME_None), static_cast<int64>(0));

	TArray<uint8> Data, Again;
	DAPlayerPersonPersistence::Write(Registry, Data);
	DAPlayerPersonPersistence::Write(Registry, Again);
	TestTrue(TEXT("Deterministic"), Data == Again);

	FDAPlayerPersonRegistry Restarted;
	FString Error;
	if (!TestTrue(TEXT("Reads back"), DAPlayerPersonPersistence::Read(DAPlayerPersonPersistence::SectionVersion, Data, Restarted, Error)))
	{
		AddError(Error);
		return false;
	}
	TestEqual(TEXT("After a restart the robber is still the same person"), Restarted.Find(TEXT("Steam_76561198000000001")), Robber);
	TestEqual(TEXT("A per-session guest is not saved"), Restarted.Find(TEXT("Session_256")), static_cast<int64>(0));
	const int64 Newcomer = Restarted.FindOrAssign(TEXT("Steam_76561198000000002"));
	TestTrue(TEXT("Numbers are never reused, not even the guest's"), Newcomer != Robber && Newcomer != Guest);

	TArray<uint8> Truncated = Data;
	Truncated.SetNum(Data.Num() - 1);
	FDAPlayerPersonRegistry Untouched;
	Untouched.FindOrAssign(TEXT("Steam_1"));
	TestFalse(TEXT("Truncated data is refused"), DAPlayerPersonPersistence::Read(DAPlayerPersonPersistence::SectionVersion, Truncated, Untouched, Error));
	TestEqual(TEXT("A refused read leaves the registry alone"), Untouched.GetAll().Num(), 1);
	TestFalse(TEXT("Unknown version is refused"), DAPlayerPersonPersistence::Read(99, Data, Untouched, Error));
	return true;
}

#endif

// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Chat/DAChatRouter.h"
#include "Persistence/DAChatPersistence.h"

namespace DAChatPersistenceTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	FDAChatIgnoreEntry IgnoreEntry(const TCHAR* Key, const TCHAR* Name)
	{
		return FDAChatIgnoreEntry{FDAPlayerKey(Key), Name};
	}

	/** Two players with lists (one with a rename-worthy name) and one owner whose list went empty. */
	TMap<FDAPlayerKey, TArray<FDAChatIgnoreEntry>> MakeLists()
	{
		TMap<FDAPlayerKey, TArray<FDAChatIgnoreEntry>> Lists;
		Lists.Add(FDAPlayerKey(TEXT("steam:200")), {IgnoreEntry(TEXT("steam:300"), TEXT("Griefer")), IgnoreEntry(TEXT("steam:400"), TEXT("Spam Bot"))});
		Lists.Add(FDAPlayerKey(TEXT("steam:100")), {IgnoreEntry(TEXT("steam:300"), TEXT("Gr\u00e9fer"))});
		Lists.Add(FDAPlayerKey(TEXT("steam:500")), {});
		return Lists;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAChatPersistenceRoundTripTest, "DA.Gameplay.Persistence.Chat.IgnoreListsRoundTrip", DAChatPersistenceTests::Flags)
bool FDAChatPersistenceRoundTripTest::RunTest(const FString& Parameters)
{
	const TMap<FDAPlayerKey, TArray<FDAChatIgnoreEntry>> Lists = DAChatPersistenceTests::MakeLists();
	TArray<uint8> Bytes;
	DAChatPersistence::Write(Lists, Bytes);

	TMap<FDAPlayerKey, TArray<FDAChatIgnoreEntry>> Loaded;
	FString Error;
	TestTrue(*FString::Printf(TEXT("Reads back (%s)"), *Error), DAChatPersistence::Read(DAChatPersistence::SectionVersion, Bytes, Loaded, Error));
	TestEqual(TEXT("Empty lists are not saved"), Loaded.Num(), 2);
	const TArray<FDAChatIgnoreEntry>* Two = Loaded.Find(FDAPlayerKey(TEXT("steam:200")));
	if (TestNotNull(TEXT("First owner kept"), Two))
	{
		TestEqual(TEXT("Both entries kept"), Two->Num(), 2);
		TestEqual(TEXT("Order kept (oldest first)"), (*Two)[0].Name, FString(TEXT("Griefer")));
		TestTrue(TEXT("Keys kept"), (*Two)[1].Key == FDAPlayerKey(TEXT("steam:400")));
	}
	const TArray<FDAChatIgnoreEntry>* One = Loaded.Find(FDAPlayerKey(TEXT("steam:100")));
	if (TestNotNull(TEXT("Second owner kept"), One) && One->Num() == 1)
	{
		TestEqual(TEXT("Non-ASCII names survive"), (*One)[0].Name, FString(TEXT("Gr\u00e9fer")));
	}

	// The router applies a loaded save as if each player had typed /ignore, so the ignore really works after restart.
	FDAChatRouter Router;
	Router.Rules.MaxIgnored = 1;
	Router.ReplaceAllIgnored(Loaded);
	TestTrue(TEXT("Loaded list is enforced"), Router.IsIgnoring(FDAPlayerKey(TEXT("steam:100")), FDAPlayerKey(TEXT("steam:300"))));
	TestEqual(TEXT("A list over the live cap is cut"), Router.GetIgnored(FDAPlayerKey(TEXT("steam:200"))).Num(), 1);
	TestFalse(TEXT("Nobody else picks up an ignore"), Router.IsIgnoring(FDAPlayerKey(TEXT("steam:300")), FDAPlayerKey(TEXT("steam:100"))));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAChatPersistenceDeterministicTest, "DA.Gameplay.Persistence.Chat.SameDataSameBytes", DAChatPersistenceTests::Flags)
bool FDAChatPersistenceDeterministicTest::RunTest(const FString& Parameters)
{
	const TMap<FDAPlayerKey, TArray<FDAChatIgnoreEntry>> Lists = DAChatPersistenceTests::MakeLists();
	// The same lists added in another order must still write the same bytes, so unchanged worlds save identically.
	TMap<FDAPlayerKey, TArray<FDAChatIgnoreEntry>> Reordered;
	Reordered.Add(FDAPlayerKey(TEXT("steam:100")), Lists[FDAPlayerKey(TEXT("steam:100"))]);
	Reordered.Add(FDAPlayerKey(TEXT("steam:200")), Lists[FDAPlayerKey(TEXT("steam:200"))]);
	TArray<uint8> A;
	TArray<uint8> B;
	DAChatPersistence::Write(Lists, A);
	DAChatPersistence::Write(Reordered, B);
	TestTrue(TEXT("Same lists give the same bytes"), A == B);

	TArray<uint8> Empty;
	DAChatPersistence::Write({}, Empty);
	TMap<FDAPlayerKey, TArray<FDAChatIgnoreEntry>> Loaded;
	FString Error;
	TestTrue(TEXT("An empty section reads back"), DAChatPersistence::Read(DAChatPersistence::SectionVersion, Empty, Loaded, Error));
	TestEqual(TEXT("And holds nothing"), Loaded.Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAChatPersistenceRefusesBadDataTest, "DA.Gameplay.Persistence.Chat.RefusesBadData", DAChatPersistenceTests::Flags)
bool FDAChatPersistenceRefusesBadDataTest::RunTest(const FString& Parameters)
{
	TArray<uint8> Good;
	DAChatPersistence::Write(DAChatPersistenceTests::MakeLists(), Good);

	TMap<FDAPlayerKey, TArray<FDAChatIgnoreEntry>> Kept;
	Kept.Add(FDAPlayerKey(TEXT("keep")), {DAChatPersistenceTests::IgnoreEntry(TEXT("x"), TEXT("X"))});
	FString Error;

	TestFalse(TEXT("Another version is refused"), DAChatPersistence::Read(DAChatPersistence::SectionVersion + 1, Good, Kept, Error));
	for (int32 Cut = 0; Cut < Good.Num(); ++Cut)
	{
		TArray<uint8> Short(Good.GetData(), Cut);
		if (DAChatPersistence::Read(DAChatPersistence::SectionVersion, Short, Kept, Error))
		{
			AddError(FString::Printf(TEXT("A section cut to %d of %d bytes was accepted"), Cut, Good.Num()));
			break;
		}
	}
	TArray<uint8> Long = Good;
	Long.Add(0);
	TestFalse(TEXT("Extra bytes are refused"), DAChatPersistence::Read(DAChatPersistence::SectionVersion, Long, Kept, Error));

	// An entry with an empty key would never match anyone; the whole section is refused instead of loaded half-right.
	TMap<FDAPlayerKey, TArray<FDAChatIgnoreEntry>> BadEntry;
	BadEntry.Add(FDAPlayerKey(TEXT("owner")), {DAChatPersistenceTests::IgnoreEntry(TEXT(""), TEXT("Nobody"))});
	TArray<uint8> BadBytes;
	DAChatPersistence::Write(BadEntry, BadBytes);
	TestFalse(TEXT("An empty entry key is refused"), DAChatPersistence::Read(DAChatPersistence::SectionVersion, BadBytes, Kept, Error));

	TestTrue(TEXT("A refused read leaves the live lists alone"), Kept.Num() == 1 && Kept.Contains(FDAPlayerKey(TEXT("keep"))));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS

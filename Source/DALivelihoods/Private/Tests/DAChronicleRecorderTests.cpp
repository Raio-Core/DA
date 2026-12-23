// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Which deeds reach the Chronicle. Run: Automation RunTests DA.Livelihoods.Chronicle

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Chronicle/DAChronicleSettings.h"

namespace DAChronicleRecorderTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAChronicleTerritoryFeatTest, "DA.Livelihoods.Chronicle.TerritoryFeats", DAChronicleRecorderTests::Flags)
bool FDAChronicleTerritoryFeatTest::RunTest(const FString& Parameters)
{
	FDAChronicleRules Rules;
	FDAChronicleFeat Feat;
	const FString Iron(TEXT("Iron Company"));
	const FString Ash(TEXT("Ash Wardens"));
	const FString Keep(TEXT("Ashford Keep"));

	TestTrue(TEXT("A claim is a story"), Rules.FeatForTerritoryEvent(EDATerritoryEventType::Claimed, Iron, FString(), Keep, Feat));
	TestTrue(TEXT("...of a keep claimed"), Feat.Kind == EDAChronicleKind::KeepClaimed && Feat.Actor == Iron && Feat.Subject == Keep);

	TestTrue(TEXT("A lost keep is a story"), Rules.FeatForTerritoryEvent(EDATerritoryEventType::SiegeWonByAttackers, Iron, Ash, Keep, Feat));
	TestTrue(TEXT("...told as the keep falling to the attackers"), Feat.Kind == EDAChronicleKind::KeepFallen && Feat.Actor == Iron && Feat.Subject == Keep);

	TestTrue(TEXT("A held keep is a story"), Rules.FeatForTerritoryEvent(EDATerritoryEventType::SiegeWonByDefenders, Ash, Iron, Keep, Feat));
	TestTrue(TEXT("...told as the defenders beating the attackers"), Feat.Kind == EDAChronicleKind::WarWon && Feat.Actor == Ash && Feat.Subject == Iron);

	TestFalse(TEXT("Upkeep is not a story"), Rules.FeatForTerritoryEvent(EDATerritoryEventType::UpkeepPaid, Iron, FString(), Keep, Feat));
	TestFalse(TEXT("A taken objective is not a story"), Rules.FeatForTerritoryEvent(EDATerritoryEventType::ObjectiveTaken, Iron, Ash, Keep, Feat));

	Rules.bRecordSieges = false;
	TestFalse(TEXT("Sieges can be switched off"), Rules.FeatForTerritoryEvent(EDATerritoryEventType::SiegeWonByAttackers, Iron, Ash, Keep, Feat));
	TestTrue(TEXT("...without silencing claims"), Rules.FeatForTerritoryEvent(EDATerritoryEventType::Claimed, Iron, FString(), Keep, Feat));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAChronicleRepeatTest, "DA.Livelihoods.Chronicle.Repeats", DAChronicleRecorderTests::Flags)
bool FDAChronicleRepeatTest::RunTest(const FString& Parameters)
{
	FDAChronicleRules Rules;
	Rules.RepeatQuietWorldHours = 10.f;
	const double Hour = 3600.0;

	FDAChronicleLog Log;
	Log.Record(EDAChronicleKind::BossSlain, TEXT("Aldric"), TEXT("the Seal-Eater"), NAME_None, NAME_None, 100.0 * Hour);

	FDAChronicleFeat Feat;
	Feat.Kind = EDAChronicleKind::BossSlain;
	Feat.Actor = TEXT("Aldric");
	Feat.Subject = TEXT("the Seal-Eater");
	TestTrue(TEXT("Again five hours later is a repeat"), Rules.IsRepeat(Feat, 105.0 * Hour, Log.GetEntries()));
	TestFalse(TEXT("Again after the quiet time is news"), Rules.IsRepeat(Feat, 111.0 * Hour, Log.GetEntries()));

	FDAChronicleFeat Other = Feat;
	Other.Actor = TEXT("Edda");
	TestFalse(TEXT("Someone else doing it is news"), Rules.IsRepeat(Other, 105.0 * Hour, Log.GetEntries()));

	Rules.RepeatQuietWorldHours = 0.f;
	TestFalse(TEXT("0 writes every one"), Rules.IsRepeat(Feat, 100.0 * Hour, Log.GetEntries()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAChroniclePartyNameTest, "DA.Livelihoods.Chronicle.PartyNames", DAChronicleRecorderTests::Flags)
bool FDAChroniclePartyNameTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Alone"), FDAChronicleRules::DescribeParty(TEXT("Aldric"), 0), FString(TEXT("Aldric")));
	TestEqual(TEXT("With one"), FDAChronicleRules::DescribeParty(TEXT("Aldric"), 1), FString(TEXT("Aldric and another")));
	TestEqual(TEXT("With three"), FDAChronicleRules::DescribeParty(TEXT("Aldric"), 3), FString(TEXT("Aldric and 3 others")));
	TestTrue(TEXT("Nobody stays nobody"), FDAChronicleRules::DescribeParty(FString(), 3).IsEmpty());
	return true;
}

#endif

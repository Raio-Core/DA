// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Misc/AutomationTest.h"
#include "World/DAChronicle.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace DAChronicleTestsPrivate
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAChronicleRecordAndFormatTest, "DA.Simulation.Chronicle.RecordAndFormat", DAChronicleTestsPrivate::TestFlags)
bool FDAChronicleRecordAndFormatTest::RunTest(const FString& Parameters)
{
	FDAChronicleLog Log;
	TestEqual(TEXT("Empty actor rejected"), Log.Record(EDAChronicleKind::BossSlain, TEXT("   "), TEXT("The Seal-Eater"), FName("Region_OldMill"), FName("Faction_EmberCrown"), 100.0), int64(0));

	const int64 Id1 = Log.Record(EDAChronicleKind::BossSlain, TEXT("Aldric"), TEXT("The Seal-Eater"), FName("Region_OldMill"), FName("Faction_EmberCrown"), 1200.0, true);
	const int64 Id2 = Log.Record(EDAChronicleKind::MasterworkForged, TEXT("Edda"), TEXT("Ironclad Axe"), FName("Region_Coldford"), FName("Faction_Wyrdkin"), 2400.0, false);

	TestEqual(TEXT("First ID is 1"), Id1, int64(1));
	TestEqual(TEXT("Second ID is 2"), Id2, int64(2));
	TestEqual(TEXT("Two entries stored"), Log.GetEntries().Num(), 2);

	const FString Story = FDAChronicleLog::FormatStoryLine(Log.GetEntries()[0]);
	TestTrue(TEXT("Story names actor"), Story.Contains(TEXT("Aldric")));
	TestTrue(TEXT("Story names subject"), Story.Contains(TEXT("The Seal-Eater")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAChronicleEvictionAndQueryTest, "DA.Simulation.Chronicle.EvictionAndQuery", DAChronicleTestsPrivate::TestFlags)
bool FDAChronicleEvictionAndQueryTest::RunTest(const FString& Parameters)
{
	FDAChronicleLog Log(3);
	Log.Record(EDAChronicleKind::KeepClaimed, TEXT("IronGuild"), TEXT("Barrowgate Keep"), FName("Region_Barrowgate"), FName("Faction_Wyrdkin"), 100.0, true);
	Log.Record(EDAChronicleKind::HeroicFeat, TEXT("Bob"), TEXT("saved a cart"), FName("Region_A"), FName("Faction_EmberCrown"), 200.0, false);
	Log.Record(EDAChronicleKind::HeroicFeat, TEXT("Cara"), TEXT("cleared a ditch"), FName("Region_B"), FName("Faction_EmberCrown"), 300.0, false);
	Log.Record(EDAChronicleKind::BossSlain, TEXT("Dan"), TEXT("Pyre-Warden"), FName("Region_C"), FName("Faction_GreyCloister"), 400.0, true);

	TestEqual(TEXT("Capped at 3"), Log.GetEntries().Num(), 3);
	TestEqual(TEXT("Milestone kept, non-milestone Bob evicted"), Log.GetEntries()[0].ActorName, FString(TEXT("IronGuild")));

	const TArray<FDAChronicleEntry> Local = Log.QueryRecent(FName("Region_Barrowgate"), FName("Faction_Wyrdkin"), 1);
	TestEqual(TEXT("Region query returns 1"), Local.Num(), 1);
	TestEqual(TEXT("Matching region prioritized"), Local[0].ActorName, FString(TEXT("IronGuild")));

	// A full log of milestones drops a small new deed at once; the caller still gets that deed's own ID.
	FDAChronicleLog Full(1);
	Full.Record(EDAChronicleKind::BossSlain, TEXT("Dan"), TEXT("Pyre-Warden"), NAME_None, NAME_None, 100.0, true);
	const int64 Dropped = Full.Record(EDAChronicleKind::HeroicFeat, TEXT("Bob"), TEXT("saved a cart"), NAME_None, NAME_None, 200.0, false);
	TestEqual(TEXT("The evicted entry's own ID is returned"), Dropped, int64(2));
	TestEqual(TEXT("The milestone stayed"), Full.GetEntries()[0].EntryId, int64(1));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAChroniclePersistenceTest, "DA.Simulation.Chronicle.PersistenceRoundTrip", DAChronicleTestsPrivate::TestFlags)
bool FDAChroniclePersistenceTest::RunTest(const FString& Parameters)
{
	FDAChronicleLog Source;
	Source.Record(EDAChronicleKind::TownReclaimed, TEXT("Order"), TEXT("Ashcombe"), FName("Region_Ashcombe"), FName("Faction_GreyCloister"), 43200.0, true);
	Source.Record(EDAChronicleKind::BountyClaimed, TEXT("Hound"), TEXT("Red-Hand"), FName("Region_Emberford"), FName("Faction_EmberCrown"), 45000.0, false);

	TArray<uint8> Bytes;
	Source.WriteBytes(Bytes);

	FDAChronicleLog Restored;
	FString Err;
	TestTrue(TEXT("Valid bytes restore"), Restored.ReadBytes(FDAChronicleLog::SectionVersion, Bytes, Err));
	TestEqual(TEXT("NextEntryId preserved"), Restored.GetNextEntryId(), Source.GetNextEntryId());
	TestEqual(TEXT("Entry count preserved"), Restored.GetEntries().Num(), 2);
	TestEqual(TEXT("First actor preserved"), Restored.GetEntries()[0].ActorName, FString(TEXT("Order")));
	TestTrue(TEXT("Milestone preserved"), Restored.GetEntries()[0].bMilestone);

	TestFalse(TEXT("Bad version refused"), Restored.ReadBytes(99, Bytes, Err));
	TArray<uint8> Truncated = Bytes;
	Truncated.SetNum(FMath::Max(1, Truncated.Num() - 5));
	TestFalse(TEXT("Truncated bytes refused"), Restored.ReadBytes(FDAChronicleLog::SectionVersion, Truncated, Err));
	return true;
}

#endif

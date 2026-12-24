// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Information as a stale commodity: trade hearsay (dated prices moving along roads, blurring as they are retold) and
// survey maps (drawn from the world, decaying with age, following the inked map item between bags).
// Run: Automation RunTests DA.Livelihoods.Information

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Crafting/DACraftingStation.h"
#include "Crafting/DACraftingTags.h"
#include "Economy/DACoinPurse.h"
#include "Information/DASurveyMaps.h"
#include "Information/DATradeHearsay.h"
#include "Items/DAInventory.h"
#include "Market/DAMarketAccount.h"
#include "Market/DARegionalMarket.h"
#include "Persistence/DASaveCodec.h"
#include "Skills/DASkillLogic.h"
#include "Skills/DASkillPresets.h"
#include "Tests/DALivelihoodTestCatalog.h"

namespace DAInformationTests
{
	const FName InfoRegionA(TEXT("MarketRegion_Ashford"));
	const FName InfoRegionB(TEXT("MarketRegion_Brightwater"));
	const FName InfoRegionC(TEXT("MarketRegion_Coldford"));
	const FName InfoIngot(TEXT("Item_IronIngot"));
	const FName InfoSalt(TEXT("Item_Salt"));

	FDATradeHearsayRules MakeHearsayRules()
	{
		FDATradeHearsayRules Rules;
		Rules.MaxHops = 3;
		Rules.RelayDelayWorldHours = 2.f;
		Rules.BlurBasisPointsPerHop = 400;
		Rules.ForgetAfterWorldHours = 100.f;
		return Rules;
	}

	/** A -10h- B -5h- C, both ways. */
	void MakeRoads(FDATradeHearsayNetwork& Network)
	{
		TArray<FDATradeRoute> Roads;
		FDATradeRoute& AB = Roads.AddDefaulted_GetRef();
		AB.FromRegion = InfoRegionA;
		AB.ToRegion = InfoRegionB;
		AB.TravelWorldHours = 10.f;
		FDATradeRoute& BC = Roads.AddDefaulted_GetRef();
		BC.FromRegion = InfoRegionB;
		BC.ToRegion = InfoRegionC;
		BC.TravelWorldHours = 5.f;
		Network.SetRoutes(Roads);
	}

	FDAMarketSnapshot MakeSnapshot(FName SnapshotRegion, double AtHours, int64 IngotPrice)
	{
		FDAMarketSnapshot Snapshot;
		Snapshot.Region = SnapshotRegion;
		Snapshot.TakenAtHours = AtHours;
		FDAPriceNote& Note = Snapshot.Notes.AddDefaulted_GetRef();
		Note.ItemId = InfoIngot;
		Note.Price = IngotPrice;
		Note.Basis = EDAPriceBasis::LastTrade;
		return Snapshot;
	}

	FDASurveyFeature MakeFeature(const TCHAR* Key, EDASurveyFeatureKind Kind, double X, double Y, bool bActive = true)
	{
		FDASurveyFeature Feature;
		Feature.FeatureKey = FName(Key);
		Feature.Kind = Kind;
		Feature.Location = FVector2D(X, Y);
		Feature.bActive = bActive;
		return Feature;
	}

	TArray<FDASurveyFeature> MakeSurveyWorld()
	{
		TArray<FDASurveyFeature> Features;
		for (int32 Index = 0; Index < 20; ++Index)
		{
			Features.Add(MakeFeature(*FString::Printf(TEXT("Vein_%02d"), Index), EDASurveyFeatureKind::OreVein, 1000.0 * (Index + 1), 0.0));
		}
		Features.Add(MakeFeature(TEXT("Ford_Old"), EDASurveyFeatureKind::Ford, 0.0, 500.0));
		Features.Add(MakeFeature(TEXT("Rot_Burned"), EDASurveyFeatureKind::RootrotOutbreak, 0.0, 600.0, false));
		Features.Add(MakeFeature(TEXT("Vein_Far"), EDASurveyFeatureKind::OreVein, 900000.0, 0.0));
		return Features;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInfoHearsayTravelTest, "DA.Livelihoods.Information.Hearsay.TravelsAlongRoadsAndBlurs", DALivelihoodTests::Flags)
bool FDAInfoHearsayTravelTest::RunTest(const FString& Parameters)
{
	using namespace DAInformationTests;
	const FDATradeHearsayRules Rules = MakeHearsayRules();
	FDATradeHearsayNetwork Network;
	MakeRoads(Network);
	TestEqual(TEXT("Four one-way roads"), Network.NumRoutes(), 4);

	TestEqual(TEXT("One road out of Ashford, one item"), Network.Dispatch(MakeSnapshot(InfoRegionA, 0.0, 1234), Rules), 1);
	Network.Advance(5.0, Rules);
	TestEqual(TEXT("Not in Brightwater before the caravan"), Network.NumEntries(InfoRegionB), 0);

	Network.Advance(10.0, Rules);
	TArray<FDAHearsayReport> Reports;
	Network.Query(InfoRegionB, 10.0, Rules, Reports);
	if (TestEqual(TEXT("Brightwater has heard"), Reports.Num(), 1))
	{
		TestEqual(TEXT("First telling is exact"), Reports[0].Price, int64(1234));
		TestEqual(TEXT("First-hand"), Reports[0].Hops, 1);
		TestEqual(TEXT("Ten hours old"), Reports[0].AgeHours, 10.0);
		TestTrue(TEXT("Fresh"), Reports[0].Freshness == EDAHearsayFreshness::Fresh);
	}
	TestEqual(TEXT("Not yet in Coldford"), Network.NumEntries(InfoRegionC), 0);
	TestEqual(TEXT("Ashford never hears about itself"), Network.NumEntries(InfoRegionA), 0);

	Network.Advance(17.0, Rules); // 10 + 2 relay + 5 road
	Network.Query(InfoRegionC, 17.0, Rules, Reports);
	if (TestEqual(TEXT("Coldford has heard second-hand"), Reports.Num(), 1))
	{
		TestEqual(TEXT("Two tellings"), Reports[0].Hops, 2);
		TestTrue(TEXT("Retold price within 4%"), FMath::Abs(Reports[0].Price - 1234) <= 1234 * 4 / 100 + 10);
		TestEqual(TEXT("Rounded like speech"), Reports[0].Price % 10, int64(0));
		TestEqual(TEXT("Still dated from Ashford"), Reports[0].SourceRegion, InfoRegionA);
		TestEqual(TEXT("Seventeen hours old"), Reports[0].AgeHours, 17.0);
	}
	TestEqual(TEXT("Nothing left on the road"), Network.NumInTransit(), 0);

	// Same world, same story.
	FDATradeHearsayNetwork Again;
	MakeRoads(Again);
	Again.Dispatch(MakeSnapshot(InfoRegionA, 0.0, 1234), Rules);
	Again.Advance(17.0, Rules);
	TArray<FDAHearsayReport> AgainReports;
	Again.Query(InfoRegionC, 17.0, Rules, AgainReports);
	TestTrue(TEXT("Deterministic"), AgainReports.Num() == 1 && Reports.Num() == 1 && AgainReports[0].Price == Reports[0].Price);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInfoHearsayNewerTest, "DA.Livelihoods.Information.Hearsay.NewerWordWinsOldIsForgotten", DALivelihoodTests::Flags)
bool FDAInfoHearsayNewerTest::RunTest(const FString& Parameters)
{
	using namespace DAInformationTests;
	const FDATradeHearsayRules Rules = MakeHearsayRules();
	FDATradeHearsayNetwork Network;
	MakeRoads(Network);

	Network.Dispatch(MakeSnapshot(InfoRegionA, 0.0, 20), Rules);
	Network.Dispatch(MakeSnapshot(InfoRegionA, 6.0, 30), Rules);
	Network.Advance(20.0, Rules);
	TArray<FDAHearsayReport> Reports;
	Network.Query(InfoRegionB, 20.0, Rules, Reports);
	if (TestEqual(TEXT("One price per item per town"), Reports.Num(), 1))
	{
		TestEqual(TEXT("The newer price"), Reports[0].Price, int64(30));
		TestEqual(TEXT("Dated from hour 6"), Reports[0].AgeHours, 14.0);
	}

	// An older snapshot arriving late does not overwrite newer word.
	Network.Dispatch(MakeSnapshot(InfoRegionA, 1.0, 99), Rules);
	Network.Advance(30.0, Rules);
	Network.Query(InfoRegionB, 30.0, Rules, Reports, InfoIngot);
	TestTrue(TEXT("Late old news ignored"), Reports.Num() == 1 && Reports[0].Price == 30);

	Network.Query(InfoRegionB, 30.0, Rules, Reports, InfoSalt);
	TestEqual(TEXT("Item filter"), Reports.Num(), 0);

	Network.Query(InfoRegionB, 90.0, Rules, Reports);
	TestTrue(TEXT("Stale by hour 90"), Reports.Num() == 1 && Reports[0].Freshness == EDAHearsayFreshness::Stale);

	Network.Advance(200.0, Rules);
	TestEqual(TEXT("Forgotten after ForgetAfterWorldHours"), Network.NumEntries(InfoRegionB), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInfoHearsayTravellerTest, "DA.Livelihoods.Information.Hearsay.PlayersCarryWord", DALivelihoodTests::Flags)
bool FDAInfoHearsayTravellerTest::RunTest(const FString& Parameters)
{
	using namespace DAInformationTests;
	const FDATradeHearsayRules Rules = MakeHearsayRules();
	FDATradeHearsayNetwork Network;
	MakeRoads(Network);

	// No road from Ashford to Coldford: a player walks it and brings word straight there, then it spreads to Brightwater.
	TestEqual(TEXT("Queued"), Network.CarryByTraveller(MakeSnapshot(InfoRegionA, 4.0, 50), InfoRegionC, 9.0, Rules), 1);
	TestEqual(TEXT("Nothing into its own market"), Network.CarryByTraveller(MakeSnapshot(InfoRegionA, 4.0, 50), InfoRegionA, 9.0, Rules), 0);
	Network.Advance(9.0, Rules);
	TArray<FDAHearsayReport> Reports;
	Network.Query(InfoRegionC, 9.0, Rules, Reports);
	TestTrue(TEXT("Coldford heard it first-hand, five hours old"), Reports.Num() == 1 && Reports[0].Hops == 1 && Reports[0].AgeHours == 5.0 && Reports[0].Price == 50);

	Network.Advance(16.0, Rules); // 9 + 2 + 5
	Network.Query(InfoRegionB, 16.0, Rules, Reports);
	TestTrue(TEXT("Passed on to Brightwater"), Reports.Num() == 1 && Reports[0].Hops == 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInfoHearsaySnapshotTest, "DA.Livelihoods.Information.Hearsay.SnapshotReadsTheMarket", DALivelihoodTests::Flags)
bool FDAInfoHearsaySnapshotTest::RunTest(const FString& Parameters)
{
	using namespace DAInformationTests;
	DALivelihoodTests::FPresetCatalog Catalog;
	FDARegionalMarket Market;
	Market.Initialize(InfoRegionA, FDAMarketTuning());

	FDAInventory SellerBags;
	SellerBags.Initialize(8);
	FDACoinPurse SellerPurse(1000);
	FDAInventory BuyerBags;
	BuyerBags.Initialize(8);
	FDACoinPurse BuyerPurse(1000);
	TestTrue(TEXT("Seller has ingots"), SellerBags.AddItem(Catalog, InfoIngot, 5) == EDAInventoryResult::Success);
	TestTrue(TEXT("Seller has salt"), SellerBags.AddItem(Catalog, InfoSalt, 5) == EDAInventoryResult::Success);
	FDAInventoryMarketAccount Seller(FDATraderId::Npc(TEXT("Smith")), SellerBags, SellerPurse, Catalog);
	FDAInventoryMarketAccount Buyer(FDATraderId::Npc(TEXT("Carter")), BuyerBags, BuyerPurse, Catalog);

	FDAMarketOrderRequest Sell;
	Sell.ItemId = InfoIngot;
	Sell.Side = EDAMarketSide::Sell;
	Sell.UnitPrice = 19;
	Sell.Quantity = 2;
	TestTrue(TEXT("Ingots listed"), Market.PlaceOrder(Catalog, Seller, Sell).Result == EDAMarketResult::Success);
	FDAMarketOrderRequest Buy = Sell;
	Buy.Side = EDAMarketSide::Buy;
	Buy.Quantity = 1;
	TestTrue(TEXT("One ingot bought"), Market.PlaceOrder(Catalog, Buyer, Buy).Result == EDAMarketResult::Success);
	FDAMarketOrderRequest SellSalt = Sell;
	SellSalt.ItemId = InfoSalt;
	SellSalt.UnitPrice = 7;
	TestTrue(TEXT("Salt listed"), Market.PlaceOrder(Catalog, Seller, SellSalt).Result == EDAMarketResult::Success);

	const FDAMarketSnapshot Snapshot = FDAMarketSnapshot::Take(Market, 3.0, 10);
	TestEqual(TEXT("Region"), Snapshot.Region, InfoRegionA);
	TestEqual(TEXT("Two items"), Snapshot.Notes.Num(), 2);
	const FDAPriceNote* IngotNote = Snapshot.Notes.FindByPredicate([](const FDAPriceNote& Note) { return Note.ItemId == InfoIngot; });
	const FDAPriceNote* SaltNote = Snapshot.Notes.FindByPredicate([](const FDAPriceNote& Note) { return Note.ItemId == InfoSalt; });
	TestTrue(TEXT("Ingot noted at its last sale"), IngotNote && IngotNote->Price == 19 && IngotNote->Basis == EDAPriceBasis::LastTrade);
	TestTrue(TEXT("Salt noted at its asking price"), SaltNote && SaltNote->Price == 7 && SaltNote->Basis == EDAPriceBasis::Asking);

	const FDAMarketSnapshot One = FDAMarketSnapshot::Take(Market, 3.0, 1, 0);
	const FDAMarketSnapshot Next = FDAMarketSnapshot::Take(Market, 3.0, 1, 1);
	TestTrue(TEXT("Rotation covers different items"), One.Notes.Num() == 1 && Next.Notes.Num() == 1 && One.Notes[0].ItemId != Next.Notes[0].ItemId);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInfoHearsayWordsTest, "DA.Livelihoods.Information.Hearsay.Words", DALivelihoodTests::Flags)
bool FDAInfoHearsayWordsTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Small prices exact"), FDATradeHearsayNetwork::RoundForSpeech(47), int64(47));
	TestEqual(TEXT("Hundreds to fives"), FDATradeHearsayNetwork::RoundForSpeech(143), int64(145));
	TestEqual(TEXT("Thousands to tens"), FDATradeHearsayNetwork::RoundForSpeech(1234), int64(1230));
	TestEqual(TEXT("Tens of thousands to hundreds"), FDATradeHearsayNetwork::RoundForSpeech(12345), int64(12300));
	TestEqual(TEXT("Never below one"), FDATradeHearsayNetwork::RoundForSpeech(0), int64(1));
	TestEqual(TEXT("Pretty region"), FDATradeHearsayNetwork::PrettyRegionName(TEXT("MarketRegion_ColdfordMarches")), FString(TEXT("Coldford Marches")));

	FDAHearsayReport Report;
	Report.Price = 19;
	Report.AgeHours = 48.0;
	Report.Hops = 2;
	const FString Line = FDATradeHearsayNetwork::FormatReport(Report, TEXT("Coldford"), TEXT("Iron Ingot"));
	TestEqual(TEXT("Spoken line"), Line, FString(TEXT("2 days back, Iron Ingot fetched 19 coin at Coldford, or so I was told.")));

	FDATradeHearsayRules Rules;
	FDAHearsayEntry Entry;
	Entry.SourceRegion = TEXT("MarketRegion_A");
	Entry.ItemId = TEXT("Item_X");
	for (int32 Hop = 2; Hop < 6; ++Hop)
	{
		const int64 Retold = FDATradeHearsayNetwork::RetellPrice(1000, Entry, Hop, Rules);
		TestTrue(*FString::Printf(TEXT("Hop %d within blur"), Hop), Retold >= 950 && Retold <= 1050);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInfoHearsaySaveTest, "DA.Livelihoods.Information.Hearsay.SaveRoundTrip", DALivelihoodTests::Flags)
bool FDAInfoHearsaySaveTest::RunTest(const FString& Parameters)
{
	using namespace DAInformationTests;
	const FDATradeHearsayRules Rules = MakeHearsayRules();
	FDATradeHearsayNetwork Network;
	MakeRoads(Network);
	Network.Dispatch(MakeSnapshot(InfoRegionA, 0.0, 1234), Rules);
	Network.Advance(12.0, Rules); // B has it; C's copy is on the road

	FDASaveWriter Writer;
	Network.Write(Writer);
	FDATradeHearsayNetwork Loaded;
	MakeRoads(Loaded);
	FDASaveReader Reader(Writer.GetBuffer());
	FString Error;
	TestTrue(TEXT("Reads back"), Loaded.Read(Reader, Error) && Reader.IsAtEnd());
	TestEqual(TEXT("Board kept"), Loaded.NumEntries(InfoRegionB), 1);
	TestEqual(TEXT("Road kept"), Loaded.NumInTransit(), Network.NumInTransit());
	Loaded.Advance(17.0, Rules);
	TestEqual(TEXT("News on the road still arrives"), Loaded.NumEntries(InfoRegionC), 1);

	TArray<uint8> Broken = Writer.GetBuffer();
	Broken.SetNum(Broken.Num() / 2);
	FDASaveReader BadReader(Broken);
	FDATradeHearsayNetwork Untouched;
	TestFalse(TEXT("Cut-off data refused"), Untouched.Read(BadReader, Error));
	TestEqual(TEXT("Refused read changes nothing"), Untouched.NumEntries(InfoRegionB), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInfoSurveyDrawTest, "DA.Livelihoods.Information.Survey.DrawnFromTheWorld", DALivelihoodTests::Flags)
bool FDAInfoSurveyDrawTest::RunTest(const FString& Parameters)
{
	using namespace DAInformationTests;
	const FDASurveyMapRules Rules;
	const TArray<FDASurveyFeature> Features = MakeSurveyWorld();

	const FDASurveyMap Novice = FDASurveyMapLibrary::DrawSurvey(1, InfoRegionA, FVector2D::ZeroVector, 50000.f, TEXT("the cairn"), Features, 1, 10.0, TEXT("Ada"), Rules);
	const FDASurveyMap Master = FDASurveyMapLibrary::DrawSurvey(2, InfoRegionA, FVector2D::ZeroVector, 50000.f, TEXT("the cairn"), Features, 100, 10.0, TEXT("Bo"), Rules);
	TestEqual(TEXT("A novice marks a few"), Novice.Entries.Num(), Rules.EntriesAtLowSkill);
	TestEqual(TEXT("A master marks more"), Master.Entries.Num(), Rules.EntriesAtTopSkill);
	TestTrue(TEXT("A master draws closer"), Master.Entries[0].ErrorCm < Novice.Entries[0].ErrorCm);
	TestEqual(TEXT("Nearest first: the ford"), Novice.Entries[0].FeatureKey, FName(TEXT("Ford_Old")));

	bool bAnyBurned = false;
	bool bAnyFar = false;
	for (const FDASurveyEntry& Entry : Master.Entries)
	{
		bAnyBurned |= Entry.FeatureKey == FName(TEXT("Rot_Burned"));
		bAnyFar |= Entry.FeatureKey == FName(TEXT("Vein_Far"));
		TestTrue(TEXT("Mark within its error"), FVector2D::Distance(Entry.Location,
			Features.FindByPredicate([&Entry](const FDASurveyFeature& F) { return F.FeatureKey == Entry.FeatureKey; })->Location) <= Entry.ErrorCm + 1.0);
	}
	TestFalse(TEXT("Gone features are not marked"), bAnyBurned);
	TestFalse(TEXT("Out-of-reach features are not marked"), bAnyFar);

	const FDASurveyMap Again = FDASurveyMapLibrary::DrawSurvey(2, InfoRegionA, FVector2D::ZeroVector, 50000.f, TEXT("the cairn"), Features, 100, 10.0, TEXT("Bo"), Rules);
	TestTrue(TEXT("Same map ID, same marks"), Again.Entries.Num() == Master.Entries.Num() && Again.Entries[3].Location == Master.Entries[3].Location);

	TArray<FDASurveyFeature> Changed = Features;
	Changed[0].bActive = false; // Vein_00 worked out
	TestEqual(TEXT("All true when drawn"), FDASurveyMapLibrary::CountStillTrue(Master, Features), Master.Entries.Num());
	TestEqual(TEXT("One mark now wrong"), FDASurveyMapLibrary::CountStillTrue(Master, Changed), Master.Entries.Num() - 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInfoSurveyStaleTest, "DA.Livelihoods.Information.Survey.GoesStale", DALivelihoodTests::Flags)
bool FDAInfoSurveyStaleTest::RunTest(const FString& Parameters)
{
	const FDASurveyMapRules Rules;
	TestEqual(TEXT("New is trustworthy"), FDASurveyMapLibrary::GetReliability(EDASurveyFeatureKind::OreVein, 0.0, Rules), 1.f);
	TestTrue(TEXT("Half at one half-life"), FMath::IsNearlyEqual(FDASurveyMapLibrary::GetReliability(EDASurveyFeatureKind::OreVein, Rules.OreHalfLifeWorldHours, Rules), 0.5f, 0.001f));
	TestTrue(TEXT("Rootrot goes stale faster than a ford"),
		FDASurveyMapLibrary::GetReliability(EDASurveyFeatureKind::RootrotOutbreak, 72.0, Rules) < FDASurveyMapLibrary::GetReliability(EDASurveyFeatureKind::Ford, 72.0, Rules));

	FDASurveyMap Map;
	Map.MapId = 1;
	Map.PlaceName = TEXT("Coldford Ridge");
	Map.SurveyedAtHours = 0.0;
	FDASurveyEntry& Entry = Map.Entries.AddDefaulted_GetRef();
	Entry.Kind = EDASurveyFeatureKind::OreVein;
	Entry.Detail = TEXT("Iron");
	Entry.Location = FVector2D(85000.0, 85000.0);
	TArray<FDASurveyReading> Readings;
	FDASurveyMapLibrary::Read(Map, 1.0, Rules, Readings);
	if (TestEqual(TEXT("One reading"), Readings.Num(), 1))
	{
		TestEqual(TEXT("Spoken mark"), FDASurveyMapLibrary::FormatReading(Readings[0], Map), FString(TEXT("Iron vein about 1.2 km north-east of Coldford Ridge (likely still there)")));
	}
	FDASurveyMapLibrary::Read(Map, 24.0 * 30.0, Rules, Readings);
	TestTrue(TEXT("A month on it is doubtful"), Readings.Num() == 1 && FDASurveyMapLibrary::FormatReading(Readings[0], Map).EndsWith(TEXT("(probably out of date)")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInfoSurveyFollowTest, "DA.Livelihoods.Information.Survey.ContentsFollowTheItem", DALivelihoodTests::Flags)
bool FDAInfoSurveyFollowTest::RunTest(const FString& Parameters)
{
	using namespace DAInformationTests;
	FDASurveyMapRules Rules;
	Rules.LooseHoldWorldHours = 48.f;
	FDASurveyMapLibrary Library;
	const FName Ada(TEXT("Ada"));
	const FName Bo(TEXT("Bo"));
	const FName Cy(TEXT("Cy"));

	FDASurveyMap Map;
	Map.MapId = Library.AllocateMapId();
	Map.PlaceName = TEXT("the cairn");
	TestTrue(TEXT("Ada holds a map"), Library.AddMap(Ada, Map, Rules));
	TestFalse(TEXT("No holder key"), Library.AddMap(NAME_None, Map, Rules));

	// Ada's map leaves her bags and turns up in Bo's, in the same town, in the same pass (a trade, a loot).
	TArray<FDASurveyHolderCount> Counts = {{Ada, InfoRegionA, 0}, {Bo, InfoRegionA, 1}};
	FDASurveyReconcileStats Stats = Library.Reconcile(Counts, 1.0, Rules);
	TestTrue(TEXT("Contents moved to Bo"), Library.NumMaps(Ada) == 0 && Library.NumMaps(Bo) == 1 && Stats.Claimed == 1);

	// Bo sells it on the market (escrow: in nobody's bags); a buyer in another region finds nothing; one in the same region does.
	Counts = {{Bo, InfoRegionA, 0}};
	Library.Reconcile(Counts, 2.0, Rules);
	TestEqual(TEXT("Waiting"), Library.NumLoose(), 1);
	Counts = {{Cy, InfoRegionB, 1}};
	Stats = Library.Reconcile(Counts, 3.0, Rules);
	TestTrue(TEXT("Elsewhere it reads blank"), Library.NumMaps(Cy) == 0 && Stats.Blank == 1 && Library.NumLoose() == 1);
	Counts = {{Ada, InfoRegionA, 1}};
	Library.Reconcile(Counts, 10.0, Rules);
	TestEqual(TEXT("Ada bought it back with its contents"), Library.NumMaps(Ada), 1);

	// Lost and never picked up: gone after the hold time.
	Counts = {{Ada, InfoRegionA, 0}};
	Library.Reconcile(Counts, 20.0, Rules);
	Stats = Library.Reconcile(TArray<FDASurveyHolderCount>(), 100.0, Rules);
	TestTrue(TEXT("Expired"), Stats.Expired == 1 && Library.NumLoose() == 0);

	// A direct hand-over never swaps.
	FDASurveyMap Second;
	Second.MapId = Library.AllocateMapId();
	Library.AddMap(Bo, Second, Rules);
	TestTrue(TEXT("Handed over"), Library.HandOver(Bo, Cy, Second.MapId, Rules) && Library.NumMaps(Cy) == 1 && Library.NumMaps(Bo) == 0);
	TestFalse(TEXT("Can't hand over what you don't hold"), Library.HandOver(Bo, Cy, Second.MapId, Rules));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInfoSurveySaveTest, "DA.Livelihoods.Information.Survey.SaveRoundTrip", DALivelihoodTests::Flags)
bool FDAInfoSurveySaveTest::RunTest(const FString& Parameters)
{
	using namespace DAInformationTests;
	const FDASurveyMapRules Rules;
	FDASurveyMapLibrary Library;
	const FDASurveyMap Map = FDASurveyMapLibrary::DrawSurvey(Library.AllocateMapId(), InfoRegionA, FVector2D::ZeroVector, 50000.f,
		TEXT("the cairn"), MakeSurveyWorld(), 50, 5.0, TEXT("Ada"), Rules);
	const FName Ada(TEXT("Ada"));
	Library.AddMap(Ada, Map, Rules);

	FDASaveWriter PlayerWriter;
	TestTrue(TEXT("Ada's maps written"), Library.WriteHolder(Ada, PlayerWriter));
	FDASaveWriter WorldWriter;
	Library.WriteWorld(WorldWriter);

	FDASurveyMapLibrary Loaded;
	FString Error;
	FDASaveReader WorldReader(WorldWriter.GetBuffer());
	TestTrue(TEXT("World reads back"), Loaded.ReadWorld(WorldReader, Error) && WorldReader.IsAtEnd());
	FDASaveReader PlayerReader(PlayerWriter.GetBuffer());
	TestTrue(TEXT("Player reads back"), Loaded.ReadHolder(Ada, PlayerReader, Error) && PlayerReader.IsAtEnd());
	const TArray<FDASurveyMap>* Held = Loaded.FindMaps(Ada);
	TestTrue(TEXT("Same marks"), Held && Held->Num() == 1 && (*Held)[0].Entries.Num() == Map.Entries.Num() && (*Held)[0].SurveyorName == Map.SurveyorName);
	TestTrue(TEXT("Map IDs never repeat"), Loaded.GetNextMapId() > Map.MapId);

	TArray<uint8> Broken = PlayerWriter.GetBuffer();
	Broken.SetNum(Broken.Num() - 3);
	FDASaveReader BadReader(Broken);
	FDASurveyMapLibrary Untouched;
	TestFalse(TEXT("Cut-off data refused"), Untouched.ReadHolder(Ada, BadReader, Error));
	TestEqual(TEXT("Refused read changes nothing"), Untouched.NumMaps(Ada), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInfoSurveyWiringTest, "DA.Livelihoods.Information.Survey.SheetsAndSkillWired", DALivelihoodTests::Flags)
bool FDAInfoSurveyWiringTest::RunTest(const FString& Parameters)
{
	DALivelihoodTests::FPresetCatalog Catalog;
	TestNotNull(TEXT("Blank sheet item"), Catalog.FindItemDefinition(TEXT("Item_SurveySheet")));
	TestNotNull(TEXT("Survey map item"), Catalog.FindItemDefinition(TEXT("Item_SurveyMap")));
	TestNotNull(TEXT("Sheet recipe"), Catalog.FindRecipeDefinition(TEXT("Recipe_SurveySheet")));
	TestTrue(TEXT("Sheets at the workbench"), FDACraftingRules::GetPresetStation(TEXT("Recipe_SurveySheet")) == DACraftingTags::Station_Workbench.GetTag());

	const TArray<FDASkillSpec> Skills = DASkillPresets::MakeAll();
	const FDASkillSpec* Cartography = Skills.FindByPredicate([](const FDASkillSpec& Spec) { return Spec.SkillId == FName(TEXT("Skill_Cartography")); });
	if (TestNotNull(TEXT("Cartography skill"), Cartography))
	{
		const FName Survey = FDASkillLogic::MakeActivity(TEXT("Survey"), FString(TEXT("Cairn")));
		TestTrue(TEXT("Surveying trains it"), Cartography->Activities.ContainsByPredicate([&Survey](const FDASkillActivity& A) { return A.ActivityKey == Survey; }));
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS

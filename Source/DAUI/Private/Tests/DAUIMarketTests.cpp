// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for the market screen's pure logic: draft checking, overflow-safe cost, paging, bag
// aggregation and coin text. No world, widget or component is needed.
// Run: Window > Test Automation, filter "DA.UI.Market", or
//   UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.UI.Market;Quit" -unattended -nullrhi -nosound
//
// Everything here is qualified with DAUIMarketTests:: (no using-directive) so this file is safe in a unity build.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DAUIFormat.h"
#include "DAUIMarketLogic.h"
#include "Economy/DACoinPurse.h"

namespace DAUIMarketTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	const FName Wood(TEXT("Item_Wood"));

	DAUIMarketLogic::FOrderDraft MakeDraft(EDAMarketSide Side, const TCHAR* Price, const TCHAR* Quantity, FName ItemId = Wood)
	{
		DAUIMarketLogic::FOrderDraft Draft;
		Draft.ItemId = ItemId;
		Draft.Side = Side;
		Draft.PriceText = Price;
		Draft.QuantityText = Quantity;
		return Draft;
	}

	void ExpectProblem(FAutomationTestBase& Test, const TCHAR* What, const DAUIMarketLogic::FDraftCheck& Check, DAUIMarketLogic::EDraftProblem Expected)
	{
		Test.TestEqual(What, static_cast<int32>(Check.Problem), static_cast<int32>(Expected));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIMarketDraftRejectsBadInputTest, "DA.UI.Market.Draft.RejectsBadInput", DAUIMarketTests::TestFlags)
bool FDAUIMarketDraftRejectsBadInputTest::RunTest(const FString& Parameters)
{
	using EDraftProblem = DAUIMarketLogic::EDraftProblem;

	DAUIMarketTests::ExpectProblem(*this, TEXT("No region"),
		DAUIMarketLogic::CheckDraft(DAUIMarketTests::MakeDraft(EDAMarketSide::Buy, TEXT("10"), TEXT("1")), false, 1000, 0), EDraftProblem::NoRegion);
	DAUIMarketTests::ExpectProblem(*this, TEXT("No item"),
		DAUIMarketLogic::CheckDraft(DAUIMarketTests::MakeDraft(EDAMarketSide::Buy, TEXT("10"), TEXT("1"), NAME_None), true, 1000, 0), EDraftProblem::NoItem);
	DAUIMarketTests::ExpectProblem(*this, TEXT("Empty price"),
		DAUIMarketLogic::CheckDraft(DAUIMarketTests::MakeDraft(EDAMarketSide::Buy, TEXT(""), TEXT("1")), true, 1000, 0), EDraftProblem::BadPrice);
	DAUIMarketTests::ExpectProblem(*this, TEXT("Zero price"),
		DAUIMarketLogic::CheckDraft(DAUIMarketTests::MakeDraft(EDAMarketSide::Buy, TEXT("0"), TEXT("1")), true, 1000, 0), EDraftProblem::BadPrice);
	DAUIMarketTests::ExpectProblem(*this, TEXT("Negative price"),
		DAUIMarketLogic::CheckDraft(DAUIMarketTests::MakeDraft(EDAMarketSide::Buy, TEXT("-5"), TEXT("1")), true, 1000, 0), EDraftProblem::BadPrice);
	DAUIMarketTests::ExpectProblem(*this, TEXT("Junk price"),
		DAUIMarketLogic::CheckDraft(DAUIMarketTests::MakeDraft(EDAMarketSide::Buy, TEXT("abc"), TEXT("1")), true, 1000, 0), EDraftProblem::BadPrice);
	DAUIMarketTests::ExpectProblem(*this, TEXT("Price above the hard cap"),
		DAUIMarketLogic::CheckDraft(DAUIMarketTests::MakeDraft(EDAMarketSide::Buy, TEXT("1000000001"), TEXT("1")), true, FDACoinPurse::MaxCoins, 0), EDraftProblem::BadPrice);
	DAUIMarketTests::ExpectProblem(*this, TEXT("Price overflowing int64"),
		DAUIMarketLogic::CheckDraft(DAUIMarketTests::MakeDraft(EDAMarketSide::Buy, TEXT("99999999999999999999"), TEXT("1")), true, 1000, 0), EDraftProblem::BadPrice);
	DAUIMarketTests::ExpectProblem(*this, TEXT("Zero quantity"),
		DAUIMarketLogic::CheckDraft(DAUIMarketTests::MakeDraft(EDAMarketSide::Buy, TEXT("10"), TEXT("0")), true, 1000, 0), EDraftProblem::BadQuantity);
	DAUIMarketTests::ExpectProblem(*this, TEXT("Negative quantity"),
		DAUIMarketLogic::CheckDraft(DAUIMarketTests::MakeDraft(EDAMarketSide::Buy, TEXT("10"), TEXT("-1")), true, 1000, 0), EDraftProblem::BadQuantity);
	DAUIMarketTests::ExpectProblem(*this, TEXT("Fractional quantity"),
		DAUIMarketLogic::CheckDraft(DAUIMarketTests::MakeDraft(EDAMarketSide::Buy, TEXT("10"), TEXT("1.5")), true, 1000, 0), EDraftProblem::BadQuantity);
	DAUIMarketTests::ExpectProblem(*this, TEXT("Quantity above the hard cap"),
		DAUIMarketLogic::CheckDraft(DAUIMarketTests::MakeDraft(EDAMarketSide::Buy, TEXT("1"), TEXT("1000001")), true, FDACoinPurse::MaxCoins, 0), EDraftProblem::BadQuantity);
	DAUIMarketTests::ExpectProblem(*this, TEXT("Quantity past int32"),
		DAUIMarketLogic::CheckDraft(DAUIMarketTests::MakeDraft(EDAMarketSide::Buy, TEXT("1"), TEXT("4294967297")), true, FDACoinPurse::MaxCoins, 0), EDraftProblem::BadQuantity);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIMarketDraftAffordabilityTest, "DA.UI.Market.Draft.ChecksCoinsAndHeldItems", DAUIMarketTests::TestFlags)
bool FDAUIMarketDraftAffordabilityTest::RunTest(const FString& Parameters)
{
	using EDraftProblem = DAUIMarketLogic::EDraftProblem;

	// Buy: 10 x 5 = 50 coin must be on hand.
	DAUIMarketTests::ExpectProblem(*this, TEXT("Cannot afford"),
		DAUIMarketLogic::CheckDraft(DAUIMarketTests::MakeDraft(EDAMarketSide::Buy, TEXT("10"), TEXT("5")), true, 49, 0), EDraftProblem::CannotAfford);
	const DAUIMarketLogic::FDraftCheck Buy = DAUIMarketLogic::CheckDraft(DAUIMarketTests::MakeDraft(EDAMarketSide::Buy, TEXT("10"), TEXT("5")), true, 50, 0);
	DAUIMarketTests::ExpectProblem(*this, TEXT("Exactly affordable"), Buy, EDraftProblem::None);
	TestEqual(TEXT("Buy unit price"), Buy.UnitPrice, static_cast<int64>(10));
	TestEqual(TEXT("Buy quantity"), Buy.Quantity, 5);
	TestEqual(TEXT("Buy total"), Buy.Total, static_cast<int64>(50));
	TestTrue(TEXT("Buy is valid"), Buy.IsValid());

	// Holding items does not help a buyer, and coin does not help a seller.
	DAUIMarketTests::ExpectProblem(*this, TEXT("Seller without items"),
		DAUIMarketLogic::CheckDraft(DAUIMarketTests::MakeDraft(EDAMarketSide::Sell, TEXT("10"), TEXT("5")), true, FDACoinPurse::MaxCoins, 4), EDraftProblem::NotEnoughItems);
	const DAUIMarketLogic::FDraftCheck Sell = DAUIMarketLogic::CheckDraft(DAUIMarketTests::MakeDraft(EDAMarketSide::Sell, TEXT("10"), TEXT("5")), true, 0, 5);
	DAUIMarketTests::ExpectProblem(*this, TEXT("Seller with exactly enough"), Sell, EDraftProblem::None);
	TestEqual(TEXT("Sell total"), Sell.Total, static_cast<int64>(50));

	// Typed in shillings and pence: 1 shilling 2 pence = 14 pence each.
	const DAUIMarketLogic::FDraftCheck Typed = DAUIMarketLogic::CheckDraft(DAUIMarketTests::MakeDraft(EDAMarketSide::Buy, TEXT("1s 2d"), TEXT("2")), true, 100, 0);
	DAUIMarketTests::ExpectProblem(*this, TEXT("Coin text parses"), Typed, EDraftProblem::None);
	TestEqual(TEXT("Typed unit price"), Typed.UnitPrice, static_cast<int64>(14));
	TestEqual(TEXT("Typed total"), Typed.Total, static_cast<int64>(28));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIMarketCostMathTest, "DA.UI.Market.Cost.OverflowSafe", DAUIMarketTests::TestFlags)
bool FDAUIMarketCostMathTest::RunTest(const FString& Parameters)
{
	int64 Out = 123;
	TestTrue(TEXT("Zero times anything"), DAUIMarketLogic::MultiplyChecked(0, MAX_int64, Out));
	TestEqual(TEXT("Zero product"), Out, static_cast<int64>(0));

	TestTrue(TEXT("Small product"), DAUIMarketLogic::MultiplyChecked(1000000000LL, 1000000LL, Out));
	TestEqual(TEXT("Product value"), Out, static_cast<int64>(1000000000000000LL));

	TestTrue(TEXT("Largest times one"), DAUIMarketLogic::MultiplyChecked(MAX_int64, 1, Out));
	TestEqual(TEXT("Largest value"), Out, MAX_int64);

	TestFalse(TEXT("Largest times two overflows"), DAUIMarketLogic::MultiplyChecked(MAX_int64, 2, Out));
	TestEqual(TEXT("Overflow leaves zero"), Out, static_cast<int64>(0));
	TestFalse(TEXT("Negative input"), DAUIMarketLogic::MultiplyChecked(-1, 5, Out));
	TestFalse(TEXT("Other negative input"), DAUIMarketLogic::MultiplyChecked(5, -1, Out));

	// A total that fits in int64 but passes the purse cap is still refused.
	const DAUIMarketLogic::FDraftCheck TooBig = DAUIMarketLogic::CheckDraft(
		DAUIMarketTests::MakeDraft(EDAMarketSide::Sell, TEXT("1000000000"), TEXT("1000000")), true, 0, 1000000);
	DAUIMarketTests::ExpectProblem(*this, TEXT("At the cap is fine"), TooBig, DAUIMarketLogic::EDraftProblem::None);
	TestEqual(TEXT("Cap total"), TooBig.Total, FDACoinPurse::MaxCoins);

	int64 Parsed = 0;
	TestTrue(TEXT("Whole number"), DAUIMarketLogic::ParseWholeNumber(TEXT(" 42 "), Parsed));
	TestEqual(TEXT("Whole number value"), Parsed, static_cast<int64>(42));
	TestFalse(TEXT("Sign rejected"), DAUIMarketLogic::ParseWholeNumber(TEXT("+4"), Parsed));
	TestFalse(TEXT("Too many digits"), DAUIMarketLogic::ParseWholeNumber(TEXT("1234567890123456789"), Parsed));
	TestFalse(TEXT("Empty"), DAUIMarketLogic::ParseWholeNumber(TEXT(""), Parsed));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIMarketPagingTest, "DA.UI.Market.Paging.Offsets", DAUIMarketTests::TestFlags)
bool FDAUIMarketPagingTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Next from start"), DAUIMarketLogic::NextOffset(0, 25), 25);
	TestEqual(TEXT("Next from second page"), DAUIMarketLogic::NextOffset(25, 25), 50);
	TestEqual(TEXT("Next never overflows"), DAUIMarketLogic::NextOffset(MAX_int32, 25), MAX_int32);
	TestEqual(TEXT("Previous"), DAUIMarketLogic::PrevOffset(50, 25), 25);
	TestEqual(TEXT("Previous clamps at zero"), DAUIMarketLogic::PrevOffset(10, 25), 0);
	TestEqual(TEXT("Previous with unknown page size still moves"), DAUIMarketLogic::PrevOffset(5, 0), 4);

	TestTrue(TEXT("Full page may have a next"), DAUIMarketLogic::HasNextPage(25, 25));
	TestFalse(TEXT("Short page is the last"), DAUIMarketLogic::HasNextPage(24, 25));
	TestFalse(TEXT("Unknown page size has no next"), DAUIMarketLogic::HasNextPage(0, 0));
	TestFalse(TEXT("First page has no previous"), DAUIMarketLogic::HasPrevPage(0));
	TestTrue(TEXT("Later page has a previous"), DAUIMarketLogic::HasPrevPage(25));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIMarketAggregateHeldTest, "DA.UI.Market.Bags.AggregatesStacks", DAUIMarketTests::TestFlags)
bool FDAUIMarketAggregateHeldTest::RunTest(const FString& Parameters)
{
	const FName Ore(TEXT("Item_IronOre"));
	TArray<FDAInventorySlot> Slots;
	Slots.Add(FDAInventorySlot(DAUIMarketTests::Wood, 10));
	Slots.Add(FDAInventorySlot());
	Slots.Add(FDAInventorySlot(Ore, 3));
	Slots.Add(FDAInventorySlot(DAUIMarketTests::Wood, 5));
	Slots.Add(FDAInventorySlot(DAUIMarketTests::Wood, 1, 30)); // Worn: the market does not take it.

	const TArray<FDAInventorySlot> Held = DAUIMarketLogic::AggregateHeld(Slots);
	TestEqual(TEXT("Two kinds"), Held.Num(), 2);
	if (Held.Num() == 2)
	{
		TestEqual(TEXT("First kind keeps its place"), Held[0].ItemId, DAUIMarketTests::Wood);
		TestEqual(TEXT("Stacks merge"), Held[0].Count, 15);
		TestEqual(TEXT("Second kind"), Held[1].ItemId, Ore);
		TestEqual(TEXT("Second count"), Held[1].Count, 3);
	}
	const TArray<FDAInventorySlot> WithWorn = DAUIMarketLogic::AggregateHeld(Slots, true);
	TestEqual(TEXT("Worn goods get an entry of their own"), WithWorn.Num(), 3);
	TestTrue(TEXT("and keep their wear"), WithWorn.Num() == 3 && WithWorn[0].Count == 15 && WithWorn[2] == FDAInventorySlot(DAUIMarketTests::Wood, 1, 30));
	FDAInventorySlot Marked(DAUIMarketTests::Wood, 1);
	Marked.Provenance.InstanceId = FGuid(1, 2, 3, 4);
	Slots.Insert(Marked, 0);
	Marked.Provenance.InstanceId = FGuid(5, 6, 7, 8);
	Slots.Add(Marked);
	const TArray<FDAInventorySlot> WithMarks = DAUIMarketLogic::AggregateHeld(Slots, true);
	TestTrue(TEXT("Every marked copy gets an entry of its own"), WithMarks.Num() == 5 && WithMarks[0].Count == 1 && WithMarks[1].Count == 15 && WithMarks[4] == Marked);
	TestTrue(TEXT("No slots, no rows"), DAUIMarketLogic::AggregateHeld(TArray<FDAInventorySlot>()).IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIMarketTextTest, "DA.UI.Market.Text.CoinsAndClaims", DAUIMarketTests::TestFlags)
bool FDAUIMarketTextTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Zero coin"), DAUIFormat::Coins(0).ToString(), FString(TEXT("0d")));
	TestEqual(TEXT("Pence only"), DAUIFormat::Coins(5).ToString(), FString(TEXT("5d")));
	TestEqual(TEXT("Shillings and pence"), DAUIFormat::Coins(14).ToString(), FString(TEXT("1s 2d")));
	TestEqual(TEXT("Whole shillings"), DAUIFormat::Coins(24).ToString(), FString(TEXT("2s")));

	int64 Pence = 0;
	TestTrue(TEXT("Lone number is pence"), DAUIFormat::ParseCoins(TEXT("250"), Pence));
	TestEqual(TEXT("Lone number value"), Pence, static_cast<int64>(250));
	TestTrue(TEXT("Parts"), DAUIFormat::ParseCoins(TEXT("1l 2s 3d"), Pence));
	TestEqual(TEXT("Parts value"), Pence, static_cast<int64>(240 + 24 + 3));
	TestFalse(TEXT("Mixed bare number and unit"), DAUIFormat::ParseCoins(TEXT("1s 5"), Pence));
	TestFalse(TEXT("Junk"), DAUIFormat::ParseCoins(TEXT("lots"), Pence));
	TestFalse(TEXT("Empty"), DAUIFormat::ParseCoins(TEXT(""), Pence));

	const auto NameOf = [](const FDAMarketClaimItem& Item) { return FText::FromName(Item.ItemId); };

	FDAMarketClaims Claims;
	TestTrue(TEXT("Empty claims have no text"), DAUIMarketLogic::ClaimsSummary(Claims, NameOf).IsEmpty());
	Claims.AddCoins(14);
	Claims.AddItem(DAUIMarketTests::Wood, 2);
	const FString Text = DAUIMarketLogic::ClaimsSummary(Claims, NameOf).ToString();
	TestTrue(TEXT("Claims name the coin"), Text.Contains(TEXT("1s 2d")));
	TestTrue(TEXT("Claims name the items"), Text.Contains(TEXT("2 x Item_Wood")));

	FDAMarketCollectResult Nothing;
	TestEqual(TEXT("Nothing collected"), DAUIMarketLogic::CollectedSummary(Nothing, NameOf).ToString(), FString(TEXT("Nothing collected.")));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS

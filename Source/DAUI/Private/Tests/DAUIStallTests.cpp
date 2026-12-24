// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// The market stall screen's sums and words. Run: Automation RunTests DA.UI.Stalls

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DAUIStallLogic.h"

namespace DAUIStallTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIStallQuoteTest, "DA.UI.Stalls.Quote", DAUIStallTests::TestFlags)

bool FDAUIStallQuoteTest::RunTest(const FString& Parameters)
{
	FDAStallOwnerView Terms;
	Terms.ListingFeeBasisPoints = 100;
	Terms.MinListingFee = 5;
	Terms.SalesTaxBasisPoints = 500;
	DAUIStallLogic::FQuote Quote = DAUIStallLogic::QuoteSale(Terms, 1000, 3);
	TestEqual(TEXT("Fee"), Quote.Fee, 30LL);
	TestEqual(TEXT("Tax"), Quote.Tax, 150LL);
	TestEqual(TEXT("Takings"), Quote.Takings, 2850LL);
	Quote = DAUIStallLogic::QuoteSale(Terms, 10, 1);
	TestEqual(TEXT("Smallest fee"), Quote.Fee, 5LL);
	Quote = DAUIStallLogic::QuoteSale(Terms, MAX_int64, 2);
	TestEqual(TEXT("Too large to work out"), Quote.Value, 0LL);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIStallTypingTest, "DA.UI.Stalls.Typing", DAUIStallTests::TestFlags)

bool FDAUIStallTypingTest::RunTest(const FString& Parameters)
{
	int64 Coins = 0;
	int32 Count = 0;
	FText Problem;
	TestTrue(TEXT("A good sale"), DAUIStallLogic::ParseSale(TEXT("1s 2d"), TEXT("4"), 4, Coins, Count, Problem));
	TestTrue(TEXT("Read right"), Coins == 14 && Count == 4 && Problem.IsEmpty());
	TestFalse(TEXT("No price"), DAUIStallLogic::ParseSale(TEXT(""), TEXT("1"), 4, Coins, Count, Problem));
	TestFalse(TEXT("Says why"), Problem.IsEmpty());
	TestFalse(TEXT("Free"), DAUIStallLogic::ParseSale(TEXT("0"), TEXT("1"), 4, Coins, Count, Problem));
	TestFalse(TEXT("More than held"), DAUIStallLogic::ParseSale(TEXT("5"), TEXT("5"), 4, Coins, Count, Problem));
	TestFalse(TEXT("Not a number"), DAUIStallLogic::ParseSale(TEXT("5"), TEXT("some"), 4, Coins, Count, Problem));

	FDAStallRow Row;
	Row.Quantity = 3;
	Row.UnitPrice = 100;
	TestTrue(TEXT("A good purchase"), DAUIStallLogic::ParsePurchase(TEXT("2"), Row, 200, Count, Coins, Problem));
	TestTrue(TEXT("Costs"), Coins == 200 && Count == 2);
	TestFalse(TEXT("Too dear"), DAUIStallLogic::ParsePurchase(TEXT("3"), Row, 200, Count, Coins, Problem));
	TestFalse(TEXT("Not that many"), DAUIStallLogic::ParsePurchase(TEXT("4"), Row, 1000, Count, Coins, Problem));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIStallWordsTest, "DA.UI.Stalls.Words", DAUIStallTests::TestFlags)

bool FDAUIStallWordsTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("Ok needs no words"), DAUIStallLogic::ResultText(EDAStallResult::Ok).IsEmpty());
	for (int32 Index = 1; Index <= static_cast<int32>(EDAStallResult::TooFrequent); ++Index)
	{
		TestFalse(FString::Printf(TEXT("Refusal %d has words"), Index), DAUIStallLogic::ResultText(static_cast<EDAStallResult>(Index)).IsEmpty());
	}
	const FText Shield = FText::FromString(TEXT("Iron Shield"));
	TestEqual(TEXT("Buyers see what is left"), DAUIStallLogic::NameWithWear(Shield, 140, 180).ToString(), FString(TEXT("Iron Shield, durability 40 / 180")));
	TestEqual(TEXT("Broken is 0"), DAUIStallLogic::NameWithWear(Shield, 500, 180).ToString(), FString(TEXT("Iron Shield, durability 0 / 180")));
	TestEqual(TEXT("Things that never wear have only a name"), DAUIStallLogic::NameWithWear(Shield, 0, 0).ToString(), FString(TEXT("Iron Shield")));

	FDAStallPage Page;
	TestTrue(TEXT("Empty page"), DAUIStallLogic::PageText(Page).IsEmpty());
	Page.Rows.SetNum(2);
	Page.Query.Offset = 12;
	Page.Total = 14;
	TestEqual(TEXT("Page"), DAUIStallLogic::PageText(Page).ToString(), FString(TEXT("13-14 of 14")));
	return true;
}

#endif

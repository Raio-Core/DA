// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUIStallLogic.h"
#include "DAUIFormat.h"
#include "DAUIMarketLogic.h"
#include "Items/DADurability.h"
#include "Market/DARegionalMarket.h"

#define LOCTEXT_NAMESPACE "DAUIStallLogic"

FText DAUIStallLogic::ResultText(EDAStallResult Result)
{
	switch (Result)
	{
	case EDAStallResult::Ok: return FText::GetEmpty();
	case EDAStallResult::Closed: return LOCTEXT("Closed", "The market is closed just now.");
	case EDAStallResult::NotAtStall: return LOCTEXT("NotAtStall", "Stand at a market stall in a town to trade.");
	case EDAStallResult::UnknownItem: return LOCTEXT("UnknownItem", "No such thing can be sold.");
	case EDAStallResult::NotCrafted: return LOCTEXT("NotCrafted", "Stalls only take crafted goods.");
	case EDAStallResult::PerishableRefused: return LOCTEXT("PerishableRefused", "Stalls don't take goods that go off.");
	case EDAStallResult::TooWorn: return LOCTEXT("TooWorn", "That is too worn to sell here. Have it repaired first.");
	case EDAStallResult::BadPrice: return LOCTEXT("BadPrice", "That price is not allowed.");
	case EDAStallResult::BadQuantity: return LOCTEXT("BadQuantity", "That number is not allowed.");
	case EDAStallResult::NotEnoughItems: return LOCTEXT("NotEnoughItems", "You don't have that many.");
	case EDAStallResult::CannotAfford: return LOCTEXT("CannotAfford", "You can't afford that.");
	case EDAStallResult::TooManyListings: return LOCTEXT("TooManyListings", "You have as many listings as you are allowed. Take one down first.");
	case EDAStallResult::NoStallFree: return LOCTEXT("NoStallFree", "Every stall in this town is taken. Try another town, or come back later.");
	case EDAStallResult::UnknownListing: return LOCTEXT("UnknownListing", "That is no longer for sale.");
	case EDAStallResult::NotThatMany: return LOCTEXT("NotThatMany", "There are not that many left.");
	case EDAStallResult::OwnListing: return LOCTEXT("OwnListing", "Those are your own goods.");
	case EDAStallResult::NotYours: return LOCTEXT("NotYours", "Those goods are not yours.");
	case EDAStallResult::WrongTown: return LOCTEXT("WrongTown", "Those goods are in another town. Go there to buy them.");
	case EDAStallResult::NoRoom: return LOCTEXT("NoRoom", "Your bags have no room.");
	case EDAStallResult::NothingToCollect: return LOCTEXT("NothingToCollect", "Nothing waits for you here.");
	case EDAStallResult::TooFrequent: return LOCTEXT("TooFrequent", "One thing at a time. Try again.");
	default: return LOCTEXT("Refused", "That could not be done.");
	}
}

FText DAUIStallLogic::ReceiptText(const FDAStallReceipt& Receipt, const FText& ItemName)
{
	if (Receipt.Result != EDAStallResult::Ok)
	{
		return ResultText(Receipt.Result);
	}
	const FText Count = FText::AsNumber(Receipt.Quantity);
	const FText Coins = DAUIFormat::Coins(Receipt.Coins);
	switch (Receipt.Action)
	{
	case EDAStallAction::Post:
		return FText::Format(LOCTEXT("Posted", "Put up {0} x {1}. Listing fee: {2}."), Count, ItemName, Coins);
	case EDAStallAction::Buy:
		return FText::Format(LOCTEXT("Bought", "Bought {0} x {1} for {2}."), Count, ItemName, Coins);
	case EDAStallAction::Cancel:
		return FText::Format(LOCTEXT("Cancelled", "Took down {0} x {1}. They wait in the town they were in."), Count, ItemName);
	case EDAStallAction::Collect:
		return Receipt.bSomethingLeft
			? FText::Format(LOCTEXT("CollectedSome", "Collected {0} and {1} goods. The rest did not fit and still waits."), Coins, Count)
			: FText::Format(LOCTEXT("Collected", "Collected {0} and {1} goods."), Coins, Count);
	default:
		return FText::GetEmpty();
	}
}

FText DAUIStallLogic::NameWithWear(const FText& Name, int32 Wear, int32 MaxDurability)
{
	return MaxDurability > 0
		? FText::Format(LOCTEXT("NameWithWear", "{0}, durability {1} / {2}"), Name,
			FText::AsNumber(FDADurabilityRules::Remaining(Wear, MaxDurability)), FText::AsNumber(MaxDurability))
		: Name;
}

FText DAUIStallLogic::CategoryText(EDAStallCategory Category)
{
	switch (Category)
	{
	case EDAStallCategory::All: return LOCTEXT("CategoryAll", "All goods");
	case EDAStallCategory::Weapons: return LOCTEXT("CategoryWeapons", "Weapons");
	case EDAStallCategory::Armour: return LOCTEXT("CategoryArmour", "Armour");
	case EDAStallCategory::Tools: return LOCTEXT("CategoryTools", "Tools");
	case EDAStallCategory::Food: return LOCTEXT("CategoryFood", "Food");
	case EDAStallCategory::Remedies: return LOCTEXT("CategoryRemedies", "Remedies");
	case EDAStallCategory::Materials: return LOCTEXT("CategoryMaterials", "Materials");
	default: return LOCTEXT("CategoryOther", "Other goods");
	}
}

FText DAUIStallLogic::SortText(EDAStallSort Sort)
{
	switch (Sort)
	{
	case EDAStallSort::Dearest: return LOCTEXT("SortDearest", "Dearest first");
	case EDAStallSort::Newest: return LOCTEXT("SortNewest", "Newest first");
	case EDAStallSort::EndingSoon: return LOCTEXT("SortEnding", "Ending soon");
	default: return LOCTEXT("SortCheapest", "Cheapest first");
	}
}

DAUIStallLogic::FQuote DAUIStallLogic::QuoteSale(const FDAStallOwnerView& Terms, int64 UnitPrice, int32 Quantity)
{
	FQuote Quote;
	if (UnitPrice <= 0 || Quantity <= 0 || !DAUIMarketLogic::MultiplyChecked(UnitPrice, Quantity, Quote.Value) || Quote.Value > MAX_int64 / 10000)
	{
		return FQuote();
	}
	Quote.Fee = FDAStallRules::ListingFee(Quote.Value, Terms.ListingFeeBasisPoints, Terms.MinListingFee);
	Quote.Tax = FDARegionalMarket::BasisPointsOf(Quote.Value, Terms.SalesTaxBasisPoints);
	Quote.Takings = Quote.Value - Quote.Tax;
	return Quote;
}

bool DAUIStallLogic::ParseSale(const FString& PriceText, const FString& QuantityText, int32 Held, int64& OutUnitPrice, int32& OutQuantity, FText& OutProblem)
{
	OutUnitPrice = 0;
	OutQuantity = 0;
	OutProblem = FText::GetEmpty();
	int64 Count = 0;
	if (!DAUIFormat::ParseCoins(FText::FromString(PriceText), OutUnitPrice) || OutUnitPrice <= 0)
	{
		OutUnitPrice = 0;
		OutProblem = LOCTEXT("TypePrice", "Type a price for one, such as 250 or 1l 5s 2d.");
		return false;
	}
	if (!DAUIMarketLogic::ParseWholeNumber(QuantityText, Count) || Count <= 0)
	{
		OutProblem = LOCTEXT("TypeQuantity", "Type how many.");
		return false;
	}
	if (Count > Held)
	{
		OutProblem = ResultText(EDAStallResult::NotEnoughItems);
		return false;
	}
	OutQuantity = static_cast<int32>(Count);
	return true;
}

bool DAUIStallLogic::ParsePurchase(const FString& QuantityText, const FDAStallRow& Row, int64 Coins, int32& OutQuantity, int64& OutPrice, FText& OutProblem)
{
	OutQuantity = 0;
	OutPrice = 0;
	OutProblem = FText::GetEmpty();
	int64 Count = 0;
	if (!DAUIMarketLogic::ParseWholeNumber(QuantityText, Count) || Count <= 0)
	{
		OutProblem = LOCTEXT("TypeQuantity", "Type how many.");
		return false;
	}
	if (Count > Row.Quantity)
	{
		OutProblem = ResultText(EDAStallResult::NotThatMany);
		return false;
	}
	if (!DAUIMarketLogic::MultiplyChecked(Row.UnitPrice, Count, OutPrice) || OutPrice > Coins)
	{
		OutProblem = ResultText(EDAStallResult::CannotAfford);
		return false;
	}
	OutQuantity = static_cast<int32>(Count);
	return true;
}

FText DAUIStallLogic::PageText(const FDAStallPage& Page)
{
	return Page.Rows.IsEmpty()
		? FText::GetEmpty()
		: FText::Format(LOCTEXT("PageRange", "{0}-{1} of {2}"), FText::AsNumber(Page.Query.Offset + 1),
			FText::AsNumber(Page.Query.Offset + Page.Rows.Num()), FText::AsNumber(Page.Total));
}

#undef LOCTEXT_NAMESPACE

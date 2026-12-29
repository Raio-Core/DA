// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUIShopLogic.h"
#include "DAUIFormat.h"

#define LOCTEXT_NAMESPACE "DAUIShopLogic"

namespace DAUIShopLogic
{
	FText Result(EDAShopResult Result)
	{
		switch (Result)
		{
		case EDAShopResult::Ok:               return LOCTEXT("SOk", "Done.");
		case EDAShopResult::Disabled:         return LOCTEXT("SDisabled", "No one trades here.");
		case EDAShopResult::UnknownNpc:       return LOCTEXT("SUnknown", "They are not here.");
		case EDAShopResult::NotAlive:         return LOCTEXT("SDead", "They are dead.");
		case EDAShopResult::NotAShop:         return LOCTEXT("SNotShop", "They keep no shop.");
		case EDAShopResult::Closed:           return LOCTEXT("SClosed", "The shop is shut. Come back in working hours.");
		case EDAShopResult::Refused:          return LOCTEXT("SRefused", "They remember what you did, and will not deal with you.");
		case EDAShopResult::OutOfRange:       return LOCTEXT("SRange", "You are too far away.");
		case EDAShopResult::NotTraded:        return LOCTEXT("SNotTraded", "They do not deal in that.");
		case EDAShopResult::NotEnoughStock:   return LOCTEXT("SStock", "They do not have that many to spare.");
		case EDAShopResult::NotWanted:        return LOCTEXT("SNotWanted", "They do not want that.");
		case EDAShopResult::CannotAfford:     return LOCTEXT("SAfford", "You cannot afford it.");
		case EDAShopResult::ShopCannotAfford: return LOCTEXT("SShopAfford", "They cannot afford to buy that from you.");
		case EDAShopResult::NoRoom:           return LOCTEXT("SNoRoom", "You have no room for it.");
		case EDAShopResult::MissingItems:     return LOCTEXT("SMissing", "You do not have that to sell.");
		case EDAShopResult::ShopNoRoom:       return LOCTEXT("SShopRoom", "They have no room for it.");
		case EDAShopResult::BadCount:         return LOCTEXT("SCount", "That is not a number they will deal in.");
		case EDAShopResult::PriceChanged:     return LOCTEXT("SPrice", "The price has changed. Look again before you trade.");
		case EDAShopResult::TooFrequent:      return LOCTEXT("SFrequent", "Slow down a moment.");
		case EDAShopResult::HaggleLost:       return LOCTEXT("SHaggleLost", "They will not budge, and have heard enough of it for now.");
		case EDAShopResult::HaggleTooSoon:    return LOCTEXT("SHaggleSoon", "They will not talk price with you again yet.");
		case EDAShopResult::NotWelcome:       return LOCTEXT("SNotWelcome", "Your name is mud with their people. They will not deal with you.");
		}
		return FText::GetEmpty();
	}

	FText Clock(float Hour)
	{
		const int32 Minutes = FMath::RoundToInt(FMath::Fmod(FMath::Max(0.f, Hour), 24.f) * 60.f) % (24 * 60);
		return FText::FromString(FString::Printf(TEXT("%02d:%02d"), Minutes / 60, Minutes % 60));
	}

	FText Hours(const FDAShopView& View)
	{
		if (FMath::IsNearlyEqual(View.OpenHour, View.CloseHour))
		{
			return LOCTEXT("AlwaysOpen", "Open day and night");
		}
		if (!View.bOpen)
		{
			return FText::Format(LOCTEXT("Shut", "Shut. Opens at {0}"), Clock(View.OpenHour));
		}
		return FText::Format(LOCTEXT("OpenHours", "Open {0} to {1}"), Clock(View.OpenHour), Clock(View.CloseHour));
	}

	FText ForSale(const FDAShopEntry& Entry)
	{
		if (Entry.ForSale <= 0 || Entry.SellPrice <= 0)
		{
			return FText::GetEmpty();
		}
		return FText::Format(LOCTEXT("ForSale", "{0} for sale, {1} each"), Entry.ForSale, DAUIFormat::Coins(Entry.SellPrice));
	}

	FText Wanted(const FDAShopEntry& Entry)
	{
		if (Entry.Wanted <= 0 || Entry.BuyPrice <= 0)
		{
			return FText::GetEmpty();
		}
		return FText::Format(LOCTEXT("Wanted", "Wants {0}, pays {1} each (you have {2})"), Entry.Wanted, DAUIFormat::Coins(Entry.BuyPrice), Entry.PlayerHas);
	}

	bool CanBuy(const FDAShopView& View, const FDAShopEntry& Entry)
	{
		return View.bOpen && Entry.ForSale > 0 && Entry.SellPrice > 0;
	}

	bool CanSell(const FDAShopView& View, const FDAShopEntry& Entry)
	{
		return View.bOpen && Entry.Wanted > 0 && Entry.BuyPrice > 0 && Entry.PlayerHas > 0 && View.ShopCoins >= Entry.BuyPrice;
	}

	bool CanTradeCopy(const FDAShopView& View, const FDAShopCopy& Copy, bool bBuying)
	{
		return View.bOpen && Copy.Price > 0 && (bBuying || View.ShopCoins >= Copy.Price);
	}
}

FText DAUIShopLogic::Intel(const FDAShopEntry& Entry)
{
	const FDAShopIntel& I = Entry.Intel;
	if (I.Depth <= 0 || I.ReferencePrice <= 0)
	{
		return FText::GetEmpty();
	}
	FText Out = FText::Format(I.bFromMarket ? LOCTEXT("IntelRefMarket", "Worth {0} here, by the market") : LOCTEXT("IntelRefBase", "Worth {0} here, by their own reckoning"),
		DAUIFormat::Coins(I.ReferencePrice));
	if (I.Depth >= 2 && Entry.ForSale > 0)
	{
		Out = I.UnitsBeforeDearer > 0
			? FText::Format(LOCTEXT("IntelDearer", "{0}. Dearer after {1} more"), Out, FText::AsNumber(I.UnitsBeforeDearer))
			: FText::Format(LOCTEXT("IntelDearerNow", "{0}. Getting dearer"), Out);
	}
	if (I.Depth >= 2 && I.OfferStepDown > 0)
	{
		Out = FText::Format(LOCTEXT("IntelOffer", "{0}. Offer drops {1} a unit"), Out, DAUIFormat::Coins(I.OfferStepDown));
	}
	if (I.Depth >= 3 && !I.BestRegion.IsNone())
	{
		Out = I.BestBidElsewhere > 0
			? FText::Format(LOCTEXT("IntelElsewhereBid", "{0}. Fetches {1} in {2}"), Out, DAUIFormat::Coins(I.BestBidElsewhere), FText::FromName(I.BestRegion))
			: FText::Format(LOCTEXT("IntelElsewhereAsk", "{0}. Sold for {1} in {2}"), Out, DAUIFormat::Coins(I.BestAskElsewhere), FText::FromName(I.BestRegion));
	}
	return FText::Format(LOCTEXT("IntelEnd", "{0}."), Out);
}

#undef LOCTEXT_NAMESPACE

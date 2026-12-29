// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUIMarketLogic.h"

#include "DAUIFormat.h"
#include "Economy/DACoinPurse.h"
#include "Market/DARegionalMarket.h"

#define LOCTEXT_NAMESPACE "DAUIMarketLogic"

namespace DAUIMarketLogic
{
	bool MultiplyChecked(int64 A, int64 B, int64& Out)
	{
		Out = 0;
		if (A < 0 || B < 0)
		{
			return false;
		}
		if (A != 0 && B > MAX_int64 / A)
		{
			return false;
		}
		Out = A * B;
		return true;
	}

	bool ParseWholeNumber(const FString& Text, int64& Out)
	{
		Out = 0;
		const FString Trimmed = Text.TrimStartAndEnd();
		if (Trimmed.IsEmpty() || Trimmed.Len() > 18)
		{
			return false;
		}
		int64 Value = 0;
		for (int32 i = 0; i < Trimmed.Len(); ++i)
		{
			if (!FChar::IsDigit(Trimmed[i]))
			{
				return false;
			}
			Value = Value * 10 + (Trimmed[i] - TEXT('0'));
		}
		Out = Value;
		return true;
	}

	FDraftCheck CheckDraft(const FOrderDraft& Draft, bool bHasRegion, int64 Coins, int32 HeldCount)
	{
		FDraftCheck Check;
		if (!bHasRegion)
		{
			Check.Problem = EDraftProblem::NoRegion;
			return Check;
		}
		if (Draft.ItemId.IsNone())
		{
			Check.Problem = EDraftProblem::NoItem;
			return Check;
		}

		int64 Price = 0;
		if (!DAUIFormat::ParseCoins(Draft.PriceText, Price) || Price <= 0)
		{
			Check.Problem = EDraftProblem::BadPrice;
			return Check;
		}
		if (Price > FDARegionalMarket::HardMaxUnitPrice || Price > FDACoinPurse::MaxCoins)
		{
			Check.Problem = EDraftProblem::BadPrice;
			return Check;
		}

		int64 Quantity = 0;
		if (!ParseWholeNumber(Draft.QuantityText, Quantity) || Quantity <= 0 || Quantity > FDARegionalMarket::HardMaxQuantity)
		{
			Check.Problem = EDraftProblem::BadQuantity;
			return Check;
		}

		Check.UnitPrice = Price;
		Check.Quantity = static_cast<int32>(Quantity);

		int64 Total = 0;
		if (!MultiplyChecked(Price, Quantity, Total) || Total > FDACoinPurse::MaxCoins)
		{
			Check.Problem = EDraftProblem::TooExpensive;
			return Check;
		}
		Check.Total = Total;

		if (Draft.Side == EDAMarketSide::Buy)
		{
			if (Total > Coins)
			{
				Check.Problem = EDraftProblem::CannotAfford;
			}
		}
		else if (HeldCount < Check.Quantity)
		{
			Check.Problem = EDraftProblem::NotEnoughItems;
		}
		return Check;
	}

	FText ProblemText(EDraftProblem Problem)
	{
		switch (Problem)
		{
		case EDraftProblem::None:           return FText::GetEmpty();
		case EDraftProblem::NoRegion:       return LOCTEXT("NoRegion", "Stand in a market region to trade.");
		case EDraftProblem::NoItem:         return LOCTEXT("NoItem", "Pick an item first.");
		case EDraftProblem::BadPrice:       return LOCTEXT("BadPrice", "Enter a price, such as 250 or 1l 5s 2d.");
		case EDraftProblem::BadQuantity:    return LOCTEXT("BadQty", "Enter a whole quantity above zero.");
		case EDraftProblem::TooExpensive:   return LOCTEXT("TooExpensive", "That total is too large.");
		case EDraftProblem::CannotAfford:   return LOCTEXT("CannotAfford", "You cannot afford that total.");
		case EDraftProblem::NotEnoughItems: return LOCTEXT("NotEnoughItems", "You do not carry that many.");
		default:                            return FText::GetEmpty();
		}
	}

	int32 NextOffset(int32 Offset, int32 RowsOnPage)
	{
		const int64 Sum = static_cast<int64>(FMath::Max(Offset, 0)) + FMath::Max(RowsOnPage, 0);
		return static_cast<int32>(FMath::Min<int64>(Sum, MAX_int32));
	}

	int32 PrevOffset(int32 Offset, int32 PageSize)
	{
		return FMath::Max(0, Offset - FMath::Max(PageSize, 1));
	}

	bool HasNextPage(int32 RowsOnPage, int32 PageSize)
	{
		return PageSize > 0 && RowsOnPage >= PageSize;
	}

	bool HasPrevPage(int32 Offset)
	{
		return Offset > 0;
	}

	TArray<FDAInventorySlot> AggregateHeld(TConstArrayView<FDAInventorySlot> Slots, bool bWithWorn)
	{
		TArray<FDAInventorySlot> Out;
		for (const FDAInventorySlot& Slot : Slots)
		{
			if (Slot.IsEmpty() || (Slot.Wear > 0 && !bWithWorn))
			{
				continue;
			}
			FDAInventorySlot* Existing = Out.FindByPredicate([&Slot, bWithWorn](const FDAInventorySlot& Candidate)
			{
				return Candidate.ItemId == Slot.ItemId && Candidate.Wear == Slot.Wear && (!bWithWorn || (!Slot.HasProvenance() && !Candidate.HasProvenance()));
			});
			if (Existing)
			{
				Existing->Count = static_cast<int32>(FMath::Min<int64>(static_cast<int64>(Existing->Count) + Slot.Count, MAX_int32));
			}
			else
			{
				Out.Add(Slot);
			}
		}
		return Out;
	}

	namespace
	{
		FText JoinItems(const TArray<FDAMarketClaimItem>& Items, TFunctionRef<FText(const FDAMarketClaimItem&)> NameOf)
		{
			TArray<FString> Parts;
			for (const FDAMarketClaimItem& Item : Items)
			{
				if (Item.Count > 0)
				{
					Parts.Add(FString::Printf(TEXT("%lld x %s"), Item.Count, *NameOf(Item).ToString()));
				}
			}
			return FText::FromString(FString::Join(Parts, TEXT(", ")));
		}
	}

	FText ClaimsSummary(const FDAMarketClaims& Claims, TFunctionRef<FText(const FDAMarketClaimItem&)> NameOf)
	{
		if (Claims.IsEmpty())
		{
			return FText::GetEmpty();
		}
		TArray<FString> Parts;
		if (Claims.Coins > 0)
		{
			Parts.Add(DAUIFormat::Coins(Claims.Coins).ToString());
		}
		const FText Items = JoinItems(Claims.Items, NameOf);
		if (!Items.IsEmpty())
		{
			Parts.Add(Items.ToString());
		}
		return FText::Format(LOCTEXT("Waiting", "Waiting: {0}"), FText::FromString(FString::Join(Parts, TEXT(", "))));
	}

	FText PlacedSummary(const FDAMarketPlaceResult& Result)
	{
		return FText::Format(
			LOCTEXT("Placed", "Order placed: {0} filled, {1} resting (listing fee {2})"),
			FText::AsNumber(Result.FilledQuantity),
			FText::AsNumber(Result.RestingQuantity),
			DAUIFormat::Coins(Result.ListingFee));
	}

	FText CollectedSummary(const FDAMarketCollectResult& Result, TFunctionRef<FText(const FDAMarketClaimItem&)> NameOf)
	{
		TArray<FString> Parts;
		if (Result.CoinsCollected > 0)
		{
			Parts.Add(DAUIFormat::Coins(Result.CoinsCollected).ToString());
		}
		const FText Items = JoinItems(Result.ItemsCollected, NameOf);
		if (!Items.IsEmpty())
		{
			Parts.Add(Items.ToString());
		}
		if (Parts.IsEmpty())
		{
			return LOCTEXT("NothingCollected", "Nothing collected.");
		}
		const FText Text = FText::Format(LOCTEXT("Collected", "Collected {0}"), FText::FromString(FString::Join(Parts, TEXT(" and "))));
		return Result.bSomethingLeft ? FText::Format(LOCTEXT("CollectedMore", "{0} (more is waiting; make room)"), Text) : Text;
	}
}

#undef LOCTEXT_NAMESPACE

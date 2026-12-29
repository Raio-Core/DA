// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Market/DAMarketTypes.h"

FString FDATraderId::ToString() const
{
	const TCHAR* KindName = Kind == EDATraderKind::Player ? TEXT("Player") : Kind == EDATraderKind::Npc ? TEXT("Npc") : TEXT("None");
	return FString::Printf(TEXT("%s:%s"), KindName, *Key.ToString());
}

FDATraderId FDATraderId::SessionFallback(int32 PlayerId)
{
	return FDATraderId::Player(FName(*FString::Printf(TEXT("%s%d"), SessionKeyPrefix, PlayerId)));
}

bool FDATraderId::IsSessionFallback() const
{
	return Kind == EDATraderKind::Player && Key.ToString().StartsWith(SessionKeyPrefix);
}

int64 FDAMarketClaims::CountItem(FName ItemId) const
{
	int64 Total = 0;
	for (const FDAMarketClaimItem& Item : Items)
	{
		if (Item.ItemId == ItemId)
		{
			Total += Item.Count;
		}
	}
	return Total;
}

void FDAMarketClaims::AddCoins(int64 Amount)
{
	if (Amount <= 0)
	{
		return;
	}
	// Saturate rather than wrap. Unreachable with capped prices, but a wrapped balance would be a dupe.
	Coins = (Coins > MAX_int64 - Amount) ? MAX_int64 : Coins + Amount;
}

void FDAMarketClaims::AddItem(FName ItemId, int64 Count, int32 Wear)
{
	if (Count <= 0 || ItemId.IsNone())
	{
		return;
	}
	for (FDAMarketClaimItem& Item : Items)
	{
		if (Item.ItemId == ItemId && Item.Wear == Wear)
		{
			Item.Count = (Item.Count > MAX_int64 - Count) ? MAX_int64 : Item.Count + Count;
			return;
		}
	}
	Items.Emplace(ItemId, Count, Wear);
}

void FDAMarketClaims::AddItem(FName ItemId, int64 Count, TConstArrayView<FDAItemProvenance> Marks, int32 Wear)
{
	if (Count <= 0 || ItemId.IsNone())
	{
		return;
	}
	for (FDAMarketClaimItem& Item : Items)
	{
		if (Item.ItemId == ItemId && Item.Wear == Wear)
		{
			Item.Count = (Item.Count > MAX_int64 - Count) ? MAX_int64 : Item.Count + Count;
			Item.Marks.Append(Marks.GetData(), Marks.Num());
			return;
		}
	}
	Items.Emplace_GetRef(ItemId, Count, Wear).Marks.Append(Marks.GetData(), Marks.Num());
}

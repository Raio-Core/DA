// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Shops/DAShopLogic.h"
#include "DANpcTypes.h"
#include "Dice/DADndWorldInteractions.h"
#include "Items/DAInventory.h"

namespace DAShopLogicPrivate
{
	/** Keeps reference prices in a range where the integer price maths cannot overflow. */
	constexpr int64 MaxRefPrice = 1000000000LL;

	int64 CeilDiv(int64 A, int64 B) { return (A + B - 1) / B; }

	/** Percent (0..100) of Total, rounded up, split so that a price near the purse cap can't overflow. */
	int64 Share(int64 Total, int32 Percent)
	{
		const int64 Pct = FMath::Clamp(Percent, 0, 100);
		return Total / 100 * Pct + CeilDiv(Total % 100 * Pct, 100);
	}
}

bool FDAShopLogic::IsOpen(const FDANpcShopPolicy& Policy, float WorldHour)
{
	const float Open = FMath::Clamp(Policy.OpenHour, 0.f, 24.f);
	const float Close = FMath::Clamp(Policy.CloseHour, 0.f, 24.f);
	if (FMath::IsNearlyEqual(Open, Close))
	{
		return true;
	}
	const float Hour = FMath::Fmod(FMath::Max(0.f, WorldHour), 24.f);
	return Open < Close ? (Hour >= Open && Hour < Close) : (Hour >= Open || Hour < Close);
}

const FDANpcTradeGood* FDAShopLogic::FindGood(const UDANpcArchetype& Archetype, FName ItemId)
{
	if (ItemId.IsNone())
	{
		return nullptr;
	}
	return Archetype.TradePolicy.Goods.FindByPredicate([ItemId](const FDANpcTradeGood& Good) { return Good.GetItemId() == ItemId; });
}

int64 FDAShopLogic::ReferencePrice(const FDANpcTradeGood& Good, int64 MarketLastPrice)
{
	using namespace DAShopLogicPrivate;
	const int64 Base = FMath::Clamp<int64>(Good.BasePrice, 1, MaxRefPrice);
	if (MarketLastPrice <= 0)
	{
		return Base;
	}
	// The market can pull the price around, but only as far as the NPC itself would ever trade it.
	const int64 Floor = FMath::Max<int64>(1, Base * FMath::Max(1, Good.MinSellPercent) / 100);
	const int64 Ceiling = FMath::Max<int64>(Floor, Base * FMath::Max(1, Good.MaxBuyPercent) / 100);
	return FMath::Clamp<int64>(MarketLastPrice, Floor, FMath::Min(Ceiling, MaxRefPrice));
}

int32 FDAShopLogic::KeepBack(const FDANpcTradeGood& Good)
{
	return FMath::Max3(0, Good.KeepStock, Good.BuyUpTo);
}

int32 FDAShopLogic::ForSale(const FDANpcTradeGood& Good, int32 Held)
{
	return FMath::Max(0, Held - KeepBack(Good));
}

int32 FDAShopLogic::Wanted(const FDANpcTradeGood& Good, int32 Held)
{
	return Good.BuyUpTo > 0 ? FMath::Max(0, Good.BuyUpTo - FMath::Max(0, Held)) : 0;
}

int64 FDAShopLogic::UnitSellPrice(const FDANpcShopPolicy& Policy, int64 RefPrice, int32 SpareBefore, bool bFriend)
{
	using namespace DAShopLogicPrivate;
	const int64 Ref = FMath::Clamp<int64>(RefPrice, 1, MaxRefPrice);
	const int64 Markup = FMath::Clamp(Policy.MarkupPercent, 100, 1000);
	const int64 Scarcity = FMath::Clamp(Policy.ScarcityPercent, 100, 1000);
	const int32 Plenty = FMath::Max(1, Policy.PlentifulUnits);
	const int32 Spare = FMath::Max(1, SpareBefore);
	// 100% with plenty to spare, rising in a straight line to ScarcityPercent on the very last unit.
	int64 ScarcityPct = 100;
	if (Spare < Plenty && Plenty > 1)
	{
		ScarcityPct = 100 + (Scarcity - 100) * (Plenty - Spare) / (Plenty - 1);
	}
	const int64 Discount = bFriend ? FMath::Clamp(Policy.FriendDiscountPercent, 0, 50) : 0;
	// Ref <= 1e9, the three percentages <= 1000 * 1000 * 100: fits easily in int64.
	const int64 Price = CeilDiv(Ref * Markup * ScarcityPct * (100 - Discount), 100LL * 100LL * 100LL);
	return FMath::Max<int64>(1, Price);
}

int64 FDAShopLogic::UnitBuyPrice(const FDANpcShopPolicy& Policy, int64 RefPrice, int32 HeldBefore, int32 BuyUpTo)
{
	using namespace DAShopLogicPrivate;
	const int64 Ref = FMath::Clamp<int64>(RefPrice, 1, MaxRefPrice);
	const int64 BuyPct = FMath::Clamp(Policy.BuyPercent, 1, 100);
	const int64 Glut = FMath::Clamp(Policy.GlutPercent, 1, 100);
	const int32 Cap = FMath::Max(1, BuyUpTo);
	const int32 Held = FMath::Clamp(HeldBefore, 0, Cap - 1);
	// 100% when they have none, falling in a straight line to GlutPercent on the last unit they still want.
	const int64 GlutPct = Cap > 1 ? 100 - (100 - Glut) * Held / (Cap - 1) : 100;
	return FMath::Max<int64>(1, Ref * BuyPct * GlutPct / (100LL * 100LL));
}

int64 FDAShopLogic::QuotePlayerBuys(const FDANpcShopPolicy& Policy, const FDANpcTradeGood& Good, int64 RefPrice, int32 Held, int32 Count, bool bFriend, int32 HagglePercent)
{
	const int32 Spare = ForSale(Good, Held);
	if (Count <= 0 || Count > MaxUnitsPerTrade || Count > Spare)
	{
		return -1;
	}
	int64 Total = 0;
	for (int32 Unit = 0; Unit < Count; ++Unit)
	{
		Total += UnitSellPrice(Policy, RefPrice, Spare - Unit, bFriend);
	}
	if (HagglePercent < 0)
	{
		return Total + DAShopLogicPrivate::Share(Total, -HagglePercent);
	}
	return HagglePercent > 0 ? FDADndWorldLogic::HagglePrice(Total, FMath::Clamp<int64>(RefPrice, 1, DAShopLogicPrivate::MaxRefPrice) * Count, true, HagglePercent) : Total;
}

int64 FDAShopLogic::QuotePlayerSells(const FDANpcShopPolicy& Policy, const FDANpcTradeGood& Good, int64 RefPrice, int32 Held, int32 Count, int32 HagglePercent)
{
	if (Count <= 0 || Count > MaxUnitsPerTrade || Count > Wanted(Good, Held))
	{
		return -1;
	}
	int64 Total = 0;
	for (int32 Unit = 0; Unit < Count; ++Unit)
	{
		Total += UnitBuyPrice(Policy, RefPrice, Held + Unit, Good.BuyUpTo);
	}
	if (HagglePercent < 0)
	{
		return FMath::Max<int64>(1, Total - DAShopLogicPrivate::Share(Total, -HagglePercent));
	}
	return HagglePercent > 0 ? FDADndWorldLogic::HagglePrice(Total, FMath::Clamp<int64>(RefPrice, 1, DAShopLogicPrivate::MaxRefPrice) * Count, false, HagglePercent) : Total;
}

int64 FDAShopLogic::SpendableCoins(const UDANpcArchetype& Archetype, const FDANpcRecord& Npc)
{
	return FMath::Max<int64>(0, Npc.Coins - FMath::Max<int64>(0, Archetype.TradePolicy.CoinReserve));
}

EDAShopResult FDAShopLogic::PlayerBuys(const FDAItemCatalog& Catalog, const UDANpcArchetype& Archetype, FDANpcRecord& Npc,
	FDAInventory& PlayerBag, int64& PlayerCoins, FName ItemId, int32 Count, int64 RefPrice, bool bFriend, int64 MaxTotal, int64& OutTotal, int32 HagglePercent)
{
	OutTotal = 0;
	if (!Npc.IsAlive())
	{
		return EDAShopResult::NotAlive;
	}
	if (!Archetype.Shop.bKeepsShop)
	{
		return EDAShopResult::NotAShop;
	}
	if (Count <= 0 || Count > MaxUnitsPerTrade)
	{
		return EDAShopResult::BadCount;
	}
	const FDANpcTradeGood* Good = FindGood(Archetype, ItemId);
	if (!Good)
	{
		return EDAShopResult::NotTraded;
	}
	const int32 Held = Npc.Inventory.CountItem(ItemId);
	const int64 Total = QuotePlayerBuys(Archetype.Shop, *Good, RefPrice, Held, Count, bFriend, HagglePercent);
	if (Total < 0)
	{
		return EDAShopResult::NotEnoughStock;
	}
	if (MaxTotal > 0 && Total > MaxTotal)
	{
		return EDAShopResult::PriceChanged;
	}
	if (PlayerCoins < Total)
	{
		return EDAShopResult::CannotAfford;
	}
	if (PlayerBag.CanAddItem(Catalog, ItemId, Count) != EDAInventoryResult::Success)
	{
		return EDAShopResult::NoRoom;
	}
	// Everything checked: move it. Each step below was checked above, so a failure is a bug; undo and report it.
	FDAInventory NpcBag = Npc.Inventory;
	FDAInventory Bag = PlayerBag;
	if (NpcBag.RemoveItem(ItemId, Count) != EDAInventoryResult::Success)
	{
		return EDAShopResult::NotEnoughStock;
	}
	if (Bag.AddItem(Catalog, ItemId, Count) != EDAInventoryResult::Success)
	{
		return EDAShopResult::NoRoom;
	}
	Npc.Inventory = MoveTemp(NpcBag);
	PlayerBag = MoveTemp(Bag);
	PlayerCoins -= Total;
	Npc.Coins += Total;
	OutTotal = Total;
	return EDAShopResult::Ok;
}

EDAShopResult FDAShopLogic::PlayerSells(const FDAItemCatalog& Catalog, const UDANpcArchetype& Archetype, FDANpcRecord& Npc,
	FDAInventory& PlayerBag, int64& PlayerCoins, int64 PlayerCoinRoom, FName ItemId, int32 Count, int64 RefPrice, int64 MinTotal, int64& OutTotal, int32 HagglePercent)
{
	OutTotal = 0;
	if (!Npc.IsAlive())
	{
		return EDAShopResult::NotAlive;
	}
	if (!Archetype.Shop.bKeepsShop)
	{
		return EDAShopResult::NotAShop;
	}
	if (!Archetype.Shop.bBuysFromPlayers)
	{
		return EDAShopResult::NotWanted;
	}
	if (Count <= 0 || Count > MaxUnitsPerTrade)
	{
		return EDAShopResult::BadCount;
	}
	const FDANpcTradeGood* Good = FindGood(Archetype, ItemId);
	if (!Good)
	{
		return EDAShopResult::NotTraded;
	}
	if (PlayerBag.CountItem(ItemId) < Count)
	{
		return EDAShopResult::MissingItems;
	}
	const int32 Held = Npc.Inventory.CountItem(ItemId);
	const int64 Total = QuotePlayerSells(Archetype.Shop, *Good, RefPrice, Held, Count, HagglePercent);
	if (Total < 0)
	{
		return EDAShopResult::NotWanted;
	}
	if (MinTotal > 0 && Total < MinTotal)
	{
		return EDAShopResult::PriceChanged;
	}
	if (SpendableCoins(Archetype, Npc) < Total)
	{
		return EDAShopResult::ShopCannotAfford;
	}
	if (PlayerCoinRoom < Total)
	{
		return EDAShopResult::NoRoom;
	}
	if (Npc.Inventory.CanAddItem(Catalog, ItemId, Count) != EDAInventoryResult::Success)
	{
		return EDAShopResult::ShopNoRoom;
	}
	FDAInventory NpcBag = Npc.Inventory;
	FDAInventory Bag = PlayerBag;
	if (Bag.RemoveItem(ItemId, Count) != EDAInventoryResult::Success)
	{
		return EDAShopResult::MissingItems;
	}
	if (NpcBag.AddItem(Catalog, ItemId, Count) != EDAInventoryResult::Success)
	{
		return EDAShopResult::ShopNoRoom;
	}
	Npc.Inventory = MoveTemp(NpcBag);
	PlayerBag = MoveTemp(Bag);
	Npc.Coins -= Total;
	PlayerCoins += Total;
	OutTotal = Total;
	return EDAShopResult::Ok;
}

void FDAShopLogic::BuildEntries(const UDANpcArchetype& Archetype, const FDANpcRecord& Npc, const FDAInventory* PlayerBag, bool bFriend,
	TFunctionRef<int64(FName)> MarketPrice, TArray<FDAShopEntry>& OutEntries, int32 HaggleBuyPercent, int32 HaggleSellPercent)
{
	const FDANpcShopPolicy& Policy = Archetype.Shop;
	for (const FDANpcTradeGood& Good : Archetype.TradePolicy.Goods)
	{
		const FName ItemId = Good.GetItemId();
		if (ItemId.IsNone())
		{
			continue;
		}
		const int64 Ref = ReferencePrice(Good, MarketPrice(ItemId));
		const int32 Held = Npc.Inventory.CountItem(ItemId);
		FDAShopEntry& Entry = OutEntries.AddDefaulted_GetRef();
		Entry.ItemId = ItemId;
		Entry.DisplayName = FText::FromName(ItemId);
		Entry.ForSale = ForSale(Good, Held);
		Entry.SellPrice = Entry.ForSale > 0 ? QuotePlayerBuys(Policy, Good, Ref, Held, 1, bFriend, HaggleBuyPercent) : 0;
		Entry.Wanted = Policy.bBuysFromPlayers ? Wanted(Good, Held) : 0;
		Entry.BuyPrice = Entry.Wanted > 0 ? QuotePlayerSells(Policy, Good, Ref, Held, 1, HaggleSellPercent) : 0;
		Entry.PlayerHas = PlayerBag ? PlayerBag->CountItem(ItemId) : 0;
	}
}

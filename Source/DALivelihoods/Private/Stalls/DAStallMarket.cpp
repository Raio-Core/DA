// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Stalls/DAStallMarket.h"
#include "Crafting/DAQualityEffects.h"
#include "Economy/DACoinPurse.h"
#include "Items/DADurability.h"
#include "Items/DAInventory.h"
#include "Items/DAItemDefinition.h"
#include "Items/DAItemProvenancePersistence.h"
#include "Items/DAItemTags.h"
#include "Items/DARecipeDefinition.h"
#include "Market/DAMarketAccount.h"
#include "Market/DARegionalMarket.h"
#include "Persistence/DASaveCodec.h"
#include "Skills/DASkillActivities.h"
#include "Skills/DASkillLogic.h"
#include "Towns/DATownTreasury.h"

const FName FDAStallMarket::SectionId(TEXT("DAMarketStalls"));

namespace DAStallMarketPrivate
{
	constexpr int32 MaxSellerNameLength = 64;
	/** Sanity limits: a save claiming more is damaged, not busy. */
	constexpr int32 MaxSavedListings = 1000000;
	constexpr int32 MaxSavedClaims = 1000000;
	constexpr int32 MaxSavedItemsPerClaim = 100000;
	constexpr int32 MaxStallNumber = 100000;

	/** The most of ItemId worn by Wear, up to Count, that Account has room for. */
	int32 CountThatFits(const FDAMarketAccount& Account, FName ItemId, int64 Count, int32 Wear)
	{
		int32 Low = 0;
		int32 High = static_cast<int32>(FMath::Min<int64>(Count, FDAInventory::MaxRequestCount));
		while (Low < High)
		{
			const int32 Middle = Low + (High - Low + 1) / 2;
			if (Account.CanAddWornItem(ItemId, Middle, Wear) == EDAInventoryResult::Success)
			{
				Low = Middle;
			}
			else
			{
				High = Middle - 1;
			}
		}
		return Low;
	}

	/** One crafted copy as it sits in a bag. */
	FDAInventorySlot MakeCopy(FName ItemId, int32 Wear, const FDAItemProvenance& Mark)
	{
		FDAInventorySlot Item(ItemId, 1, Wear);
		Item.Provenance = Mark;
		return Item;
	}

	void WriteTrader(FDASaveWriter& W, const FDATraderId& Trader)
	{
		W.WriteU8(static_cast<uint8>(Trader.Kind));
		W.WriteName(Trader.Key);
	}

	bool ReadTrader(FDASaveReader& R, FDATraderId& Out)
	{
		uint8 Kind = 0;
		if (!R.ReadU8(Kind) || !R.ReadName(Out.Key) || Kind > static_cast<uint8>(EDATraderKind::Npc))
		{
			return false;
		}
		Out.Kind = static_cast<EDATraderKind>(Kind);
		return Out.IsPersistable();
	}

	/** The codec has no double, so values travel as their exact 64 bits. */
	uint64 ToBits(double Value)
	{
		uint64 Bits = 0;
		FMemory::Memcpy(&Bits, &Value, sizeof(Bits));
		return Bits;
	}

	double FromBits(uint64 Bits)
	{
		double Value = 0.0;
		FMemory::Memcpy(&Value, &Bits, sizeof(Value));
		return Value;
	}
}

// ---- Rules ----

int32 FDAStallRules::GetStalls(FName Town) const
{
	const FDAStallTownRule* Rule = Towns.FindByPredicate([Town](const FDAStallTownRule& Entry) { return Entry.Town == Town; });
	return FMath::Max(0, Rule && Rule->Stalls >= 0 ? Rule->Stalls : StallsPerTown);
}

int32 FDAStallRules::GetSellerRoom(FName Town) const
{
	return GetStalls(Town) * FMath::Max(1, SellersPerStall);
}

int32 FDAStallRules::GetSalesTaxBasisPoints(FName Town) const
{
	const FDAStallTownRule* Rule = Towns.FindByPredicate([Town](const FDAStallTownRule& Entry) { return Entry.Town == Town; });
	return ToBasisPoints(Rule && Rule->SalesTaxPercent >= 0.f ? Rule->SalesTaxPercent : SalesTaxPercent);
}

int32 FDAStallRules::ToBasisPoints(float Percent)
{
	return FMath::RoundToInt32(FMath::Clamp(Percent, 0.f, 100.f) * 100.f);
}

int64 FDAStallRules::ListingFee(int64 Value, int32 FeeBasisPoints, int64 MinFee)
{
	return FMath::Max(FDARegionalMarket::BasisPointsOf(Value, FeeBasisPoints), FMath::Clamp<int64>(MinFee, 0, HardMaxUnitPrice));
}

// ---- Goods ----

void FDAStallGoods::Build(const FDAItemCatalog& Catalog, TConstArrayView<FName> RecipeIds, const FDASkillCatalog* Skills)
{
	SkillByItem.Reset();
	for (const FName RecipeId : RecipeIds)
	{
		const UDARecipeDefinition* Recipe = Catalog.FindRecipeDefinition(RecipeId);
		if (!Recipe)
		{
			continue;
		}
		FName SkillId;
		if (Skills)
		{
			for (const FDASkillCatalog::FMatch& Match : Skills->FindMatches(DASkillActivities::ForRecipe(*Recipe)))
			{
				if (Match.Spec && Match.Spec->Category == EDASkillCategory::Crafting)
				{
					SkillId = Match.Spec->SkillId;
					break;
				}
			}
		}
		for (const FDAItemAmount& Output : Recipe->Outputs)
		{
			// Two recipes can make the same thing; the first with a skill names it.
			FName& Known = SkillByItem.FindOrAdd(Output.GetItemId());
			if (Known.IsNone())
			{
				Known = SkillId;
			}
		}
	}
}

EDAStallCategory FDAStallGoods::GetCategory(const UDAItemDefinition& Item)
{
	// Tools first: an axe is a weapon too, but people look for it to fell trees.
	if (Item.ItemTags.HasTag(DAItemTags::Item_Tool))
	{
		return EDAStallCategory::Tools;
	}
	if (Item.bIsWeapon || Item.ItemTags.HasTag(DAItemTags::Item_Gear_Weapon) || Item.ItemTags.HasTag(DAItemTags::Item_Ammo))
	{
		return EDAStallCategory::Weapons;
	}
	if (Item.IsEquippable() || Item.ItemTags.HasTag(DAItemTags::Item_Gear_Armour))
	{
		return EDAStallCategory::Armour;
	}
	if (Item.ItemTags.HasTag(DAItemTags::Item_Food))
	{
		return EDAStallCategory::Food;
	}
	if (Item.Consumable.Kind != EDAConsumableKind::None)
	{
		return EDAStallCategory::Remedies;
	}
	if (Item.ItemTags.HasTag(DAItemTags::Item_Material))
	{
		return EDAStallCategory::Materials;
	}
	return EDAStallCategory::Other;
}

float FDAStallGoods::GetConditionPercent(const UDAItemDefinition& Item, int32 Wear, const FDAItemProvenance& Mark)
{
	const int32 Full = FDAQualityEffects::Get().MaxDurability(Item.MaxDurability, Mark);
	// The share first, so that something as new is exactly 100 whatever its durability.
	return Full > 0 ? 100.f * (static_cast<float>(FDADurabilityRules::Remaining(Wear, Full)) / static_cast<float>(Full)) : 100.f;
}

// ---- Trading ----

int32 FDAStallMarket::PickStall(const FDAStallRules& Rules, const FDATraderId& Seller, FName Town) const
{
	TMap<int32, TSet<FDATraderId>> SellersByStall;
	for (const TPair<int64, FDAStallListing>& Pair : Listings)
	{
		const FDAStallListing& Listing = Pair.Value;
		if (Listing.Town != Town)
		{
			continue;
		}
		if (Listing.Seller == Seller)
		{
			return Listing.Stall;
		}
		SellersByStall.FindOrAdd(Listing.Stall).Add(Listing.Seller);
	}
	int32 Best = INDEX_NONE;
	int32 BestSellers = FMath::Max(1, Rules.SellersPerStall);
	for (int32 Number = 0; Number < Rules.GetStalls(Town); ++Number)
	{
		const TSet<FDATraderId>* Here = SellersByStall.Find(Number);
		const int32 Count = Here ? Here->Num() : 0;
		if (Count < BestSellers)
		{
			Best = Number;
			BestSellers = Count;
		}
	}
	return Best;
}

EDAStallResult FDAStallMarket::Post(const FDAItemCatalog& Catalog, const FDAStallGoods& Goods, const FDAStallRules& Rules, FDATownTreasury& Treasury,
	FDAMarketAccount& Seller, const FString& SellerName, FName Town, FName ItemId, int32 Quantity, int64 UnitPrice, int32 Wear,
	int64& OutListingId, int64& OutFee, int64& OutSink, const FGuid& Copy)
{
	OutListingId = 0;
	OutFee = 0;
	OutSink = 0;
	const FDATraderId Trader = Seller.GetTraderId();
	if (!Trader.IsValid() || Town.IsNone())
	{
		return EDAStallResult::NotAtStall;
	}
	const UDAItemDefinition* Item = Catalog.FindItemDefinition(ItemId);
	if (!Item)
	{
		return EDAStallResult::UnknownItem;
	}
	if (Rules.bCraftedGoodsOnly && !Goods.IsCrafted(ItemId))
	{
		return EDAStallResult::NotCrafted;
	}
	if (Item->IsPerishable() && !Rules.bAllowPerishables)
	{
		return EDAStallResult::PerishableRefused;
	}
	const bool bCopy = Copy.IsValid();
	FDAInventorySlot Held;
	if (bCopy)
	{
		if (!Seller.FindCopy(ItemId, Copy, Held))
		{
			return EDAStallResult::NotEnoughItems;
		}
		Wear = FMath::Max(0, Held.Wear);
	}
	if (FDAStallGoods::GetConditionPercent(*Item, Wear, Held.Provenance) < Rules.MinConditionPercent)
	{
		return EDAStallResult::TooWorn;
	}
	if (UnitPrice <= 0 || UnitPrice > FMath::Min(Rules.MaxUnitPrice, FDAStallRules::HardMaxUnitPrice))
	{
		return EDAStallResult::BadPrice;
	}
	if (Quantity <= 0 || Quantity > FMath::Min(Rules.MaxQuantity, FDAStallRules::HardMaxQuantity) || (bCopy && Quantity != 1))
	{
		return EDAStallResult::BadQuantity;
	}
	if (NumListingsOf(Trader) >= Rules.MaxListingsPerPlayer)
	{
		return EDAStallResult::TooManyListings;
	}
	const int32 Stall = PickStall(Rules, Trader, Town);
	if (Stall == INDEX_NONE)
	{
		return EDAStallResult::NoStallFree;
	}
	if (!bCopy && Seller.CountWornItem(ItemId, Wear) < Quantity)
	{
		return EDAStallResult::NotEnoughItems;
	}

	// Fee, then goods, giving the fee back if the goods can't be taken.
	const int64 Fee = FDAStallRules::ListingFee(UnitPrice * Quantity, Rules.GetListingFeeBasisPoints(), Rules.MinListingFee);
	if (Fee > 0 && !Seller.RemoveCoins(Fee))
	{
		return EDAStallResult::CannotAfford;
	}
	const EDAInventoryResult Taken = bCopy ? Seller.RemoveCopy(ItemId, Copy) : Seller.RemoveWornItem(ItemId, Quantity, Wear);
	if (Taken != EDAInventoryResult::Success)
	{
		if (Fee > 0)
		{
			const bool bRefunded = Seller.AddCoins(Fee);
			ensure(bRefunded);
		}
		return EDAStallResult::NotEnoughItems;
	}

	FDAStallListing Listing;
	Listing.ListingId = NextListingId++;
	Listing.Town = Town;
	Listing.Seller = Trader;
	Listing.SellerName = SellerName.Left(DAStallMarketPrivate::MaxSellerNameLength);
	Listing.Stall = Stall;
	Listing.ItemId = ItemId;
	Listing.Quantity = Quantity;
	Listing.Wear = Wear;
	Listing.Mark = Held.Provenance;
	Listing.UnitPrice = UnitPrice;
	Listing.HoursLeft = FMath::Max(1.0, static_cast<double>(Rules.ListingWorldHours));
	if (Item->IsPerishable() && Item->SpoilsAfterWorldHours <= Listing.HoursLeft)
	{
		Listing.HoursLeft = Item->SpoilsAfterWorldHours;
		Listing.bSpoilsAtEnd = true;
	}

	OutListingId = Listing.ListingId;
	OutFee = Fee;
	OutSink = Fee - (Rules.bListingFeesToTreasury ? Treasury.Deposit(Town, Fee) : 0);
	Listings.Add(Listing.ListingId, MoveTemp(Listing));
	return EDAStallResult::Ok;
}

EDAStallResult FDAStallMarket::Buy(const FDAStallRules& Rules, FDATownTreasury& Treasury, FDAMarketAccount& Buyer, FName Town, int64 ListingId,
	int32 Quantity, FDAStallSale& OutSale)
{
	OutSale = FDAStallSale();
	const FDATraderId Trader = Buyer.GetTraderId();
	FDAStallListing* Listing = Listings.Find(ListingId);
	if (!Listing)
	{
		return EDAStallResult::UnknownListing;
	}
	if (!Trader.IsValid() || Town.IsNone())
	{
		return EDAStallResult::NotAtStall;
	}
	if (Listing->Town != Town)
	{
		return EDAStallResult::WrongTown;
	}
	if (Listing->Seller == Trader)
	{
		return EDAStallResult::OwnListing;
	}
	if (Quantity <= 0)
	{
		return EDAStallResult::BadQuantity;
	}
	if (Quantity > Listing->Quantity)
	{
		return EDAStallResult::NotThatMany;
	}
	const int64 Price = Listing->UnitPrice * Quantity;
	if (Buyer.GetCoins() < Price)
	{
		return EDAStallResult::CannotAfford;
	}
	if (Buyer.CanAddWornItem(Listing->ItemId, Quantity, Listing->Wear) != EDAInventoryResult::Success)
	{
		return EDAStallResult::NoRoom;
	}
	if (!Buyer.RemoveCoins(Price))
	{
		return EDAStallResult::CannotAfford;
	}
	const EDAInventoryResult Given = Listing->Mark.IsSet()
		? Buyer.AddCopy(DAStallMarketPrivate::MakeCopy(Listing->ItemId, Listing->Wear, Listing->Mark))
		: Buyer.AddWornItem(Listing->ItemId, Quantity, Listing->Wear);
	if (Given != EDAInventoryResult::Success)
	{
		const bool bRefunded = Buyer.AddCoins(Price);
		ensure(bRefunded);
		return EDAStallResult::NoRoom;
	}

	// Paid and delivered. Nothing below can fail. Tax the treasury has no room for stays with the seller.
	OutSale.Town = Town;
	OutSale.Seller = Listing->Seller;
	OutSale.ItemId = Listing->ItemId;
	OutSale.Quantity = Quantity;
	OutSale.Price = Price;
	OutSale.Tax = Treasury.Deposit(Town, FDARegionalMarket::BasisPointsOf(Price, Rules.GetSalesTaxBasisPoints(Town)));
	OutSale.Takings = Price - OutSale.Tax;
	WaitingFor(Listing->Seller, Town).AddCoins(OutSale.Takings);
	Listing->Quantity -= Quantity;
	if (Listing->Quantity == 0)
	{
		OutSale.bSoldOut = true;
		Listings.Remove(ListingId);
	}
	return EDAStallResult::Ok;
}

EDAStallResult FDAStallMarket::Cancel(const FDATraderId& Trader, int64 ListingId, FDAStallListing& OutListing)
{
	const FDAStallListing* Listing = Listings.Find(ListingId);
	if (!Listing)
	{
		return EDAStallResult::UnknownListing;
	}
	if (!Trader.IsValid() || Listing->Seller != Trader)
	{
		return EDAStallResult::NotYours;
	}
	OutListing = *Listing;
	WaitingFor(Trader, OutListing.Town).AddItem(OutListing.ItemId, OutListing.Quantity, OutListing.GetMarks(), OutListing.Wear);
	Listings.Remove(ListingId);
	return EDAStallResult::Ok;
}

EDAStallResult FDAStallMarket::Collect(FDAMarketAccount& Trader, FName Town, FDAMarketCollectResult& OutCollected)
{
	OutCollected = FDAMarketCollectResult();
	const FDATraderId Id = Trader.GetTraderId();
	TMap<FDATraderId, FDAMarketClaims>* Here = Waiting.Find(Town);
	FDAMarketClaims* Mine = Here ? Here->Find(Id) : nullptr;
	if (!Mine || Mine->IsEmpty())
	{
		OutCollected.Result = EDAMarketResult::NothingToCollect;
		return EDAStallResult::NothingToCollect;
	}

	const int64 Coins = FMath::Min(Mine->Coins, Trader.GetCoinRoom());
	if (Coins > 0 && Trader.AddCoins(Coins))
	{
		Mine->Coins -= Coins;
		OutCollected.CoinsCollected = Coins;
	}
	for (FDAMarketClaimItem& Item : Mine->Items)
	{
		// Crafted copies one by one, each with its own mark.
		int32 MarksMoved = 0;
		while (MarksMoved < Item.Marks.Num()
			&& Trader.AddCopy(DAStallMarketPrivate::MakeCopy(Item.ItemId, Item.Wear, Item.Marks[MarksMoved])) == EDAInventoryResult::Success)
		{
			++MarksMoved;
		}
		const TArray<FDAItemProvenance> MovedMarks(Item.Marks.GetData(), MarksMoved);
		Item.Marks.RemoveAt(0, MarksMoved);
		Item.Count -= MarksMoved;
		int64 Moved = MarksMoved;
		// The plain ones in rounds, because one request moves at most FDAInventory::MaxRequestCount.
		while (Item.Count > Item.Marks.Num())
		{
			const int32 Count = DAStallMarketPrivate::CountThatFits(Trader, Item.ItemId, Item.Count - Item.Marks.Num(), Item.Wear);
			if (Count <= 0 || Trader.AddWornItem(Item.ItemId, Count, Item.Wear) != EDAInventoryResult::Success)
			{
				break;
			}
			Item.Count -= Count;
			Moved += Count;
		}
		if (Moved > 0)
		{
			OutCollected.ItemsCollected.Emplace_GetRef(Item.ItemId, Moved, Item.Wear).Marks = MovedMarks;
		}
	}
	Mine->Items.RemoveAll([](const FDAMarketClaimItem& Item) { return Item.Count <= 0; });
	OutCollected.bSomethingLeft = !Mine->IsEmpty();
	if (!OutCollected.bSomethingLeft)
	{
		Here->Remove(Id);
		if (Here->IsEmpty())
		{
			Waiting.Remove(Town);
		}
	}
	return OutCollected.CoinsCollected > 0 || !OutCollected.ItemsCollected.IsEmpty() ? EDAStallResult::Ok : EDAStallResult::NoRoom;
}

TArray<FDAStallListing> FDAStallMarket::AdvanceTime(const FDAItemCatalog& Catalog, double WorldHours)
{
	TArray<FDAStallListing> Ended;
	if (!(WorldHours > 0.0))
	{
		return Ended;
	}
	for (auto It = Listings.CreateIterator(); It; ++It)
	{
		FDAStallListing& Listing = It.Value();
		Listing.HoursLeft -= WorldHours;
		if (Listing.HoursLeft <= 0.0)
		{
			Ended.Add(Listing);
			It.RemoveCurrent();
		}
	}
	Ended.Sort([](const FDAStallListing& A, const FDAStallListing& B) { return A.ListingId < B.ListingId; });
	for (const FDAStallListing& Listing : Ended)
	{
		FName Leftover = Listing.ItemId;
		int32 Wear = Listing.Wear;
		TConstArrayView<FDAItemProvenance> Marks = Listing.GetMarks();
		if (Listing.bSpoilsAtEnd)
		{
			// Another item now, so the old one's wear and mark mean nothing to it.
			Wear = 0;
			Marks = TConstArrayView<FDAItemProvenance>();
			const UDAItemDefinition* Item = Catalog.FindItemDefinition(Listing.ItemId);
			Leftover = Item ? Item->SpoilsInto : NAME_None;
		}
		if (!Leftover.IsNone())
		{
			WaitingFor(Listing.Seller, Listing.Town).AddItem(Leftover, Listing.Quantity, Marks, Wear);
		}
	}
	return Ended;
}

// ---- Queries ----

FDAStallRow FDAStallMarket::MakeRow(const FDAStallListing& Listing, const FDATraderId& Viewer) const
{
	FDAStallRow Row;
	Row.ListingId = Listing.ListingId;
	Row.Town = Listing.Town;
	Row.Stall = Listing.Stall;
	Row.SellerName = Listing.SellerName;
	Row.ItemId = Listing.ItemId;
	Row.Quantity = Listing.Quantity;
	Row.Wear = Listing.Wear;
	Row.Mark = Listing.Mark;
	// The key names an account, so players never see it.
	Row.Mark.MakerKey.Reset();
	Row.Mark.History.Reset();
	Row.UnitPrice = Listing.UnitPrice;
	Row.HoursLeft = static_cast<float>(Listing.HoursLeft);
	Row.bMine = Viewer.IsValid() && Listing.Seller == Viewer;
	return Row;
}

FDAStallPage FDAStallMarket::Browse(const FDAItemCatalog& Catalog, const FDAStallGoods& Goods, const FDAStallQuery& Query, const FDATraderId& Viewer, int32 PageSize) const
{
	FDAStallPage Page;
	Page.Query = Query;
	Page.PageSize = FMath::Clamp(PageSize, 1, 50);

	TArray<const FDAStallListing*> Found;
	for (const TPair<int64, FDAStallListing>& Pair : Listings)
	{
		const FDAStallListing& Listing = Pair.Value;
		Page.Towns.AddUnique(Listing.Town);
		if ((!Query.Town.IsNone() && Listing.Town != Query.Town) || (!Query.SkillId.IsNone() && Goods.GetSkill(Listing.ItemId) != Query.SkillId))
		{
			continue;
		}
		if (Query.Category != EDAStallCategory::All)
		{
			const UDAItemDefinition* Item = Catalog.FindItemDefinition(Listing.ItemId);
			if (!Item || FDAStallGoods::GetCategory(*Item) != Query.Category)
			{
				continue;
			}
		}
		Found.Add(&Listing);
	}
	Page.Towns.Sort([](const FName& A, const FName& B) { return A.LexicalLess(B); });

	const EDAStallSort Sort = Query.Sort;
	Found.Sort([Sort](const FDAStallListing& A, const FDAStallListing& B)
	{
		switch (Sort)
		{
		case EDAStallSort::Dearest:
			if (A.UnitPrice != B.UnitPrice)
			{
				return A.UnitPrice > B.UnitPrice;
			}
			break;
		case EDAStallSort::Newest:
			return A.ListingId > B.ListingId;
		case EDAStallSort::EndingSoon:
			if (A.HoursLeft != B.HoursLeft)
			{
				return A.HoursLeft < B.HoursLeft;
			}
			break;
		case EDAStallSort::Cheapest:
		default:
			if (A.UnitPrice != B.UnitPrice)
			{
				return A.UnitPrice < B.UnitPrice;
			}
			break;
		}
		// Oldest first, so pages never shuffle between two looks.
		return A.ListingId < B.ListingId;
	});

	Page.Total = Found.Num();
	const int32 LastPage = Page.Total > 0 ? (Page.Total - 1) / Page.PageSize : 0;
	const int32 First = FMath::Clamp(Query.Offset / Page.PageSize, 0, LastPage) * Page.PageSize;
	Page.Query.Offset = First;
	for (int32 Index = First; Index < FMath::Min(First + Page.PageSize, Page.Total); ++Index)
	{
		Page.Rows.Add(MakeRow(*Found[Index], Viewer));
	}
	return Page;
}

FDAStallOwnerView FDAStallMarket::GetOwnerView(const FDAStallRules& Rules, const FDATraderId& Trader, FName Town) const
{
	FDAStallOwnerView View;
	View.Town = Town;
	View.MaxListings = Rules.MaxListingsPerPlayer;
	View.ListingFeeBasisPoints = Rules.GetListingFeeBasisPoints();
	View.MinListingFee = Rules.MinListingFee;
	View.SalesTaxBasisPoints = Rules.GetSalesTaxBasisPoints(Town);
	View.ListingWorldHours = Rules.ListingWorldHours;
	View.Sellers = NumSellers(Town);
	View.SellerRoom = Rules.GetSellerRoom(Town);
	View.bCraftedGoodsOnly = Rules.bCraftedGoodsOnly;
	View.MinConditionPercent = Rules.MinConditionPercent;
	for (const TPair<int64, FDAStallListing>& Pair : Listings)
	{
		if (Pair.Value.Seller == Trader)
		{
			View.Listings.Add(MakeRow(Pair.Value, Trader));
		}
	}
	View.Listings.Sort([](const FDAStallRow& A, const FDAStallRow& B) { return A.ListingId < B.ListingId; });
	for (const TPair<FName, TMap<FDATraderId, FDAMarketClaims>>& Pair : Waiting)
	{
		const FDAMarketClaims* Mine = Pair.Value.Find(Trader);
		if (!Mine || Mine->IsEmpty())
		{
			continue;
		}
		if (Pair.Key == Town)
		{
			View.Waiting = *Mine;
			// Any number of copies can wait here, too many for one message with their marks.
			for (FDAMarketClaimItem& Item : View.Waiting.Items)
			{
				Item.Marks.Reset();
			}
		}
		else
		{
			View.WaitingElsewhere.Add(Pair.Key);
		}
	}
	View.WaitingElsewhere.Sort([](const FName& A, const FName& B) { return A.LexicalLess(B); });
	return View;
}

const FDAMarketClaims* FDAStallMarket::FindWaiting(const FDATraderId& Trader, FName Town) const
{
	const TMap<FDATraderId, FDAMarketClaims>* Here = Waiting.Find(Town);
	return Here ? Here->Find(Trader) : nullptr;
}

int32 FDAStallMarket::NumListingsOf(const FDATraderId& Trader) const
{
	int32 Count = 0;
	for (const TPair<int64, FDAStallListing>& Pair : Listings)
	{
		Count += Pair.Value.Seller == Trader ? 1 : 0;
	}
	return Count;
}

int32 FDAStallMarket::NumSellers(FName Town) const
{
	TSet<FDATraderId> Sellers;
	for (const TPair<int64, FDAStallListing>& Pair : Listings)
	{
		if (Pair.Value.Town == Town)
		{
			Sellers.Add(Pair.Value.Seller);
		}
	}
	return Sellers.Num();
}

TMap<int32, TArray<FString>> FDAStallMarket::GetKeepers(FName Town) const
{
	TMap<int32, TArray<FString>> Out;
	for (const TPair<int64, FDAStallListing>& Pair : Listings)
	{
		if (Pair.Value.Town == Town)
		{
			Out.FindOrAdd(Pair.Value.Stall).AddUnique(Pair.Value.SellerName);
		}
	}
	for (TPair<int32, TArray<FString>>& Pair : Out)
	{
		Pair.Value.Sort();
	}
	return Out;
}

int64 FDAStallMarket::GetWaitingCoins() const
{
	int64 Total = 0;
	for (const TPair<FName, TMap<FDATraderId, FDAMarketClaims>>& TownPair : Waiting)
	{
		for (const TPair<FDATraderId, FDAMarketClaims>& Pair : TownPair.Value)
		{
			Total += Pair.Value.Coins;
		}
	}
	return Total;
}

int64 FDAStallMarket::CountGoods(FName ItemId) const
{
	int64 Total = 0;
	for (const TPair<int64, FDAStallListing>& Pair : Listings)
	{
		Total += Pair.Value.ItemId == ItemId ? Pair.Value.Quantity : 0;
	}
	for (const TPair<FName, TMap<FDATraderId, FDAMarketClaims>>& TownPair : Waiting)
	{
		for (const TPair<FDATraderId, FDAMarketClaims>& Pair : TownPair.Value)
		{
			Total += Pair.Value.CountItem(ItemId);
		}
	}
	return Total;
}

// ---- Saving ----

void FDAStallMarket::Write(TArray<uint8>& OutData) const
{
	using namespace DAStallMarketPrivate;
	TArray<const FDAStallListing*> Saved;
	for (const TPair<int64, FDAStallListing>& Pair : Listings)
	{
		if (Pair.Value.Seller.IsPersistable())
		{
			Saved.Add(&Pair.Value);
		}
	}
	Saved.Sort([](const FDAStallListing& A, const FDAStallListing& B) { return A.ListingId < B.ListingId; });

	struct FSavedClaim
	{
		FName Town;
		FDATraderId Trader;
		const FDAMarketClaims* Claims = nullptr;
	};
	TArray<FSavedClaim> SavedClaims;
	for (const TPair<FName, TMap<FDATraderId, FDAMarketClaims>>& TownPair : Waiting)
	{
		for (const TPair<FDATraderId, FDAMarketClaims>& Pair : TownPair.Value)
		{
			if (Pair.Key.IsPersistable() && !Pair.Value.IsEmpty())
			{
				SavedClaims.Add({TownPair.Key, Pair.Key, &Pair.Value});
			}
		}
	}
	SavedClaims.Sort([](const FSavedClaim& A, const FSavedClaim& B)
	{
		if (A.Town != B.Town)
		{
			return A.Town.LexicalLess(B.Town);
		}
		return A.Trader.Kind != B.Trader.Kind ? A.Trader.Kind < B.Trader.Kind : A.Trader.Key.LexicalLess(B.Trader.Key);
	});

	FDASaveWriter W;
	W.WriteI64(NextListingId);
	W.WriteI32(Saved.Num());
	for (const FDAStallListing* Listing : Saved)
	{
		W.WriteI64(Listing->ListingId);
		W.WriteName(Listing->Town);
		WriteTrader(W, Listing->Seller);
		W.WriteString(Listing->SellerName);
		W.WriteI32(Listing->Stall);
		W.WriteName(Listing->ItemId);
		W.WriteI32(Listing->Quantity);
		W.WriteI32(Listing->Wear);
		W.WriteBool(Listing->Mark.IsSet());
		if (Listing->Mark.IsSet())
		{
			DAItemProvenancePersistence::Write(W, Listing->Mark);
		}
		W.WriteI64(Listing->UnitPrice);
		W.WriteU64(ToBits(Listing->HoursLeft));
		W.WriteBool(Listing->bSpoilsAtEnd);
	}
	W.WriteI32(SavedClaims.Num());
	for (const FSavedClaim& Claim : SavedClaims)
	{
		W.WriteName(Claim.Town);
		WriteTrader(W, Claim.Trader);
		W.WriteI64(Claim.Claims->Coins);
		W.WriteI32(Claim.Claims->Items.Num());
		for (const FDAMarketClaimItem& Item : Claim.Claims->Items)
		{
			W.WriteName(Item.ItemId);
			W.WriteI64(Item.Count);
			W.WriteI32(Item.Wear);
			W.WriteI32(Item.Marks.Num());
			for (const FDAItemProvenance& Mark : Item.Marks)
			{
				DAItemProvenancePersistence::Write(W, Mark);
			}
		}
	}
	OutData = W.GetBuffer();
}

bool FDAStallMarket::Read(uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError)
{
	using namespace DAStallMarketPrivate;
	auto Fail = [&OutError](const TCHAR* Reason)
	{
		OutError = Reason;
		return false;
	};
	if (SavedVersion < 1 || SavedVersion > SectionVersion)
	{
		return Fail(TEXT("stall section is from an unknown version"));
	}
	// Version 1 is from before items had wear: everything in it is as new. Up to version 2 nothing has a mark.
	const bool bHasWear = SavedVersion >= 2;
	const bool bHasMarks = SavedVersion >= 3;
	const int32 WearBytes = bHasWear ? 4 : 0;
	FDASaveReader R(Data);
	auto ReadWear = [&R, bHasWear](int32& OutWear)
	{
		OutWear = 0;
		return !bHasWear || R.ReadI32(OutWear);
	};
	auto ReadMark = [&R, bHasMarks](FDAItemProvenance& OutMark)
	{
		bool bMarked = false;
		return !bHasMarks || (R.ReadBool(bMarked) && (!bMarked || DAItemProvenancePersistence::Read(R, OutMark)));
	};
	auto ReadMarks = [&R, bHasMarks](TArray<FDAItemProvenance>& OutMarks)
	{
		int32 NumMarks = 0;
		if (bHasMarks && !R.ReadCount(NumMarks, DAItemProvenancePersistence::MinBytes))
		{
			return false;
		}
		for (int32 MarkIndex = 0; MarkIndex < NumMarks; ++MarkIndex)
		{
			if (!DAItemProvenancePersistence::Read(R, OutMarks.AddDefaulted_GetRef()))
			{
				return false;
			}
		}
		return true;
	};
	int64 SavedNextId = 0;
	int32 NumSaved = 0;
	// Smallest listing: three names, a kind and a string (4-byte lengths), and the numbers.
	if (!R.ReadI64(SavedNextId) || SavedNextId < 1 || !R.ReadCount(NumSaved, 8 + 4 + 1 + 4 + 4 + 4 + 4 + 4 + 8 + 8 + 1 + WearBytes + (bHasMarks ? 1 : 0)) || NumSaved > MaxSavedListings)
	{
		return Fail(TEXT("stall section header is bad"));
	}
	TMap<int64, FDAStallListing> ReadListings;
	for (int32 Index = 0; Index < NumSaved; ++Index)
	{
		FDAStallListing L;
		uint64 HourBits = 0;
		if (!R.ReadI64(L.ListingId) || !R.ReadName(L.Town) || !ReadTrader(R, L.Seller) || !R.ReadString(L.SellerName) || !R.ReadI32(L.Stall)
			|| !R.ReadName(L.ItemId) || !R.ReadI32(L.Quantity) || !ReadWear(L.Wear) || !ReadMark(L.Mark) || !R.ReadI64(L.UnitPrice) || !R.ReadU64(HourBits) || !R.ReadBool(L.bSpoilsAtEnd))
		{
			return Fail(TEXT("a stall listing is cut short or has a bad seller or mark"));
		}
		L.HoursLeft = FromBits(HourBits);
		if (L.ListingId < 1 || L.ListingId >= SavedNextId || ReadListings.Contains(L.ListingId) || L.Town.IsNone() || L.ItemId.IsNone()
			|| L.Stall < 0 || L.Stall > MaxStallNumber || L.Quantity <= 0 || L.Quantity > FDAStallRules::HardMaxQuantity || L.Wear < 0 || (L.Mark.IsSet() && L.Quantity != 1)
			|| L.UnitPrice <= 0 || L.UnitPrice > FDAStallRules::HardMaxUnitPrice || !FMath::IsFinite(L.HoursLeft) || L.HoursLeft < 0.0
			|| L.SellerName.Len() > MaxSellerNameLength)
		{
			return Fail(TEXT("a stall listing has bad values"));
		}
		ReadListings.Add(L.ListingId, L);
	}
	int32 NumClaims = 0;
	if (!R.ReadCount(NumClaims, 4 + 1 + 4 + 8 + 4) || NumClaims > MaxSavedClaims)
	{
		return Fail(TEXT("the count of waiting goods is bad"));
	}
	TMap<FName, TMap<FDATraderId, FDAMarketClaims>> ReadWaiting;
	for (int32 Index = 0; Index < NumClaims; ++Index)
	{
		FName Town;
		FDATraderId Trader;
		FDAMarketClaims Claims;
		int32 NumItems = 0;
		if (!R.ReadName(Town) || !ReadTrader(R, Trader) || !R.ReadI64(Claims.Coins) || !R.ReadCount(NumItems, 4 + 8 + WearBytes + (bHasMarks ? 4 : 0)) || NumItems > MaxSavedItemsPerClaim)
		{
			return Fail(TEXT("waiting goods are cut short or have a bad owner"));
		}
		TMap<FDATraderId, FDAMarketClaims>& Here = ReadWaiting.FindOrAdd(Town);
		if (Town.IsNone() || Claims.Coins < 0 || Here.Contains(Trader))
		{
			return Fail(TEXT("waiting goods have bad values"));
		}
		for (int32 ItemIndex = 0; ItemIndex < NumItems; ++ItemIndex)
		{
			FName ItemId;
			int64 Count = 0;
			int32 Wear = 0;
			TArray<FDAItemProvenance> Marks;
			if (!R.ReadName(ItemId) || !R.ReadI64(Count) || !ReadWear(Wear) || !ReadMarks(Marks) || ItemId.IsNone() || Count <= 0 || Wear < 0 || Marks.Num() > Count)
			{
				return Fail(TEXT("waiting goods hold a bad item"));
			}
			Claims.AddItem(ItemId, Count, Marks, Wear);
		}
		Here.Add(Trader, MoveTemp(Claims));
	}
	if (!R.IsAtEnd())
	{
		return Fail(TEXT("stall section has extra bytes"));
	}
	Listings = MoveTemp(ReadListings);
	Waiting = MoveTemp(ReadWaiting);
	NextListingId = SavedNextId;
	return true;
}

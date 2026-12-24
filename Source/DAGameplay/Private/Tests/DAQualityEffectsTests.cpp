// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// What craft quality changes (FDAQualityEffects), and that merchants and markets hand a marked item on as the same item.
// The damage calculation and the swing need a running world, so only the numbers they use are covered here.
// Run: filter "DA.Gameplay.Items.QualityEffects".

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Crafting/DACraftingSettings.h"
#include "Crafting/DAQualityEffects.h"
#include "Economy/DACoinPurse.h"
#include "Items/DAEquipment.h"
#include "Items/DAEquipmentTags.h"
#include "Items/DAInventory.h"
#include "Items/DAItemDefinition.h"
#include "Items/DAItemProvenance.h"
#include "Items/DARepair.h"
#include "Market/DAMarketAccount.h"
#include "Market/DARegionalMarket.h"
#include "Merchant/DAMerchantLogic.h"
#include "Merchant/DAMerchantPersistence.h"
#include "Misc/Guid.h"
#include "Persistence/DASaveCodec.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

// The tests sit inside the namespace, not behind a using-directive, so a unity build cannot mix up helper names.
namespace DAQualityEffectsTests
{
	constexpr EAutomationTestFlags QualityTestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	const FName Sword(TEXT("Item_QualityTest_Sword"));
	const FName Helm(TEXT("Item_QualityTest_Helm"));
	const FName Mail(TEXT("Item_QualityTest_Mail"));
	const FName Iron(TEXT("Item_QualityTest_Iron"));

	class FQualityCatalog : public FDAItemCatalog
	{
	public:
		FQualityCatalog()
		{
			Package.Reset(CreatePackage(*FString::Printf(TEXT("/Temp/DAQualityTest_%s"), *FGuid::NewGuid().ToString(EGuidFormats::Digits))));
			Package->SetFlags(RF_Transient);
			UDAItemDefinition* SwordDef = Add(Sword, 1);
			SwordDef->EquipSlot = DAEquipmentTags::Equip_Slot_MainHand;
			SwordDef->MaxDurability = 100;
			SwordDef->RepairMaterials = { FDAItemAmount(Iron, 4) };
			UDAItemDefinition* HelmDef = Add(Helm, 1);
			HelmDef->EquipSlot = DAEquipmentTags::Equip_Slot_Head;
			HelmDef->ArmourClass = EDAArmourClass::Mail;
			UDAItemDefinition* MailDef = Add(Mail, 1);
			MailDef->EquipSlot = DAEquipmentTags::Equip_Slot_Chest;
			MailDef->ArmourClass = EDAArmourClass::Mail;
			Add(Iron, 20);
		}

		virtual const UDAItemDefinition* FindItemDefinition(FName ItemId) const override
		{
			const TStrongObjectPtr<UDAItemDefinition>* Found = Items.Find(ItemId);
			return Found ? Found->Get() : nullptr;
		}

		virtual const UDARecipeDefinition* FindRecipeDefinition(FName RecipeId) const override { return nullptr; }

	private:
		UDAItemDefinition* Add(FName ItemId, int32 MaxStack)
		{
			UDAItemDefinition* Def = NewObject<UDAItemDefinition>(Package.Get(), ItemId, RF_Transient);
			Def->MaxStack = MaxStack;
			Items.Add(ItemId, TStrongObjectPtr<UDAItemDefinition>(Def));
			return Def;
		}

		TStrongObjectPtr<UPackage> Package;
		TMap<FName, TStrongObjectPtr<UDAItemDefinition>> Items;
	};

	FDAItemProvenance MakeMark(EDACraftQualityTier Quality)
	{
		return FDAItemProvenanceRules::MakeCraftStamp(TEXT("Edda"), TEXT("steam_1"), TEXT("Region_OldMill"), Quality, 1000);
	}

	FDAInventorySlot MarkedSword(const FDAItemProvenance& Mark, int32 Wear = 0)
	{
		FDAInventorySlot Slot(Sword, 1, Wear);
		Slot.Provenance = Mark;
		return Slot;
	}

	FDAInventory MakeBag(int32 NumSlots)
	{
		FDAInventory Bag;
		Bag.Initialize(NumSlots, 0.f);
		return Bag;
	}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAQualityMultiplierTest, "DA.Gameplay.Items.QualityEffects.Multipliers", QualityTestFlags)
bool FDAQualityMultiplierTest::RunTest(const FString& Parameters)
{
	FDAQualityEffects Effects;
	Effects.WeaponDamage = FDAQualityCurve(0.5f, 1.f, 1.25f, 2.f);
	Effects.Durability = Effects.WeaponDamage;
	Effects.Price = FDAQualityCurve(0.5f, 1.f, 1.5f, 1.1f);

	TestEqual(TEXT("Crude"), Effects.Multiplier(Effects.WeaponDamage, MakeMark(EDACraftQualityTier::Crude)), 0.5f);
	TestEqual(TEXT("Masterwork"), Effects.Multiplier(Effects.WeaponDamage, MakeMark(EDACraftQualityTier::Masterwork)), 2.f);
	TestEqual(TEXT("No mark"), Effects.Multiplier(Effects.WeaponDamage, FDAItemProvenance()), 1.f);
	FDAItemProvenance Unrated = MakeMark(EDACraftQualityTier::Masterwork);
	Unrated.bRated = false;
	TestEqual(TEXT("A mark made with rolls off says nothing about quality"), Effects.Multiplier(Effects.WeaponDamage, Unrated), 1.f);

	const FDAItemProvenance Fine = MakeMark(EDACraftQualityTier::Fine);
	TestEqual(TEXT("Durability scales"), Effects.MaxDurability(100, Fine), 125);
	TestEqual(TEXT("What never wears still doesn't"), Effects.MaxDurability(0, Fine), 0);
	TestEqual(TEXT("Never down to nothing"), Effects.MaxDurability(1, MakeMark(EDACraftQualityTier::Crude)), 1);

	TestEqual(TEXT("Traders pay rounded down"), Effects.PriceToPay(5, Fine), int64(7));
	TestEqual(TEXT("Traders ask rounded up"), Effects.PriceToAsk(5, Fine), int64(8));
	TestEqual(TEXT("A whole price isn't pushed up by rounding"), Effects.PriceToAsk(10, MakeMark(EDACraftQualityTier::Masterwork)), int64(11));
	TestEqual(TEXT("Not traded stays not traded"), Effects.PriceToAsk(0, Fine), int64(0));

	Effects.WeaponDamage.Masterwork = -3.f;
	TestTrue(TEXT("A bad setting never gives zero or less"), Effects.Multiplier(Effects.WeaponDamage, MakeMark(EDACraftQualityTier::Masterwork)) > 0.f);
	Effects.bEnabled = false;
	TestEqual(TEXT("Switched off"), Effects.MaxDurability(100, Fine), 100);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAQualityTraderMarkTest, "DA.Gameplay.Items.QualityEffects.TradersStripTheMaker", QualityTestFlags)
bool FDAQualityTraderMarkTest::RunTest(const FString& Parameters)
{
	FDAItemProvenance Mark = MakeMark(EDACraftQualityTier::Fine);
	FDAProvenanceEvent& Taken = Mark.History.AddDefaulted_GetRef();
	Taken.Kind = EDAProvenanceEventKind::TakenFromFallen;
	Taken.ActorName = TEXT("Wulf");

	FDAMakersMarkRules Rules;
	Rules.bTradersStripMarks = true;
	const FDAItemProvenance Stripped = FDAItemProvenanceRules::SoldOnByTrader(Mark, Rules);
	TestTrue(TEXT("Maker, account, place, date and history are gone"), Stripped.MakerName.IsEmpty() && Stripped.MakerKey.IsEmpty()
		&& Stripped.Origin.IsNone() && Stripped.CraftedAtUnixSeconds == 0 && Stripped.History.IsEmpty());
	TestTrue(TEXT("Still the same item"), Stripped.IsSet() && Stripped.InstanceId == Mark.InstanceId);
	TestTrue(TEXT("Still of its quality"), Stripped.bRated && Stripped.Quality == EDACraftQualityTier::Fine);
	const FDAQualityEffects Effects;
	TestEqual(TEXT("Worth the same"), Effects.PriceToAsk(100, Stripped), Effects.PriceToAsk(100, Mark));
	TestFalse(TEXT("An unmarked item stays unmarked"), FDAItemProvenanceRules::SoldOnByTrader(FDAItemProvenance(), Rules).IsSet());

	Rules.bTradersStripMarks = false;
	TestTrue(TEXT("Switched off, the whole mark stays"), FDAItemProvenanceRules::SoldOnByTrader(Mark, Rules) == Mark);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAQualityTableTest, "DA.Gameplay.Items.QualityEffects.TableReplacesTheSettings", QualityTestFlags)
bool FDAQualityTableTest::RunTest(const FString& Parameters)
{
	const TStrongObjectPtr<UDACraftingSettings> Settings(NewObject<UDACraftingSettings>(GetTransientPackage(), NAME_None, RF_Transient));
	Settings->QualityTable.Reset();
	Settings->QualityEffects.Price.Fine = 1.5f;
	TestEqual(TEXT("No table: the values in the settings"), Settings->ResolveQualityEffects().Price.Fine, 1.5f);

	const TStrongObjectPtr<UDAQualityEffectsTable> Table(NewObject<UDAQualityEffectsTable>(GetTransientPackage(), NAME_None, RF_Transient));
	Table->Effects.Price.Fine = 3.f;
	Settings->QualityTable = Table.Get();
	TestEqual(TEXT("The table's values"), Settings->ResolveQualityEffects().Price.Fine, 3.f);
	Table->Effects.Price.Fine = 4.f;
	TestEqual(TEXT("An edit counts at once"), Settings->ResolveQualityEffects().Price.Fine, 4.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAQualityArmourTest, "DA.Gameplay.Items.QualityEffects.ArmourIsAveragedOverTheBody", QualityTestFlags)
bool FDAQualityArmourTest::RunTest(const FString& Parameters)
{
	const FQualityCatalog Catalog;
	const FDAEquipmentLayout Layout = FDAEquipmentLayout::MakeDefault();
	FDAQualityEffects Effects;
	Effects.ArmourResistance = FDAQualityCurve(0.5f, 1.f, 1.5f, 2.f);

	FDAEquipment Worn;
	Worn.Initialize(Layout);
	TestEqual(TEXT("Nothing worn"), Worn.GetArmourResistance(Catalog, Layout, Effects), 1.f);

	auto Wear = [&](FName ItemId, int32 EquipSlot, EDACraftQualityTier Quality)
	{
		FDAInventory Bag = MakeBag(1);
		FDAInventorySlot Item(ItemId, 1);
		Item.Provenance = MakeMark(Quality);
		Bag.AddStack(Catalog, Item);
		TestEqual(TEXT("Worn"), Worn.EquipFromInventory(Catalog, Layout, Bag, 0, EquipSlot), EDAEquipmentResult::Success);
	};
	Wear(Helm, 0, EDACraftQualityTier::Masterwork);
	TestTrue(TEXT("One masterwork of five pieces"), FMath::IsNearlyEqual(Worn.GetArmourResistance(Catalog, Layout, Effects), 1.2f, 1.e-4f));
	Wear(Mail, 1, EDACraftQualityTier::Crude);
	TestTrue(TEXT("A crude one pulls it down"), FMath::IsNearlyEqual(Worn.GetArmourResistance(Catalog, Layout, Effects), 1.1f, 1.e-4f));
	Wear(Sword, 5, EDACraftQualityTier::Masterwork);
	TestTrue(TEXT("A sword is not armour"), FMath::IsNearlyEqual(Worn.GetArmourResistance(Catalog, Layout, Effects), 1.1f, 1.e-4f));
	Effects.bEnabled = false;
	TestEqual(TEXT("Switched off"), Worn.GetArmourResistance(Catalog, Layout, Effects), 1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAQualityRepairTest, "DA.Gameplay.Items.QualityEffects.RepairRestoresTheWholeItem", QualityTestFlags)
bool FDAQualityRepairTest::RunTest(const FString& Parameters)
{
	const FQualityCatalog Catalog;
	const FDARepairTuning Tuning;
	const FDAItemProvenance Mark = MakeMark(EDACraftQualityTier::Masterwork);
	const int32 Max = FDAQualityEffects::Get().MaxDurability(100, Mark);

	FDARepairQuote Marked;
	FDARepairQuote Plain;
	TestEqual(TEXT("Marked quotes"), FDARepairRules::Quote(Catalog, Sword, Max, 1, Tuning, Marked, &Mark), EDARepairResult::Success);
	TestEqual(TEXT("Plain quotes"), FDARepairRules::Quote(Catalog, Sword, 100, 1, Tuning, Plain), EDARepairResult::Success);
	TestEqual(TEXT("All of the marked one's durability"), Marked.Points, Max);
	TestEqual(TEXT("All of the plain one's"), Plain.Points, 100);
	TestTrue(TEXT("Broken to new costs the same materials"), Marked.Materials.Num() == 1 && Plain.Materials.Num() == 1 && Marked.Materials[0].Count == Plain.Materials[0].Count);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAQualityMerchantTest, "DA.Gameplay.Items.QualityEffects.MerchantKeepsTheCopy", QualityTestFlags)
bool FDAQualityMerchantTest::RunTest(const FString& Parameters)
{
	const FQualityCatalog Catalog;
	const FDAQualityEffects& Effects = FDAQualityEffects::Get();
	FDAMerchantPurseRules Rules;
	Rules.StartingCoins = 1000;
	const TArray<FDAMerchantLine> Lines = { FDAMerchantLine(Sword, 20, 45, 1, 3, 2, 1.f) };
	FDAMerchantState Merchant = FDAMerchantLogic::MakeInitial(Lines, Rules);

	const FDAItemProvenance Mark = MakeMark(EDACraftQualityTier::Masterwork);
	FDAInventory Bag = MakeBag(4);
	Bag.AddStack(Catalog, MarkedSword(Mark));
	int64 Coins = 1000;
	int64 Total = 0;
	const int64 Pays = Effects.PriceToPay(20, Mark);
	const int64 Asks = Effects.PriceToAsk(45, Mark);

	TestEqual(TEXT("A plain sale never takes the marked one"),
		FDAMerchantLogic::PlayerSells(Catalog, Rules, Merchant, 0, 1, 20, Bag, Coins, 100000, Total), EDAMerchantResult::MissingItems);
	TestEqual(TEXT("The plain price is not its price"),
		FDAMerchantLogic::PlayerSells(Catalog, Rules, Merchant, 0, 1, Pays + 1, Bag, Coins, 100000, Total, Mark.InstanceId), EDAMerchantResult::PriceChanged);
	TestEqual(TEXT("One at a time"),
		FDAMerchantLogic::PlayerSells(Catalog, Rules, Merchant, 0, 2, Pays, Bag, Coins, 100000, Total, Mark.InstanceId), EDAMerchantResult::BadCount);
	TestEqual(TEXT("Sells"), FDAMerchantLogic::PlayerSells(Catalog, Rules, Merchant, 0, 1, Pays, Bag, Coins, 100000, Total, Mark.InstanceId), EDAMerchantResult::Ok);
	TestEqual(TEXT("At the price for its quality"), Coins, 1000 + Pays);
	TestEqual(TEXT("Gone from the bag"), Bag.CountItem(Sword), 0);
	TestEqual(TEXT("Two on the shelf"), Merchant.Lines[0].Stock, 2);
	TestEqual(TEXT("One of them plain"), Merchant.Lines[0].GetPlainStock(), 1);

	// Saved and loaded, with the version before marks still readable.
	TMap<FString, FDAMerchantState> Merchants;
	Merchants.Add(TEXT("Map.Store"), Merchant);
	TArray<uint8> Bytes;
	DAMerchantPersistence::Write(Merchants, Bytes);
	TMap<FString, FDAMerchantState> Loaded;
	FString Error;
	if (!TestTrue(*FString::Printf(TEXT("Reads back (%s)"), *Error), DAMerchantPersistence::Read(DAMerchantPersistence::SectionVersion, Bytes, Loaded, Error)))
	{
		return false;
	}
	FDAMerchantState Reopened = FDAMerchantLogic::MakeInitial(Lines, Rules);
	int32 Dropped = 0;
	FDAMerchantLogic::ApplySaved(Reopened, Loaded.FindChecked(TEXT("Map.Store")), Dropped);
	TestTrue(TEXT("The mark is on the shelf after a restart"), Reopened.Lines[0].FindMark(Mark.InstanceId) && *Reopened.Lines[0].FindMark(Mark.InstanceId) == Mark);

	FDASaveWriter Old;
	Old.WriteU32(1);
	Old.WriteString(TEXT("Map.Store"));
	Old.WriteI64(77);
	Old.WriteFloat(0.f);
	Old.WriteU32(1);
	Old.WriteName(Sword);
	Old.WriteI32(2);
	Old.WriteFloat(0.5f);
	TestTrue(TEXT("Version 1 still reads"), DAMerchantPersistence::Read(1, Old.GetBuffer(), Loaded, Error));
	TestTrue(TEXT("...as plain goods"), Loaded.Contains(TEXT("Map.Store")) && Loaded[TEXT("Map.Store")].Lines[0].GetPlainStock() == 2);

	FDAMerchantLogic::AdvanceTime(Reopened, Rules, 24.0);
	TestEqual(TEXT("Restocking counts plain goods only"), Reopened.Lines[0].GetPlainStock(), 2);

	// Back out again: plain requests leave it, its own request returns the same item and always at a loss.
	const int64 BeforePlain = Coins;
	TestEqual(TEXT("No three plain ones"), FDAMerchantLogic::PlayerBuys(Catalog, Rules, Reopened, 0, 3, 45, Bag, Coins, Total), EDAMerchantResult::OutOfStock);
	TestEqual(TEXT("Nothing paid"), Coins, BeforePlain);
	TestEqual(TEXT("Buys"), FDAMerchantLogic::PlayerBuys(Catalog, Rules, Reopened, 0, 1, Asks, Bag, Coins, Total, Mark.InstanceId), EDAMerchantResult::Ok);
	const int32 Held = Bag.FindMarkedCopy(Sword, Mark.InstanceId);
	TestTrue(TEXT("The very same item, under the mark a trader leaves"), Held != INDEX_NONE && Bag.Slots[Held].Provenance == FDAItemProvenanceRules::SoldOnByTrader(Mark));
	TestEqual(TEXT("Its quality still counts"), Effects.PriceToPay(20, FDAItemProvenanceRules::SoldOnByTrader(Mark)), Pays);
	TestTrue(TEXT("Selling and buying back costs coin"), Coins < 1000);
	TestEqual(TEXT("It can't be bought twice"), FDAMerchantLogic::PlayerBuys(Catalog, Rules, Reopened, 0, 1, Asks, Bag, Coins, Total, Mark.InstanceId), EDAMerchantResult::OutOfStock);

	FDAInventory WornBag = MakeBag(1);
	WornBag.AddStack(Catalog, MarkedSword(Mark, 5));
	TestEqual(TEXT("A worn one is still refused"),
		FDAMerchantLogic::PlayerSells(Catalog, Rules, Reopened, 0, 1, Pays, WornBag, Coins, 100000, Total, Mark.InstanceId), EDAMerchantResult::MissingItems);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAQualityMarketTest, "DA.Gameplay.Items.QualityEffects.MarketKeepsTheMark", QualityTestFlags)
bool FDAQualityMarketTest::RunTest(const FString& Parameters)
{
	const FQualityCatalog Catalog;
	FDAMarketTuning Tuning;
	Tuning.ListingFeeBasisPoints = 0;
	Tuning.SalesTaxBasisPoints = 0;
	FDARegionalMarket Market;
	Market.Initialize(TEXT("Region_QualityTest"), Tuning);

	const FDAItemProvenance Fine = MakeMark(EDACraftQualityTier::Fine);
	const FDAItemProvenance Master = MakeMark(EDACraftQualityTier::Masterwork);
	FDAInventory SellerBag = MakeBag(6);
	SellerBag.AddStack(Catalog, MarkedSword(Master));
	SellerBag.AddStack(Catalog, MarkedSword(Fine));
	SellerBag.AddItem(Catalog, Sword, 1);
	FDACoinPurse SellerPurse(0);
	FDAInventoryMarketAccount Seller(FDATraderId::Player(TEXT("Seller")), SellerBag, SellerPurse, Catalog);
	FDAInventory BuyerBag = MakeBag(6);
	FDACoinPurse BuyerPurse(1000);
	FDAInventoryMarketAccount Buyer(FDATraderId::Player(TEXT("Buyer")), BuyerBag, BuyerPurse, Catalog);

	FDAMarketOrderRequest Sell;
	Sell.ItemId = Sword;
	Sell.Side = EDAMarketSide::Sell;
	Sell.UnitPrice = 10;
	Sell.Quantity = 3;
	const FDAMarketPlaceResult Listed = Market.PlaceOrder(Catalog, Seller, Sell);
	TestTrue(TEXT("Listed"), Listed.Succeeded());

	FDAMarketOrderRequest Buy = Sell;
	Buy.Side = EDAMarketSide::Buy;
	Buy.Quantity = 2;
	TestTrue(TEXT("Two bought"), Market.PlaceOrder(Catalog, Buyer, Buy).Succeeded());
	FString Error;
	TestTrue(*FString::Printf(TEXT("Consistent (%s)"), *Error), Market.CheckInvariants(&Error));

	// One mark waits in the buyer's claims, one is still in the sell order: both must survive a restart.
	FDASaveCodec Codec;
	FDAWorldSaveRecord World;
	TestTrue(TEXT("Exports"), Market.ExportSaveRecord(World.Markets.AddDefaulted_GetRef(), nullptr, nullptr, &Error));
	FDAWorldSaveRecord LoadedWorld;
	TestTrue(TEXT("Decodes"), Codec.DecodeWorld(Codec.EncodeWorld(World), LoadedWorld, Error) == EDASaveLoadResult::Success);
	TestTrue(TEXT("The marks section is taken in, not carried"), LoadedWorld.Sections.IsEmpty());
	FDARegionalMarket Reloaded;
	if (!TestEqual(TEXT("One market"), LoadedWorld.Markets.Num(), 1)
		|| !TestTrue(*FString::Printf(TEXT("Imports (%s)"), *Error), FDARegionalMarket::ImportSaveRecord(LoadedWorld.Markets[0], Tuning, Reloaded, &Error)))
	{
		return false;
	}

	TestTrue(TEXT("Buyer collects"), Reloaded.Collect(Buyer).Result == EDAMarketResult::Success);
	TestEqual(TEXT("Two swords"), BuyerBag.CountItem(Sword), 2);
	TestEqual(TEXT("The plain one went first"), BuyerBag.CountPlainItem(Sword), 1);
	const int32 FineSlot = BuyerBag.FindMarkedCopy(Sword, Fine.InstanceId);
	TestTrue(TEXT("Then the fine one, mark and all"), FineSlot != INDEX_NONE && BuyerBag.Slots[FineSlot].Provenance == Fine);

	TestTrue(TEXT("Seller takes the rest down"), Reloaded.CancelOrder(FDATraderId::Player(TEXT("Seller")), Listed.OrderId) == EDAMarketResult::Success);
	TestTrue(TEXT("Seller collects"), Reloaded.Collect(Seller).Result == EDAMarketResult::Success);
	TestTrue(TEXT("Their masterwork is back"), SellerBag.FindMarkedCopy(Sword, Master.InstanceId) != INDEX_NONE);
	TestEqual(TEXT("And only that"), SellerBag.CountItem(Sword), 1);

	// Selling straight into a waiting buy order.
	Buy.Quantity = 1;
	TestTrue(TEXT("Buyer waits"), Reloaded.PlaceOrder(Catalog, Buyer, Buy).Succeeded());
	Sell.Quantity = 1;
	TestTrue(TEXT("Seller fills it"), Reloaded.PlaceOrder(Catalog, Seller, Sell).Succeeded());
	Reloaded.Collect(Buyer);
	TestTrue(TEXT("The masterwork changed hands"), BuyerBag.FindMarkedCopy(Sword, Master.InstanceId) != INDEX_NONE);
	TestTrue(*FString::Printf(TEXT("Still consistent (%s)"), *Error), Reloaded.CheckInvariants(&Error));
	return true;
}
}

#endif // WITH_DEV_AUTOMATION_TESTS

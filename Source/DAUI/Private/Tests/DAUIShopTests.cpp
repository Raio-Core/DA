// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for the words and button rules of the trade section in the talk window. No world or widget.
// Run: UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.UI.Shop;Quit" -unattended -nullrhi -nosound
//
// Everything here is qualified with DAUIShopTests:: (no using-directive) so this file is safe in a unity build.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DAUIShopLogic.h"

namespace DAUIShopTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	FDAShopEntry Entry(int32 ForSale, int64 SellPrice, int32 Wanted, int64 BuyPrice, int32 PlayerHas)
	{
		FDAShopEntry E;
		E.ItemId = TEXT("Item_Plank");
		E.ForSale = ForSale;
		E.SellPrice = SellPrice;
		E.Wanted = Wanted;
		E.BuyPrice = BuyPrice;
		E.PlayerHas = PlayerHas;
		return E;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIShopWordsTest, "DA.UI.Shop.Words", DAUIShopTests::TestFlags)
bool FDAUIShopWordsTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Clock"), DAUIShopLogic::Clock(6.5f).ToString(), FString(TEXT("06:30")));
	TestEqual(TEXT("Clock wraps"), DAUIShopLogic::Clock(25.f).ToString(), FString(TEXT("01:00")));

	FDAShopView View;
	View.OpenHour = 6.f;
	View.CloseHour = 21.f;
	View.bOpen = true;
	TestEqual(TEXT("Open hours"), DAUIShopLogic::Hours(View).ToString(), FString(TEXT("Open 06:00 to 21:00")));
	View.bOpen = false;
	TestEqual(TEXT("Shut"), DAUIShopLogic::Hours(View).ToString(), FString(TEXT("Shut. Opens at 06:00")));
	View.CloseHour = 6.f;
	TestEqual(TEXT("Always open"), DAUIShopLogic::Hours(View).ToString(), FString(TEXT("Open day and night")));

	TestTrue(TEXT("Nothing for sale says nothing"), DAUIShopLogic::ForSale(DAUIShopTests::Entry(0, 0, 0, 0, 0)).IsEmpty());
	TestFalse(TEXT("Something for sale says so"), DAUIShopLogic::ForSale(DAUIShopTests::Entry(3, 14, 0, 0, 0)).IsEmpty());
	TestTrue(TEXT("Wanting nothing says nothing"), DAUIShopLogic::Wanted(DAUIShopTests::Entry(3, 14, 0, 0, 0)).IsEmpty());
	TestFalse(TEXT("Wanting something says so"), DAUIShopLogic::Wanted(DAUIShopTests::Entry(0, 0, 4, 5, 1)).IsEmpty());

	for (int32 R = 0; R <= static_cast<int32>(EDAShopResult::HaggleTooSoon); ++R)
	{
		TestFalse(*FString::Printf(TEXT("Result %d has words"), R), DAUIShopLogic::Result(static_cast<EDAShopResult>(R)).IsEmpty());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIShopButtonsTest, "DA.UI.Shop.Buttons", DAUIShopTests::TestFlags)
bool FDAUIShopButtonsTest::RunTest(const FString& Parameters)
{
	FDAShopView View;
	View.bOpen = true;
	View.ShopCoins = 100;
	TestTrue(TEXT("Buy what is for sale"), DAUIShopLogic::CanBuy(View, DAUIShopTests::Entry(3, 14, 0, 0, 0)));
	TestFalse(TEXT("Nothing to buy"), DAUIShopLogic::CanBuy(View, DAUIShopTests::Entry(0, 0, 4, 5, 1)));
	TestTrue(TEXT("Sell what they want and you carry"), DAUIShopLogic::CanSell(View, DAUIShopTests::Entry(0, 0, 4, 5, 1)));
	TestFalse(TEXT("Cannot sell what you lack"), DAUIShopLogic::CanSell(View, DAUIShopTests::Entry(0, 0, 4, 5, 0)));
	View.ShopCoins = 4;
	TestFalse(TEXT("Cannot sell to a shop that cannot pay"), DAUIShopLogic::CanSell(View, DAUIShopTests::Entry(0, 0, 4, 5, 1)));
	View.ShopCoins = 100;
	View.bOpen = false;
	TestFalse(TEXT("Shut: no buying"), DAUIShopLogic::CanBuy(View, DAUIShopTests::Entry(3, 14, 0, 0, 0)));
	TestFalse(TEXT("Shut: no selling"), DAUIShopLogic::CanSell(View, DAUIShopTests::Entry(0, 0, 4, 5, 1)));
	return true;
}

#endif

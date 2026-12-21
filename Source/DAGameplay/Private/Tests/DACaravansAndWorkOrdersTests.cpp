// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Misc/AutomationTest.h"
#include "Economy/DACaravansAndWorkOrders.h"
#include "Math/RandomStream.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACaravanTransitTest, "DA.Gameplay.Economy.CaravanTransitAndAmbush",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDACaravanTransitTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("3 guards reduce 0.60 threat to 0.15"),
		FDACaravanAndWorkOrderLogic::ComputeEffectiveAmbushChance(0.60f, 3), 0.15f);

	FDACaravanContract SafeCaravan;
	SafeCaravan.CargoValueCoin = 200;
	SafeCaravan.GuardCount = 4;
	FRandomStream Stream(5);
	int64 Payout = 0;
	TestTrue(TEXT("Caravan completes on 1.0 step"),
		FDACaravanAndWorkOrderLogic::AdvanceCaravan(SafeCaravan, 1.0f, 0.2f, Stream, Payout));
	TestTrue(TEXT("Safe caravan marked completed"), SafeCaravan.bCompleted);
	TestEqual(TEXT("Safe caravan pays cargo + 15% margin"), Payout, static_cast<int64>(230));

	FDACaravanContract RiskyCaravan;
	RiskyCaravan.CargoValueCoin = 200;
	RiskyCaravan.GuardCount = 0;
	int64 Salvage = 0;
	TestTrue(TEXT("High threat unguarded caravan is ambushed"),
		FDACaravanAndWorkOrderLogic::AdvanceCaravan(RiskyCaravan, 0.2f, 1.0f, Stream, Salvage));
	TestTrue(TEXT("Ambushed flag set"), RiskyCaravan.bAmbushed);
	TestEqual(TEXT("Ambush salvage is 50% of cargo"), Salvage, static_cast<int64>(100));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPlayerWorkOrderEscrowTest, "DA.Gameplay.Economy.PlayerWorkOrderEscrow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDAPlayerWorkOrderEscrowTest::RunTest(const FString& Parameters)
{
	FDAPlayerWorkOrder Order;
	Order.OrderId = 1;
	Order.IssuerName = TEXT("Aldric");
	Order.ItemId = FName("iron_sword");
	Order.Quantity = 2;
	Order.EscrowedRewardCoin = 80;

	TestFalse(TEXT("Issuer cannot claim own work order"),
		FDACaravanAndWorkOrderLogic::ClaimWorkOrder(Order, TEXT("Aldric")));
	TestTrue(TEXT("Crafter claims open work order"),
		FDACaravanAndWorkOrderLogic::ClaimWorkOrder(Order, TEXT("Mira")));

	int64 Refund = 0;
	TestFalse(TEXT("Cannot cancel claimed order to dupe escrow"),
		FDACaravanAndWorkOrderLogic::CancelWorkOrder(Order, TEXT("Aldric"), Refund));

	int64 Released = 0;
	TestTrue(TEXT("Claiming crafter fulfills order"),
		FDACaravanAndWorkOrderLogic::FulfillWorkOrder(Order, TEXT("Mira"), Released));
	TestEqual(TEXT("Escrowed coin released to crafter"), Released, static_cast<int64>(80));
	return true;
}

#endif

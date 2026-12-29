// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Shops/DAShopSubsystem.h"
#include "DALivelihoodSettings.h"
#include "DALivelihoods.h"
#include "DANpcArchetype.h"
#include "DANpcSimulationSubsystem.h"
#include "DAPlayerState.h"
#include "Economy/DAEconomyJournal.h"
#include "Economy/DAEconomySubsystem.h"
#include "Economy/DAWalletComponent.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Hire/DAHireRules.h"
#include "Interaction/DAServerInteraction.h"
#include "Items/DAInventoryComponent.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Items/DAItemDefinition.h"
#include "Loop/DALoopEvents.h"
#include "Market/DAMarketSubsystem.h"
#include "Renown/DARenownSubsystem.h"
#include "Shops/DAShopComponent.h"
#include "Shops/DAShopLogic.h"
#include "SimulationNpc/DASimulationNpc.h"
#include "SimulationNpc/DASimulationNpcProxySubsystem.h"
#include "TimerManager.h"
#include "World/DAWorldEnvironmentSettings.h"
#include "World/DAWorldTime.h"

UDAShopSubsystem* UDAShopSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDAShopSubsystem>() : nullptr;
}

bool UDAShopSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && World->GetNetMode() != NM_Client;
}

void UDAShopSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	const UDALivelihoodSettings* Settings = GetDefault<UDALivelihoodSettings>();
	if (!Settings->bShopsEnabled)
	{
		return;
	}
	PostLoginHandle = FGameModeEvents::OnGameModePostLoginEvent().AddUObject(this, &UDAShopSubsystem::HandlePostLogin);
	TalkHandle = ADASimulationNpc::OnTalkNative.AddUObject(this, &UDAShopSubsystem::HandleNpcTalk);
	if (Settings->ShopLedgerLogMinutes > 0.f)
	{
		InWorld.GetTimerManager().SetTimer(LedgerTimer, this, &UDAShopSubsystem::LogLedger, Settings->ShopLedgerLogMinutes * 60.f, true);
	}
	if (const AGameStateBase* GameState = InWorld.GetGameState())
	{
		for (APlayerState* PlayerState : GameState->PlayerArray)
		{
			EnsureComponent(PlayerState);
		}
	}
}

void UDAShopSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(LedgerTimer);
	}
	FGameModeEvents::OnGameModePostLoginEvent().Remove(PostLoginHandle);
	ADASimulationNpc::OnTalkNative.Remove(TalkHandle);
	Super::Deinitialize();
}

UDAShopComponent* UDAShopSubsystem::EnsureComponent(APlayerState* PlayerState)
{
	if (!PlayerState)
	{
		return nullptr;
	}
	if (UDAShopComponent* Existing = PlayerState->FindComponentByClass<UDAShopComponent>())
	{
		return Existing;
	}
	UDAShopComponent* Component = NewObject<UDAShopComponent>(PlayerState, TEXT("ShopComponent"));
	Component->SetIsReplicated(true);
	Component->RegisterComponent();
	return Component;
}

void UDAShopSubsystem::HandlePostLogin(AGameModeBase* GameMode, APlayerController* Controller)
{
	if (GameMode && GameMode->GetWorld() == GetWorld())
	{
		EnsureComponent(Controller ? Controller->PlayerState.Get() : nullptr);
	}
}

void UDAShopSubsystem::HandleNpcTalk(ADAPlayerState& Player, FDANpcId Npc)
{
	// The event is global: only this world's players. Non-shopkeepers just talk (the quest system answers that).
	if (Player.GetWorld() == GetWorld() && IsShopkeeper(Npc))
	{
		EnsureComponent(&Player);
		SendFreshView(Player, Npc);
	}
}

bool UDAShopSubsystem::IsShopkeeper(FDANpcId NpcId) const
{
	const UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	const FDANpcRecord* Npc = Sim ? Sim->GetSimulation().FindNpc(NpcId) : nullptr;
	const UDANpcArchetype* Archetype = Npc ? Sim->FindArchetype(Npc->ArchetypeId) : nullptr;
	return Archetype && Archetype->Shop.bKeepsShop;
}

float UDAShopSubsystem::WorldHour() const
{
	const UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	const double Now = Sim ? Sim->GetSimTimeSeconds() : 0.0;
	return FDAWorldTime::Compute(GetDefault<UDAWorldEnvironmentSettings>()->Time, Now).WorldHour;
}

int64 UDAShopSubsystem::MarketPrice(FName Region, FName ItemId) const
{
	if (!GetDefault<UDALivelihoodSettings>()->bShopPricesFollowMarket)
	{
		return 0;
	}
	const UDAMarketSubsystem* Markets = UDAMarketSubsystem::GetServer(this);
	const FDARegionalMarket* Market = Markets ? Markets->FindMarket(Region) : nullptr;
	return Market ? Market->GetItemSummary(ItemId, 0).LastTradePrice : 0;
}

EDAShopResult UDAShopSubsystem::CheckCustomer(ADAPlayerState& Player, const FDANpcRecord& Npc, const UDANpcArchetype*& OutArchetype, bool& bOutFriend, bool bNeedOpen) const
{
	OutArchetype = nullptr;
	bOutFriend = false;
	UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	if (!GetDefault<UDALivelihoodSettings>()->bShopsEnabled || !Sim || !Sim->IsSimulationRunning())
	{
		return EDAShopResult::Disabled;
	}
	if (!Npc.IsAlive())
	{
		return EDAShopResult::NotAlive;
	}
	const UDANpcArchetype* Archetype = Sim->FindArchetype(Npc.ArchetypeId);
	if (!Archetype || !Archetype->Shop.bKeepsShop)
	{
		return EDAShopResult::NotAShop;
	}

	// Face to face: by the body if one is out, else at their home (where the body would stand).
	FVector Where = Npc.HomeLocation;
	if (const UDASimulationNpcProxySubsystem* Proxies = UDASimulationNpcProxySubsystem::Get(this))
	{
		if (const ADASimulationNpc* Body = Proxies->GetProxyActor(Npc.Id))
		{
			Where = Body->GetActorLocation();
		}
	}
	const float Range = GetDefault<UDALivelihoodSettings>()->ShopRangeCm;
	const APawn* Pawn = Player.GetPawn();
	if (Range > 0.f && (!Pawn || FVector::Dist(Pawn->GetActorLocation(), Where) > Range))
	{
		return EDAShopResult::OutOfRange;
	}

	// Grudges: the same memory rule hirelings use, and with the player's lasting person number.
	const FDAPersonRef Customer = Sim->GetPlayerPerson(&Player);
	const FDAHireRules& HireRules = GetDefault<UDALivelihoodSettings>()->Hire;
	if (FDAHireLogic::HoldsGrudge(Npc, Customer, HireRules.GrudgeMinConfidence))
	{
		return EDAShopResult::Refused;
	}
	// What their people think of the customer, whether or not this one ever met them.
	const UDARenownSubsystem* Renown = UDARenownSubsystem::Get(this);
	if (Renown && Renown->IsRefusedTrade(&Player, Npc.FactionId))
	{
		return EDAShopResult::NotWelcome;
	}
	if (bNeedOpen && !FDAShopLogic::IsOpen(Archetype->Shop, WorldHour()))
	{
		return EDAShopResult::Closed;
	}
	OutArchetype = Archetype;
	bOutFriend = FDAHireLogic::WasHelpedBy(Npc, Customer);
	return EDAShopResult::Ok;
}

EDAShopResult UDAShopSubsystem::BuildView(ADAPlayerState& Player, FDANpcId NpcId, FDAShopView& OutView) const
{
	OutView = FDAShopView();
	UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	const FDANpcRecord* Npc = Sim ? Sim->GetSimulation().FindNpc(NpcId) : nullptr;
	if (!Npc)
	{
		return Sim ? EDAShopResult::UnknownNpc : EDAShopResult::Disabled;
	}
	const UDANpcArchetype* Archetype = nullptr;
	bool bFriend = false;
	const EDAShopResult Check = CheckCustomer(Player, *Npc, Archetype, bFriend, /*bNeedOpen*/ false);
	if (Check != EDAShopResult::Ok)
	{
		return Check;
	}
	OutView.Npc = NpcId;
	OutView.NpcTitle = Sim->GetNpcTitle(NpcId);
	OutView.bOpen = FDAShopLogic::IsOpen(Archetype->Shop, WorldHour());
	OutView.OpenHour = Archetype->Shop.OpenHour;
	OutView.CloseHour = Archetype->Shop.CloseHour;
	OutView.bFriend = bFriend;
	OutView.ShopCoins = Archetype->Shop.bBuysFromPlayers ? FDAShopLogic::SpendableCoins(*Archetype, *Npc) : 0;

	// Renown decides only whether they deal with the customer at all (CheckCustomer), never the price.
	const FDAHaggleDeal* Deal = FindDeal(Player, NpcId);
	if (Deal && Deal->HasIntel())
	{
		OutView.IntelSecondsLeft = static_cast<float>(Deal->Until - GetWorld()->GetTimeSeconds());
	}

	const UDAInventoryComponent* Bag = Player.GetInventoryComponent();
	const FName Region = Npc->HomeRegion;
	FDAShopLogic::BuildEntries(*Archetype, *Npc, Bag ? &Bag->GetInventory() : nullptr,
		[this, Region](FName ItemId) { return MarketPrice(Region, ItemId); }, OutView.Entries);
	if (Deal && Deal->HasIntel())
	{
		for (FDAShopEntry& Entry : OutView.Entries)
		{
			if (const FDANpcTradeGood* Good = FDAShopLogic::FindGood(*Archetype, Entry.ItemId))
			{
				Entry.Intel = FDAShopLogic::MakeIntel(*Archetype, *Npc, *Good, MarketPrice(Region, Entry.ItemId), Deal->IntelDepth,
					[this, Region](FName ItemId, FName& OutRegion, int64& OutBid, int64& OutAsk) { BestElsewhere(Region, ItemId, OutRegion, OutBid, OutAsk); });
			}
		}
	}

	if (const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this))
	{
		for (FDAShopEntry& Entry : OutView.Entries)
		{
			if (const UDAItemDefinition* Def = Catalog->FindItemDefinition(Entry.ItemId); Def && !Def->DisplayName.IsEmpty())
			{
				Entry.DisplayName = Def->DisplayName;
			}
		}
	}
	if (!OutView.bOpen)
	{
		// Shut: show what they deal in and the hours, but nothing to buy or sell.
		for (FDAShopEntry& Entry : OutView.Entries)
		{
			Entry.ForSale = 0;
			Entry.SellPrice = 0;
			Entry.Wanted = 0;
			Entry.BuyPrice = 0;
			Entry.CopiesForSale.Reset();
			for (FDAShopCopy& Copy : Entry.PlayerCopies)
			{
				Copy.Price = 0;
			}
		}
		OutView.ShopCoins = 0;
	}
	return EDAShopResult::Ok;
}

const FDAHaggleDeal* UDAShopSubsystem::FindDeal(const ADAPlayerState& Player, FDANpcId Npc) const
{
	UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	return Sim ? HaggleBook.Find(Sim->GetPlayerPerson(&Player), Npc, GetWorld()->GetTimeSeconds()) : nullptr;
}

void UDAShopSubsystem::BestElsewhere(FName Home, FName ItemId, FName& OutRegion, int64& OutBestBid, int64& OutBestAsk) const
{
	OutRegion = NAME_None;
	OutBestBid = 0;
	OutBestAsk = 0;
	const UDAMarketSubsystem* Markets = UDAMarketSubsystem::GetServer(this);
	if (!Markets)
	{
		return;
	}
	FName BidRegion;
	FName AskRegion;
	for (const FName RegionId : Markets->GetRegionIds())
	{
		const FDARegionalMarket* Market = RegionId != Home ? Markets->FindMarket(RegionId) : nullptr;
		if (!Market)
		{
			continue;
		}
		const FDAMarketItemSummary Summary = Market->GetItemSummary(ItemId, 1);
		if (Summary.Bids.Num() > 0 && Summary.Bids[0].UnitPrice > OutBestBid)
		{
			OutBestBid = Summary.Bids[0].UnitPrice;
			BidRegion = RegionId;
		}
		if (Summary.Asks.Num() > 0 && (OutBestAsk == 0 || Summary.Asks[0].UnitPrice < OutBestAsk))
		{
			OutBestAsk = Summary.Asks[0].UnitPrice;
			AskRegion = RegionId;
		}
	}
	// Where it sells best if anyone is buying, else where it is cheapest to buy.
	OutRegion = !BidRegion.IsNone() ? BidRegion : AskRegion;
}

EDAShopResult UDAShopSubsystem::Haggle(ADAPlayerState& Player, FDANpcId NpcId)
{
	UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	const FDANpcRecord* Npc = Sim ? Sim->GetSimulation().FindNpc(NpcId) : nullptr;
	if (!Npc)
	{
		return Sim ? EDAShopResult::UnknownNpc : EDAShopResult::Disabled;
	}
	const UDANpcArchetype* Archetype = nullptr;
	bool bFriend = false;
	const EDAShopResult Check = CheckCustomer(Player, *Npc, Archetype, bFriend, /*bNeedOpen*/ true);
	if (Check != EDAShopResult::Ok)
	{
		return Check;
	}
	if (FindDeal(Player, NpcId))
	{
		return EDAShopResult::HaggleTooSoon;
	}

	// Skill, friendship (advantage) and the dice together decide how much they tell; nothing here touches a price.
	const FDAWorldDiceRules& Rules = FDAWorldDiceRules::Get();
	const FDADiceRollResult Roll = UDADiceSubsystem::RollD20(FDASkillChecks::ModifierFor(Player, TEXT("Skill_Haggling")), Rules.HaggleDC,
		bFriend ? EDADiceRollMode::Advantage : EDADiceRollMode::Normal, TEXT("Haggle"));
	HaggleBook.Record(Sim->GetPlayerPerson(&Player), NpcId, GetWorld()->GetTimeSeconds(), Roll, Rules);
	FDASkillChecks::RecordTry(Player, TEXT("Check.Haggle"), Rules.HaggleDC, Roll.bSuccess, FName(TEXT("HaggleNpc"), static_cast<int32>(NpcId.Value & MAX_int32)));
	if (UDAInteractionComponent* Interaction = Player.GetInteractionComponent())
	{
		Interaction->ServerNotify(FDASkillChecks::DescribeRoll(NSLOCTEXT("DarkAge", "HaggleCheck", "Haggling"), Roll), !Roll.bSuccess);
	}
	return Roll.bSuccess ? EDAShopResult::Ok : EDAShopResult::HaggleLost;
}

void UDAShopSubsystem::SendFreshView(ADAPlayerState& Player, FDANpcId Npc) const
{
	UDAShopComponent* Component = Player.FindComponentByClass<UDAShopComponent>();
	if (!Component)
	{
		return;
	}
	FDAShopView View;
	const EDAShopResult Result = BuildView(Player, Npc, View);
	if (Result == EDAShopResult::Ok)
	{
		Component->SendView(View);
	}
	else
	{
		Component->SendResult(Npc, NAME_None, Result, 0);
	}
}

EDAShopResult UDAShopSubsystem::Buy(ADAPlayerState& Player, FDANpcId NpcId, FName ItemId, int32 Count, int64 MaxTotal, const FGuid& Copy, int64& OutTotal)
{
	OutTotal = 0;
	UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	FDANpcRecord* Npc = Sim ? Sim->GetMutableLivingNpc(NpcId) : nullptr;
	if (!Npc)
	{
		return Sim && Sim->GetSimulation().FindNpc(NpcId) ? EDAShopResult::NotAlive : EDAShopResult::UnknownNpc;
	}
	const UDANpcArchetype* Archetype = nullptr;
	bool bFriend = false;
	const EDAShopResult Check = CheckCustomer(Player, *Npc, Archetype, bFriend, /*bNeedOpen*/ true);
	if (Check != EDAShopResult::Ok)
	{
		++Ledger.Refusals;
		return Check;
	}
	UDAWalletComponent* Wallet = Player.GetWalletComponent();
	UDAInventoryComponent* Bag = Player.GetInventoryComponent();
	const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this);
	if (!Wallet || !Bag || !Catalog)
	{
		return EDAShopResult::Disabled;
	}
	const FDANpcTradeGood* Good = FDAShopLogic::FindGood(*Archetype, ItemId);
	const int64 Ref = Good ? FDAShopLogic::ReferencePrice(*Good, MarketPrice(Npc->HomeRegion, ItemId)) : 0;

	// Run the deal on copies, then commit: wallet, then bag (undoing the wallet if the bag refuses), then the NPC.
	FDANpcRecord NpcCopy = *Npc;
	FDAInventory BagCopy = Bag->GetInventory();
	int64 Coins = Wallet->GetCoins();
	int64 Total = 0;
	// The same price for every customer: nothing about who is buying goes in.
	const EDAShopResult Result = FDAShopLogic::PlayerBuys(*Catalog, *Archetype, NpcCopy, BagCopy, Coins, ItemId, Count, Ref, MaxTotal, Total, Copy);
	if (Result != EDAShopResult::Ok)
	{
		return Result;
	}
	FDAEconomyReasonScope Why(DAEconomyReasons::ShopTrade);
	if (!Wallet->RemoveCoins(Total))
	{
		return EDAShopResult::CannotAfford;
	}
	if (Bag->CommitServerInventory(BagCopy) != EDAInventoryResult::Success)
	{
		Wallet->AddCoins(Total);
		return EDAShopResult::NoRoom;
	}
	Npc->Inventory = MoveTemp(NpcCopy.Inventory);
	Npc->Coins = NpcCopy.Coins; // Player coin enters the NPC economy here.
	PostShopLegs(Total, ItemId, -Count);

	OutTotal = Total;
	Ledger.CoinToNpcs += Total;
	Ledger.UnitsSoldToPlayers += Count;
	++Ledger.Trades;
	UE_LOG(LogDALivelihoods, Verbose, TEXT("Shop: %s bought %d %s from NPC %lld for %lld"), *GetNameSafe(&Player), Count, *ItemId.ToString(), NpcId.Value, Total);
	return EDAShopResult::Ok;
}

EDAShopResult UDAShopSubsystem::Sell(ADAPlayerState& Player, FDANpcId NpcId, FName ItemId, int32 Count, int64 MinTotal, const FGuid& Copy, int64& OutTotal)
{
	OutTotal = 0;
	UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	FDANpcRecord* Npc = Sim ? Sim->GetMutableLivingNpc(NpcId) : nullptr;
	if (!Npc)
	{
		return Sim && Sim->GetSimulation().FindNpc(NpcId) ? EDAShopResult::NotAlive : EDAShopResult::UnknownNpc;
	}
	const UDANpcArchetype* Archetype = nullptr;
	bool bFriend = false;
	const EDAShopResult Check = CheckCustomer(Player, *Npc, Archetype, bFriend, /*bNeedOpen*/ true);
	if (Check != EDAShopResult::Ok)
	{
		++Ledger.Refusals;
		return Check;
	}
	UDAWalletComponent* Wallet = Player.GetWalletComponent();
	UDAInventoryComponent* Bag = Player.GetInventoryComponent();
	const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this);
	if (!Wallet || !Bag || !Catalog)
	{
		return EDAShopResult::Disabled;
	}
	const FDANpcTradeGood* Good = FDAShopLogic::FindGood(*Archetype, ItemId);
	const int64 Ref = Good ? FDAShopLogic::ReferencePrice(*Good, MarketPrice(Npc->HomeRegion, ItemId)) : 0;

	FDANpcRecord NpcCopy = *Npc;
	FDAInventory BagCopy = Bag->GetInventory();
	int64 Coins = Wallet->GetCoins();
	int64 Total = 0;
	const EDAShopResult Result = FDAShopLogic::PlayerSells(*Catalog, *Archetype, NpcCopy, BagCopy, Coins, Wallet->GetPurse().GetRoom(),
		ItemId, Count, Ref, MinTotal, Total, Copy);
	if (Result != EDAShopResult::Ok)
	{
		return Result;
	}
	FDAEconomyReasonScope Why(DAEconomyReasons::ShopTrade);
	// Goods first (the player must really hand them over), then the coin, undoing the goods if the wallet refuses.
	const FDAInventory Before = Bag->GetInventory();
	if (Bag->CommitServerInventory(BagCopy) != EDAInventoryResult::Success)
	{
		return EDAShopResult::MissingItems;
	}
	if (!Wallet->AddCoins(Total))
	{
		Bag->CommitServerInventory(Before);
		return EDAShopResult::NoRoom;
	}
	Npc->Inventory = MoveTemp(NpcCopy.Inventory);
	Npc->Coins = NpcCopy.Coins; // NPC coin goes back to a player here.
	PostShopLegs(-Total, ItemId, Count);

	OutTotal = Total;
	Ledger.CoinToPlayers += Total;
	Ledger.UnitsBoughtFromPlayers += Count;
	++Ledger.Trades;
	UE_LOG(LogDALivelihoods, Verbose, TEXT("Shop: %s sold %d %s to NPC %lld for %lld"), *GetNameSafe(&Player), Count, *ItemId.ToString(), NpcId.Value, Total);
	FDALoopServerEvents::OnPlayerSold().Broadcast(Player);
	return EDAShopResult::Ok;
}

void UDAShopSubsystem::PostShopLegs(int64 CoinToNpc, FName ItemId, int64 ItemsToNpc) const
{
	// The wallet posts its own side; the NPC's purse and both sides of the goods are posted here.
	if (UDAEconomySubsystem* Economy = UDAEconomySubsystem::Get(this))
	{
		Economy->PostCoinAs(DAEconomyReasons::ShopTrade, DAEconomyHolders::NpcPurses, CoinToNpc);
		Economy->PostItemAs(DAEconomyReasons::ShopTrade, DAEconomyHolders::NpcStores, ItemId, ItemsToNpc);
		Economy->PostItemAs(DAEconomyReasons::ShopTrade, DAEconomyHolders::PlayerBags, ItemId, -ItemsToNpc);
	}
}

void UDAShopSubsystem::LogLedger() const
{
	UE_LOG(LogDALivelihoods, Log, TEXT("Shops ledger: %d trade(s), %d refused; players paid NPCs %lld coin for %lld unit(s); NPCs paid players %lld coin for %lld unit(s); net into NPC purses %lld"),
		Ledger.Trades, Ledger.Refusals, Ledger.CoinToNpcs, Ledger.UnitsSoldToPlayers, Ledger.CoinToPlayers, Ledger.UnitsBoughtFromPlayers,
		Ledger.CoinToNpcs - Ledger.CoinToPlayers);
}

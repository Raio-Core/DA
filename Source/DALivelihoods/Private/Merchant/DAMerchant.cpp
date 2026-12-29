// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Merchant/DAMerchant.h"
#include "Economy/DAEconomyJournal.h"
#include "Economy/DAEconomySubsystem.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"
#include "DALivelihoodTime.h"
#include "DALivelihoods.h"
#include "DAPlayerState.h"
#include "Economy/DAWalletComponent.h"
#include "Engine/World.h"
#include "Items/DAInventory.h"
#include "Items/DAInventoryComponent.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Loop/DALoopEvents.h"
#include "Loop/DALoopSubsystem.h"
#include "Merchant/DAMerchantLogic.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

#define LOCTEXT_NAMESPACE "DAMerchant"

ADAMerchant::ADAMerchant()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetNetUpdateFrequency(2.f);
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	// An engine shape until a Blueprint gives it a real mesh, so a freshly placed one is visible and the
	// interaction prompt (a visibility sweep) can find it.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaceholderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (PlaceholderMesh.Succeeded())
	{
		Mesh->SetStaticMesh(PlaceholderMesh.Object);
	}
}

void ADAMerchant::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADAMerchant, ReplicatedLines);
	DOREPLIFETIME(ADAMerchant, ReplicatedCoins);
}

FText ADAMerchant::GetMerchantName() const
{
	return DisplayName.IsEmpty() ? LOCTEXT("DefaultName", "Merchant") : DisplayName;
}

FString ADAMerchant::GetSaveKey() const
{
	// The level path plus the actor name is stable across restarts for a placed actor.
	return GetPathName();
}

void ADAMerchant::BeginPlay()
{
	Super::BeginPlay();
	if (!HasAuthority())
	{
		return;
	}
	const TArray<FDAMerchantLine> Configured = Lines.IsEmpty() ? FDAMerchantPresets::MakeGeneralStore() : Lines;
	const FString Problem = FDAMerchantLogic::Validate(Configured, PurseRules);
	if (!Problem.IsEmpty())
	{
		// A merchant that would let players mint coin is worse than no merchant.
		UE_LOG(LogDALivelihoods, Error, TEXT("%s: %s. The merchant stays closed."), *GetName(), *Problem);
		return;
	}
	if (const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this))
	{
		for (const FDAMerchantLine& Line : Configured)
		{
			if (!Catalog->FindItemDefinition(Line.ItemId))
			{
				UE_LOG(LogDALivelihoods, Warning, TEXT("%s: %s is not a known item; that line cannot trade."), *GetName(), *Line.ItemId.ToString());
			}
		}
	}

	FDAMerchantState Initial = FDAMerchantLogic::MakeInitial(Configured, PurseRules);
	CommitState(MoveTemp(Initial));
	LastWorldHours = DALivelihoodTime::GetWorldHours(this);

	// Saved stock and purse, if the world checkpoint has them; also registers this merchant for the next save.
	if (UDALoopSubsystem* Loop = UDALoopSubsystem::Get(this))
	{
		Loop->RegisterMerchant(this);
	}

	GetWorldTimerManager().SetTimer(RestockTimer, this, &ADAMerchant::AdvanceServerTime, RestockCheckSeconds, true,
		FMath::FRandRange(0.f, RestockCheckSeconds));
}

void ADAMerchant::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(RestockTimer);
	if (HasAuthority())
	{
		if (UDALoopSubsystem* Loop = UDALoopSubsystem::Get(this))
		{
			Loop->UnregisterMerchant(this);
		}
	}
	Super::EndPlay(EndPlayReason);
}

void ADAMerchant::ApplySavedState(const FDAMerchantState& Saved)
{
	if (!HasAuthority())
	{
		return;
	}
	FDAMerchantState Updated = State;
	int32 Dropped = 0;
	FDAMerchantLogic::ApplySaved(Updated, Saved, Dropped);
	if (Dropped > 0)
	{
		UE_LOG(LogDALivelihoods, Warning, TEXT("%s: %d saved unit(s) of goods no longer on the list were dropped."), *GetName(), Dropped);
	}
	CommitState(MoveTemp(Updated));
}

void ADAMerchant::AdvanceServerTime()
{
	const double Now = DALivelihoodTime::GetWorldHours(this);
	const double Elapsed = LastWorldHours >= 0.0 ? Now - LastWorldHours : 0.0;
	LastWorldHours = Now;
	if (Elapsed <= 0.0 || State.Lines.IsEmpty())
	{
		return;
	}
	FDAMerchantState Updated = State;
	FDAMerchantLogic::AdvanceTime(Updated, PurseRules, Elapsed);
	bool bChanged = Updated.Coins != State.Coins || Updated.Lines.Num() != State.Lines.Num();
	for (int32 Index = 0; !bChanged && Index < Updated.Lines.Num(); ++Index)
	{
		bChanged = Updated.Lines[Index].Stock != State.Lines[Index].Stock;
	}
	if (bChanged)
	{
		CommitState(MoveTemp(Updated));
	}
	else
	{
		State = MoveTemp(Updated); // progress fractions only; nothing for clients
	}
}

void ADAMerchant::CommitState(FDAMerchantState&& Updated)
{
	State = MoveTemp(Updated);
	ReplicatedLines = State.Lines;
	ReplicatedCoins = State.Coins;
	OnRep_Shop();
}

void ADAMerchant::OnRep_Shop()
{
	OnStockChanged.Broadcast();
}

FText ADAMerchant::GetInteractionPrompt(const APawn* Interactor) const
{
	return FText::Format(LOCTEXT("Prompt", "Trade with {0}"), GetMerchantName());
}

void ADAMerchant::OnInteractLocal(APawn* Interactor)
{
	FDALoopClientEvents::OnOpenMerchant().Broadcast(this, Interactor);
}

EDAMerchantResult ADAMerchant::ServerPlayerBuys(ADAPlayerState& Player, int32 LineIndex, int32 Count, int64 ExpectedUnitPrice, const FGuid& Copy, int64& OutTotal)
{
	return ServerTrade(Player, LineIndex, Count, ExpectedUnitPrice, true, Copy, OutTotal);
}

EDAMerchantResult ADAMerchant::ServerPlayerSells(ADAPlayerState& Player, int32 LineIndex, int32 Count, int64 ExpectedUnitPrice, const FGuid& Copy, int64& OutTotal)
{
	return ServerTrade(Player, LineIndex, Count, ExpectedUnitPrice, false, Copy, OutTotal);
}

EDAMerchantResult ADAMerchant::ServerTrade(ADAPlayerState& Player, int32 LineIndex, int32 Count, int64 ExpectedUnitPrice, bool bPlayerBuys, const FGuid& Copy, int64& OutTotal)
{
	OutTotal = 0;
	const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this);
	UDAInventoryComponent* Inventory = Player.GetInventoryComponent();
	UDAWalletComponent* Wallet = Player.GetWalletComponent();
	if (!HasAuthority() || !Catalog || !Inventory || !Wallet || State.Lines.IsEmpty())
	{
		return EDAMerchantResult::InvalidMerchant;
	}

	// Everything on copies; nothing real changes unless every step succeeds.
	FDAMerchantState Merchant = State;
	FDAInventory Bag = Inventory->GetInventory();
	const int64 CoinsBefore = Wallet->GetCoins();
	int64 Coins = CoinsBefore;
	const EDAMerchantResult Result = bPlayerBuys
		? FDAMerchantLogic::PlayerBuys(*Catalog, PurseRules, Merchant, LineIndex, Count, ExpectedUnitPrice, Bag, Coins, OutTotal, Copy)
		: FDAMerchantLogic::PlayerSells(*Catalog, PurseRules, Merchant, LineIndex, Count, ExpectedUnitPrice, Bag, Coins, Wallet->GetPurse().GetRoom(), OutTotal, Copy);
	if (Result != EDAMerchantResult::Ok)
	{
		OutTotal = 0;
		return Result;
	}

	// Commit: bag, then coin. If the coin step is refused, put the bag back as it was.
	const FDAInventory BagBefore = Inventory->GetInventory();
	if (Inventory->CommitServerInventory(Bag) != EDAInventoryResult::Success)
	{
		OutTotal = 0;
		return EDAMerchantResult::NoRoom;
	}
	const int64 Delta = Coins - CoinsBefore;
	FDAEconomyReasonScope Why(DAEconomyReasons::MerchantTrade);
	const bool bCoinOk = Delta >= 0 ? Wallet->AddCoins(Delta) : Wallet->RemoveCoins(-Delta);
	if (!bCoinOk)
	{
		Inventory->CommitServerInventory(BagBefore);
		OutTotal = 0;
		UE_LOG(LogDALivelihoods, Error, TEXT("%s: wallet refused %lld coin for %s; trade undone"), *GetName(), Delta, *Player.GetPlayerName());
		return bPlayerBuys ? EDAMerchantResult::CannotAfford : EDAMerchantResult::PurseFull;
	}
	CommitState(MoveTemp(Merchant));
	// The merchant's purse is the other side of the wallet's change.
	if (UDAEconomySubsystem* Economy = UDAEconomySubsystem::Get(this))
	{
		Economy->PostCoin(DAEconomyHolders::NpcPurses, -Delta);
	}
	return EDAMerchantResult::Ok;
}

// ---- Presets ----

TArray<FDAMerchantLine> FDAMerchantPresets::MakeGeneralStore()
{
	// ItemId, buys at, sells at, stock, shelf limit, restock to, restock per world hour.
	return {
		// Gathered goods: bought cheap, sold back dearer.
		FDAMerchantLine(TEXT("Item_Log"), 2, 4, 0, 40),
		FDAMerchantLine(TEXT("Item_Stone"), 1, 3, 0, 40),
		FDAMerchantLine(TEXT("Item_IronOre"), 3, 6, 0, 30),
		FDAMerchantLine(TEXT("Item_Herbs"), 1, 3, 0, 30),
		FDAMerchantLine(TEXT("Item_Salt"), 2, 5, 0, 30),
		FDAMerchantLine(TEXT("Item_Hide"), 5, 9, 0, 20),
		FDAMerchantLine(TEXT("Item_Bone"), 1, 3, 0, 30),
		// Worked goods pay better than the raw goods that went in, so crafting is worth the walk to the bench.
		FDAMerchantLine(TEXT("Item_Plank"), 5, 9, 0, 40),
		FDAMerchantLine(TEXT("Item_IronIngot"), 12, 20, 0, 20),
		FDAMerchantLine(TEXT("Item_Leather"), 13, 22, 0, 20),
		// Dug up by explorers; paid for out of the merchant's own purse like everything else.
		FDAMerchantLine(TEXT("Item_OldKingsSilver"), 8, 14, 0, 40),
		// From the water. The great fish go to whoever wants to be seen serving them.
		FDAMerchantLine(TEXT("Item_RawFish"), 1, 3, 0, 20),
		FDAMerchantLine(TEXT("Item_SmokedFish"), 3, 6, 0, 40),
		FDAMerchantLine(TEXT("Item_SilverEel"), 8, 14, 0, 10),
		FDAMerchantLine(TEXT("Item_OldPike"), 22, 38, 0, 4),
		FDAMerchantLine(TEXT("Item_KingSalmon"), 26, 45, 0, 4),
		// Tools that open the loop. A few on the shelf, slowly restocked.
		FDAMerchantLine(TEXT("Item_Axe"), 20, 45, 2, 6, 2, 0.5f),
		FDAMerchantLine(TEXT("Item_Pickaxe"), 20, 45, 2, 6, 2, 0.5f),
		FDAMerchantLine(TEXT("Item_FishingRod"), 8, 20, 2, 6, 2, 0.5f),
		FDAMerchantLine(TEXT("Item_Dagger"), 15, 35, 1, 6, 1, 0.25f),
		FDAMerchantLine(TEXT("Item_Spear"), 18, 40, 0, 6),
		FDAMerchantLine(TEXT("Item_LeatherJerkin"), 40, 85, 0, 4),
		// Supplies.
		FDAMerchantLine(TEXT("Item_CookedMeat"), 2, 6, 10, 30, 10, 2.f),
		FDAMerchantLine(TEXT("Item_Arrow"), 0, 1, 50, 200, 50, 10.f),
	};
}

#undef LOCTEXT_NAMESPACE

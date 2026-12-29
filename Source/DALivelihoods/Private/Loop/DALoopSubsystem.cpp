// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Loop/DALoopSubsystem.h"
#include "Economy/DAEconomyJournal.h"
#include "Economy/DAEconomySubsystem.h"
#include "DALivelihoods.h"
#include "DAPlayerState.h"
#include "Economy/DAWalletComponent.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "Items/DAInventory.h"
#include "Items/DAEquipmentComponent.h"
#include "Items/DAInventoryComponent.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Items/DAItemProvenance.h"
#include "Loop/DALoopSettings.h"
#include "Loop/DAStarterKit.h"
#include "Merchant/DAMerchant.h"
#include "Merchant/DAMerchantPersistence.h"
#include "Persistence/DAPersistenceSubsystem.h"
#include "Settlements/DASettlement.h"
#include "TimerManager.h"
#include "Zones/DAZoneRiskSubsystem.h"

namespace DALoopSubsystemPrivate
{
	const FName StarterSectionId(TEXT("DALoopStarter"));
	constexpr uint32 StarterSectionVersion = 1;
}

UDALoopSubsystem* UDALoopSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDALoopSubsystem>() : nullptr;
}

bool UDALoopSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && World->GetNetMode() != NM_Client && Super::ShouldCreateSubsystem(Outer);
}

void UDALoopSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	PostLoginHandle = FGameModeEvents::GameModePostLoginEvent.AddUObject(this, &ThisClass::HandlePostLogin);
}

void UDALoopSubsystem::Deinitialize()
{
	FGameModeEvents::GameModePostLoginEvent.Remove(PostLoginHandle);
	Merchants.Reset();
	PendingMerchants.Reset();
	KitGiven.Reset();
	Super::Deinitialize();
}

void UDALoopSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	// Crafted gear is marked with the settlement it was made in.
	if (UDAZoneRiskSubsystem* Zones = UDAZoneRiskSubsystem::Get(this))
	{
		Zones->SetSettlementProvider([WeakWorld = TWeakObjectPtr<UWorld>(&InWorld)](const FVector& Location)
		{
			const ADASettlement* Nearest = ADASettlement::FindNearest(WeakWorld.Get(), Location);
			const double Reach = Nearest ? Nearest->GetRadius() * FMath::Max(0.f, FDAMakersMarkRules::Get().SettlementReach) : 0.0;
			return Nearest && Reach > 0.0 && FVector::DistSquared2D(Nearest->GetActorLocation(), Location) <= FMath::Square(Reach)
				? Nearest->GetRegion() : FName();
		});
	}

	UDAPersistenceSubsystem* Persistence = UDAPersistenceSubsystem::GetServer(this);
	if (!Persistence)
	{
		return;
	}
	TWeakObjectPtr<UDALoopSubsystem> WeakThis(this);

	Persistence->RegisterWorldSection(DAMerchantPersistence::SectionId, DAMerchantPersistence::SectionVersion,
		[WeakThis](TArray<uint8>& OutData)
		{
			const UDALoopSubsystem* Self = WeakThis.Get();
			if (!Self)
			{
				return false;
			}
			TMap<FString, FDAMerchantState> All = Self->PendingMerchants;
			for (const TWeakObjectPtr<ADAMerchant>& Weak : Self->Merchants)
			{
				if (const ADAMerchant* Merchant = Weak.Get())
				{
					All.Add(Merchant->GetSaveKey(), Merchant->GetServerState());
				}
			}
			DAMerchantPersistence::Write(All, OutData);
			return true;
		},
		[WeakThis](uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError)
		{
			UDALoopSubsystem* Self = WeakThis.Get();
			TMap<FString, FDAMerchantState> Loaded;
			if (!Self || !DAMerchantPersistence::Read(SavedVersion, Data, Loaded, OutError))
			{
				return false;
			}
			for (TPair<FString, FDAMerchantState>& Pair : Loaded)
			{
				ADAMerchant* Live = nullptr;
				for (const TWeakObjectPtr<ADAMerchant>& Weak : Self->Merchants)
				{
					if (Weak.IsValid() && Weak->GetSaveKey() == Pair.Key)
					{
						Live = Weak.Get();
						break;
					}
				}
				if (Live)
				{
					Live->ApplySavedState(Pair.Value);
				}
				else
				{
					Self->PendingMerchants.Add(Pair.Key, MoveTemp(Pair.Value));
				}
			}
			return true;
		});

	Persistence->RegisterPlayerSection(DALoopSubsystemPrivate::StarterSectionId, DALoopSubsystemPrivate::StarterSectionVersion,
		[WeakThis](const APlayerState& Player, TArray<uint8>& OutData)
		{
			const UDALoopSubsystem* Self = WeakThis.Get();
			if (!Self || !Self->HasHadStarterKit(&Player))
			{
				return false;
			}
			OutData = { 1 };
			return true;
		},
		[WeakThis](APlayerState& Player, uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError)
		{
			UDALoopSubsystem* Self = WeakThis.Get();
			if (!Self)
			{
				return false;
			}
			if (SavedVersion != DALoopSubsystemPrivate::StarterSectionVersion || Data.Num() != 1)
			{
				OutError = TEXT("starter kit section is damaged or from an unknown version");
				return false;
			}
			if (Data[0] != 0)
			{
				Self->KitGiven.Add(&Player);
			}
			return true;
		});
}

void UDALoopSubsystem::RegisterMerchant(ADAMerchant* Merchant)
{
	if (!Merchant)
	{
		return;
	}
	Merchants.RemoveAll([Merchant](const TWeakObjectPtr<ADAMerchant>& Weak) { return !Weak.IsValid() || Weak.Get() == Merchant; });
	Merchants.Add(Merchant);
	FDAMerchantState Saved;
	if (PendingMerchants.RemoveAndCopyValue(Merchant->GetSaveKey(), Saved))
	{
		Merchant->ApplySavedState(Saved);
		UE_LOG(LogDALivelihoods, Log, TEXT("%s: restored %lld coin and its shelves from the save"), *Merchant->GetName(), Saved.Coins);
	}
}

void UDALoopSubsystem::UnregisterMerchant(ADAMerchant* Merchant)
{
	if (!Merchant)
	{
		return;
	}
	if (!Merchant->GetServerState().Lines.IsEmpty())
	{
		PendingMerchants.Add(Merchant->GetSaveKey(), Merchant->GetServerState());
	}
	Merchants.RemoveAll([Merchant](const TWeakObjectPtr<ADAMerchant>& Weak) { return !Weak.IsValid() || Weak.Get() == Merchant; });
}

bool UDALoopSubsystem::HasHadStarterKit(const APlayerState* Player) const
{
	return Player && KitGiven.Contains(Player);
}

void UDALoopSubsystem::WearFirstStarterGear(UDAInventoryComponent& Inventory, UDAEquipmentComponent& Equipment, TConstArrayView<FDAItemAmount> Items)
{
	for (const FDAItemAmount& Item : Items)
	{
		const int32 BagSlot = Inventory.GetInventory().Slots.IndexOfByPredicate(
			[&Item](const FDAInventorySlot& Slot) { return Slot.ItemId == Item.GetItemId() && !Slot.IsEmpty(); });
		if (BagSlot == INDEX_NONE)
		{
			continue;
		}
		for (int32 GearSlot = 0; GearSlot < Equipment.NumSlots(); ++GearSlot)
		{
			if (Equipment.IsTetherSlot(GearSlot) || !Equipment.GetEquippedItem(GearSlot).IsNone())
			{
				continue;
			}
			// The equipment rules refuse a slot of the wrong kind; the first one that takes it wins.
			if (Equipment.EquipFromInventory(BagSlot, GearSlot) == EDAEquipmentResult::Success)
			{
				return;
			}
		}
	}
}

void UDALoopSubsystem::HandlePostLogin(AGameModeBase* GameMode, APlayerController* NewPlayer)
{
	if (!GameMode || GameMode->GetWorld() != GetWorld() || !NewPlayer || !NewPlayer->PlayerState)
	{
		return;
	}
	// Next tick: the persistence subsystem restores the save (and our section) on the same login event, in whatever
	// order the handlers run. By then the player is loaded, new, or blocked.
	TWeakObjectPtr<APlayerState> WeakPlayer(NewPlayer->PlayerState);
	TWeakObjectPtr<UDALoopSubsystem> WeakThis(this);
	GetWorld()->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateLambda([WeakThis, WeakPlayer]()
	{
		if (UDALoopSubsystem* Self = WeakThis.Get())
		{
			Self->TryGiveStarterKit(WeakPlayer.Get());
		}
	}));
}

bool UDALoopSubsystem::TryGiveStarterKit(APlayerState* Player)
{
	const UDALoopSettings* Settings = GetDefault<UDALoopSettings>();
	ADAPlayerState* DAPlayer = Cast<ADAPlayerState>(Player);
	if (!Settings->bGiveStarterKit || !DAPlayer || !DAPlayer->HasAuthority() || HasHadStarterKit(DAPlayer))
	{
		return false;
	}
	// A player whose save failed to load must never be given anything: their real items are still in the file.
	if (!UDAPersistenceSubsystem::IsPlayerReadyToTrade(DAPlayer))
	{
		return false;
	}
	const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this);
	UDAInventoryComponent* Inventory = DAPlayer->GetInventoryComponent();
	UDAWalletComponent* Wallet = DAPlayer->GetWalletComponent();
	if (!Catalog || !Inventory || !Wallet)
	{
		return false;
	}

	FDAInventory Bag = Inventory->GetInventory();
	int64 Coins = Wallet->GetCoins();
	const EDAInventoryResult Result = FDAStarterKit::Grant(*Catalog, Settings->StarterItems, Settings->StarterCoins, Bag, Coins, Wallet->GetPurse().GetRoom());
	if (Result != EDAInventoryResult::Success || Inventory->CommitServerInventory(Bag) != EDAInventoryResult::Success)
	{
		UE_LOG(LogDALivelihoods, Warning, TEXT("Starter kit for %s did not fit (%s); not given"), *DAPlayer->GetPlayerName(), *UEnum::GetValueAsString(Result));
		return false;
	}
	const int64 Added = Coins - Wallet->GetCoins();
	FDAEconomyReasonScope Why(DAEconomyReasons::LoopReward);
	if (Added > 0 && Wallet->AddCoins(Added))
	{
		// Starter coin is new coin: a named faucet.
		if (UDAEconomySubsystem* Economy = UDAEconomySubsystem::Get(this))
		{
			Economy->PostCoin(DAEconomyHolders::World, -Added);
		}
	}
	KitGiven.Add(DAPlayer);

	// Wear the tool, so a new player can fell a tree before learning the bag screen. Optional: a failure here
	// (no fitting slot, slot taken) leaves the item in the bag, which is fine.
	if (Settings->bWearStarterGear)
	{
		if (UDAEquipmentComponent* Equipment = DAPlayer->GetEquipmentComponent())
		{
			WearFirstStarterGear(*Inventory, *Equipment, Settings->StarterItems);
		}
	}
	UE_LOG(LogDALivelihoods, Log, TEXT("Gave %s the starter kit (%d stack(s), %lld coin)"), *DAPlayer->GetPlayerName(), Settings->StarterItems.Num(), Added);
	return true;
}

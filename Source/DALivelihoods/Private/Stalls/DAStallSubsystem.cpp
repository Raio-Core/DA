// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Stalls/DAStallSubsystem.h"
#include "Economy/DAEconomyJournal.h"
#include "AbilitySystemComponent.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Components/PrimitiveComponent.h"
#include "DAGameplayTags.h"
#include "DALivelihoodTime.h"
#include "DALivelihoods.h"
#include "DAPlayerState.h"
#include "Economy/DAEconomySubsystem.h"
#include "Economy/DAWalletComponent.h"
#include "Engine/HitResult.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Interaction/DAServerInteraction.h"
#include "Items/DAInventoryComponent.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Items/DAItemDefinition.h"
#include "Market/DAMarketAccount.h"
#include "Market/DAMarketComponent.h"
#include "Persistence/DAPersistenceSubsystem.h"
#include "Settlements/DASettlement.h"
#include "Skills/DASkillCatalogSubsystem.h"
#include "Stalls/DAEconomySettings.h"
#include "Stalls/DAMarketStall.h"
#include "Stalls/DAStallComponent.h"
#include "TimerManager.h"
#include "Towns/DATownSubsystem.h"
#include "World/DAWorldNames.h"

namespace DAStallSubsystemPrivate
{
	/**
	 * The economy journal's side of one stall action. The player's wallet posts its own change under Stall; this posts
	 * what the stall books (coin waiting for sellers) and town treasuries gained or lost, and any fee that left the
	 * economy, so the Stall reason always sums to zero.
	 */
	struct FStallJournal
	{
		FStallJournal(const UDAStallSubsystem& InOwner, const FDAStallMarket& InMarket)
			: Owner(InOwner), StallMarket(InMarket), Why(DAEconomyReasons::Stall)
		{
			BooksBefore = StallMarket.GetWaitingCoins();
			const UDATownSubsystem* Towns = UDATownSubsystem::Get(&Owner);
			TreasuryBefore = Towns ? Towns->GetTreasury().GetTotal() : 0;
		}

		void Finish(int64 Sink) const
		{
			UDAEconomySubsystem* Economy = UDAEconomySubsystem::Get(&Owner);
			if (!Economy)
			{
				return;
			}
			const UDATownSubsystem* Towns = UDATownSubsystem::Get(&Owner);
			const int64 Treasury = Towns ? Towns->GetTreasury().GetTotal() : TreasuryBefore;
			Economy->PostCoinAs(DAEconomyReasons::Stall, DAEconomyHolders::StallBooks, StallMarket.GetWaitingCoins() - BooksBefore + Sink);
			Economy->PostCoinAs(DAEconomyReasons::Stall, DAEconomyHolders::TownTreasuries, Treasury - TreasuryBefore);
			Economy->PostCoinAs(DAEconomyReasons::StallFees, DAEconomyHolders::StallBooks, -Sink);
			Economy->PostCoinAs(DAEconomyReasons::StallFees, DAEconomyHolders::World, Sink);
		}

		const UDAStallSubsystem& Owner;
		const FDAStallMarket& StallMarket;
		FDAEconomyReasonScope Why;
		int64 BooksBefore = 0;
		int64 TreasuryBefore = 0;
	};
	/** Room a stall takes up, from its middle: 3 m wide, 3 m deep, 2 m of clear height above the ground's bumps. */
	const FVector StallHalfExtent(150.0, 150.0, 100.0);
	constexpr double ClearanceAboveGround = 40.0;

	/** The player's own bags and purse, changed only through their components so clients see it. */
	class FStallPlayerAccount final : public FDAMarketAccount
	{
	public:
		FStallPlayerAccount(const FDATraderId& InTrader, UDAInventoryComponent& InBags, UDAWalletComponent& InWallet, const FDAItemCatalog& InCatalog)
			: Trader(InTrader), Bags(InBags), Wallet(InWallet), Catalog(InCatalog)
		{
		}

		virtual FDATraderId GetTraderId() const override { return Trader; }
		virtual int32 CountItem(FName ItemId) const override { return Bags.CountUnwornItem(ItemId); }
		virtual EDAInventoryResult CanAddItem(FName ItemId, int32 Count) const override { return Bags.GetInventory().CanAddItem(Catalog, ItemId, Count); }
		virtual EDAInventoryResult AddItem(FName ItemId, int32 Count) override { return Bags.AddItem(ItemId, Count); }
		virtual EDAInventoryResult AddMarkedItem(FName ItemId, const FDAItemProvenance& Mark) override
		{
			FDAInventorySlot Item(ItemId, 1);
			Item.Provenance = Mark;
			FDAInventory Updated = Bags.GetInventory();
			const EDAInventoryResult Result = Updated.AddStack(Catalog, Item);
			return Result == EDAInventoryResult::Success ? Bags.CommitServerInventory(Updated) : Result;
		}
		virtual EDAInventoryResult RemoveItem(FName ItemId, int32 Count, TArray<FDAItemProvenance>& OutMarks) override
		{
			FDAInventory Updated = Bags.GetInventory();
			TArray<FDAItemProvenance> Marks;
			EDAInventoryResult Result = Updated.RemoveUnwornItem(ItemId, Count, &Marks);
			if (Result == EDAInventoryResult::Success)
			{
				Result = Bags.CommitServerInventory(Updated);
			}
			if (Result == EDAInventoryResult::Success)
			{
				OutMarks.Append(Marks);
			}
			return Result;
		}

		virtual int32 CountWornItem(FName ItemId, int32 Wear) const override { return Bags.GetInventory().CountWornItem(ItemId, Wear); }
		virtual EDAInventoryResult CanAddWornItem(FName ItemId, int32 Count, int32 Wear) const override { return Bags.GetInventory().CanAddItem(Catalog, ItemId, Count, Wear); }
		virtual EDAInventoryResult AddWornItem(FName ItemId, int32 Count, int32 Wear) override
		{
			FDAInventory Updated = Bags.GetInventory();
			const EDAInventoryResult Result = Updated.AddItem(Catalog, ItemId, Count, Wear);
			return Result == EDAInventoryResult::Success ? Bags.CommitServerInventory(Updated) : Result;
		}
		virtual EDAInventoryResult RemoveWornItem(FName ItemId, int32 Count, int32 Wear) override
		{
			FDAInventory Updated = Bags.GetInventory();
			const EDAInventoryResult Result = Updated.RemoveWornItem(ItemId, Count, Wear);
			return Result == EDAInventoryResult::Success ? Bags.CommitServerInventory(Updated) : Result;
		}

		virtual int64 GetCoins() const override { return Wallet.GetCoins(); }
		virtual int64 GetCoinRoom() const override { return Wallet.GetPurse().GetRoom(); }
		virtual bool AddCoins(int64 Amount) override { return Wallet.AddCoins(Amount); }
		virtual bool RemoveCoins(int64 Amount) override { return Wallet.RemoveCoins(Amount); }

	private:
		FDATraderId Trader;
		UDAInventoryComponent& Bags;
		UDAWalletComponent& Wallet;
		const FDAItemCatalog& Catalog;
	};

	bool BlocksPeople(const UPrimitiveComponent* Component)
	{
		return Component && Component->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block;
	}

	FText TownName(FName Town)
	{
		return FText::FromString(FDAWorldNames::Get().RegionName(Town));
	}
}

// ---- Planning ----

TArray<FTransform> FDAStallPlanner::PlanSpots(const FVector& Centre, float SquareRadius, float Spacing, int32 Count)
{
	TArray<FTransform> Spots;
	const double Gap = FMath::Max(150.0, static_cast<double>(Spacing));
	// From inside the square's edge outwards, never so near the middle that the rows close it off.
	double Radius = FMath::Max(Gap, SquareRadius * 0.8);
	constexpr int32 MaxRings = 12;
	for (int32 Ring = 0; Ring < MaxRings && Spots.Num() < Count; ++Ring, Radius += Gap * 1.5)
	{
		const int32 InRing = FMath::Max(3, FMath::FloorToInt32(UE_DOUBLE_TWO_PI * Radius / Gap));
		for (int32 Index = 0; Index < InRing && Spots.Num() < Count; ++Index)
		{
			const double Angle = UE_DOUBLE_TWO_PI * Index / InRing;
			const FVector Out(FMath::Cos(Angle), FMath::Sin(Angle), 0.0);
			Spots.Add(FTransform((-Out).Rotation(), Centre + Out * Radius));
		}
	}
	return Spots;
}

// ---- Lifetime ----

UDAStallSubsystem* UDAStallSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDAStallSubsystem>() : nullptr;
}

bool UDAStallSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && World->GetNetMode() != NM_Client;
}

void UDAStallSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (InWorld.GetNetMode() == NM_Client)
	{
		return;
	}

	if (UDAPersistenceSubsystem* Persistence = UDAPersistenceSubsystem::GetServer(this))
	{
		TWeakObjectPtr<UDAStallSubsystem> WeakThis(this);
		Persistence->RegisterWorldSection(FDAStallMarket::SectionId, FDAStallMarket::SectionVersion,
			[WeakThis](TArray<uint8>& OutData)
			{
				const UDAStallSubsystem* Self = WeakThis.Get();
				if (!Self)
				{
					return false;
				}
				Self->Market.Write(OutData);
				return true;
			},
			[WeakThis](uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError)
			{
				UDAStallSubsystem* Self = WeakThis.Get();
				if (!Self)
				{
					return false;
				}
				Self->bSaveRefused = !Self->Market.Read(SavedVersion, Data, OutError);
				Self->RefreshAllKeepers();
				return !Self->bSaveRefused;
			});
	}

	if (UDAEconomySubsystem* Economy = UDAEconomySubsystem::Get(this))
	{
		SupplyHandle = Economy->OnGatherCoinSupply.AddUObject(this, &UDAStallSubsystem::HandleGatherSupply);
		HoldingsHandle = Economy->OnGatherHoldings.AddUObject(this, &UDAStallSubsystem::HandleGatherHoldings);
	}
	PostLoginHandle = FGameModeEvents::OnGameModePostLoginEvent().AddUObject(this, &UDAStallSubsystem::HandlePostLogin);
	if (const AGameStateBase* GameState = InWorld.GetGameState())
	{
		for (APlayerState* PlayerState : GameState->PlayerArray)
		{
			EnsureComponent(PlayerState);
		}
	}
	InWorld.GetTimerManager().SetTimer(CheckTimer, this, &UDAStallSubsystem::RunChecks,
		FMath::Max(1.f, GetDefault<UDAEconomySettings>()->CheckRealSeconds), true, 2.f);
}

void UDAStallSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(CheckTimer);
	}
	if (UDAEconomySubsystem* Economy = UDAEconomySubsystem::Get(this))
	{
		Economy->OnGatherCoinSupply.Remove(SupplyHandle);
		Economy->OnGatherHoldings.Remove(HoldingsHandle);
	}
	FGameModeEvents::OnGameModePostLoginEvent().Remove(PostLoginHandle);
	Super::Deinitialize();
}

UDAStallComponent* UDAStallSubsystem::EnsureComponent(APlayerState* PlayerState)
{
	if (!PlayerState)
	{
		return nullptr;
	}
	if (UDAStallComponent* Existing = PlayerState->FindComponentByClass<UDAStallComponent>())
	{
		return Existing;
	}
	UDAStallComponent* Component = NewObject<UDAStallComponent>(PlayerState, TEXT("StallComponent"));
	Component->SetIsReplicated(true);
	Component->RegisterComponent();
	return Component;
}

void UDAStallSubsystem::HandlePostLogin(AGameModeBase* GameMode, APlayerController* Controller)
{
	if (GameMode && GameMode->GetWorld() == GetWorld())
	{
		EnsureComponent(Controller ? Controller->PlayerState.Get() : nullptr);
	}
}

void UDAStallSubsystem::HandleGatherHoldings(TMap<FName, int64>& Holdings) const
{
	// Both measured in full: every listing's waiting coin, and every town's treasury, online or not.
	Holdings.Add(DAEconomyHolders::StallBooks, Market.GetWaitingCoins());
	if (const UDATownSubsystem* Towns = UDATownSubsystem::Get(this))
	{
		Holdings.Add(DAEconomyHolders::TownTreasuries, Towns->GetTreasury().GetTotal());
	}
}

void UDAStallSubsystem::HandleGatherSupply(FDAEconomySnapshot& Snapshot) const
{
	Snapshot.MarketEscrowSupply += Market.GetWaitingCoins();
	if (const UDATownSubsystem* Towns = UDATownSubsystem::Get(this))
	{
		Snapshot.TownTreasurySupply += Towns->GetTreasury().GetTotal();
	}
}

void UDAStallSubsystem::EnsureGoods()
{
	const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this);
	if (bGoodsBuilt || !Catalog)
	{
		return;
	}
	bGoodsBuilt = true;
	const UDASkillCatalogSubsystem* Skills = UDASkillCatalogSubsystem::Get(this);
	Goods.Build(*Catalog, Catalog->GetRecipeIds(), Skills ? &Skills->GetCatalog() : nullptr);
}

bool UDAStallSubsystem::IsOpen() const
{
	if (!GetDefault<UDAEconomySettings>()->bStallsEnabled || bSaveRefused)
	{
		return false;
	}
	const UDAPersistenceSubsystem* Persistence = UDAPersistenceSubsystem::GetServer(this);
	return !Persistence || Persistence->GetState() == EDAPersistenceState::Disabled || Persistence->GetState() == EDAPersistenceState::Running;
}

// ---- The clock ----

void UDAStallSubsystem::RunChecks()
{
	EnsureGoods();
	for (const TWeakObjectPtr<ADAMarketStall>& Entry : Stalls)
	{
		// Placed by hand and loaded before its settlement was.
		ADAMarketStall* Stall = Entry.Get();
		if (Stall && Stall->GetTown().IsNone() && Stall->FindTown())
		{
			NumberStalls(Stall->GetTown());
		}
	}
	AdvanceClock();
	PlaceStalls();
}

void UDAStallSubsystem::AdvanceClock()
{
	const double Now = DALivelihoodTime::GetWorldHours(this);
	const double Elapsed = LastWorldHours >= 0.0 ? Now - LastWorldHours : 0.0;
	LastWorldHours = Now;
	const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this);
	if (!Catalog || !IsOpen())
	{
		return;
	}
	TSet<FName> Changed;
	for (const FDAStallListing& Listing : Market.AdvanceTime(*Catalog, Elapsed))
	{
		Changed.Add(Listing.Town);
		Notify(Listing.Seller, FText::Format(
			Listing.bSpoilsAtEnd
				? NSLOCTEXT("DALivelihoods", "StallSpoiled", "{0} {1} went off unsold at the {2} market.")
				: NSLOCTEXT("DALivelihoods", "StallRanOut", "{0} {1} did not sell and waits for you at the {2} market."),
			FText::AsNumber(Listing.Quantity), ItemName(Listing.ItemId), DAStallSubsystemPrivate::TownName(Listing.Town)), true);
	}
	for (const FName ChangedTown : Changed)
	{
		RefreshKeepers(ChangedTown);
	}
}

// ---- Stalls in the world ----

void UDAStallSubsystem::RegisterStall(ADAMarketStall& Stall)
{
	Stalls.AddUnique(&Stall);
	NumberStalls(Stall.GetTown());
}

void UDAStallSubsystem::UnregisterStall(ADAMarketStall& Stall)
{
	Stalls.RemoveAll([&Stall](const TWeakObjectPtr<ADAMarketStall>& Entry) { return !Entry.IsValid() || Entry.Get() == &Stall; });
}

void UDAStallSubsystem::NumberStalls(FName Town)
{
	const int32 Allowed = GetDefault<UDAEconomySettings>()->Stalls.GetStalls(Town);
	int32 Next = 0;
	for (const TWeakObjectPtr<ADAMarketStall>& Entry : Stalls)
	{
		ADAMarketStall* Stall = Entry.Get();
		if (Stall && Stall->GetTown() == Town)
		{
			Stall->SetStallNumber(Next < Allowed ? Next : INDEX_NONE);
			++Next;
		}
	}
	RefreshKeepers(Town);
}

void UDAStallSubsystem::RefreshKeepers(FName Town)
{
	const TMap<int32, TArray<FString>> Keepers = Market.GetKeepers(Town);
	for (const TWeakObjectPtr<ADAMarketStall>& Entry : Stalls)
	{
		ADAMarketStall* Stall = Entry.Get();
		if (Stall && Stall->GetTown() == Town)
		{
			Stall->SetKeepers(Keepers.FindRef(Stall->GetStallNumber()));
		}
	}
}

void UDAStallSubsystem::RefreshAllKeepers()
{
	TSet<FName> TownsWithStalls;
	for (const TWeakObjectPtr<ADAMarketStall>& Entry : Stalls)
	{
		if (const ADAMarketStall* Stall = Entry.Get())
		{
			TownsWithStalls.Add(Stall->GetTown());
		}
	}
	for (const FName StallTown : TownsWithStalls)
	{
		RefreshKeepers(StallTown);
	}
}

void UDAStallSubsystem::PlaceStalls()
{
	const UDAEconomySettings* Settings = GetDefault<UDAEconomySettings>();
	const UWorld* World = GetWorld();
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	if (!Settings->bStallsEnabled || !Settings->bPlaceStallsInTowns || !GameState)
	{
		return;
	}
	for (TActorIterator<ADASettlement> It(World); It; ++It)
	{
		const FName Town = It->GetRegion();
		if (Town.IsNone() || PlacedTowns.Contains(Town))
		{
			continue;
		}
		const FVector Square = It->GetMarketLocation();
		const bool bSomeoneNear = GameState->PlayerArray.ContainsByPredicate([&Square, Settings](const APlayerState* PlayerState)
		{
			const APawn* Pawn = PlayerState ? PlayerState->GetPawn() : nullptr;
			return Pawn && FVector::Dist2D(Pawn->GetActorLocation(), Square) <= Settings->PlaceWithinCm;
		});
		if (bSomeoneNear && PlaceStallsIn(**It))
		{
			PlacedTowns.Add(Town);
		}
	}
}

bool UDAStallSubsystem::PlaceStallsIn(const ADASettlement& Settlement)
{
	UWorld* World = GetWorld();
	const UDAEconomySettings* Settings = GetDefault<UDAEconomySettings>();
	const FName Town = Settlement.GetRegion();
	int32 Standing = 0;
	for (const TWeakObjectPtr<ADAMarketStall>& Entry : Stalls)
	{
		Standing += Entry.IsValid() && Entry->GetTown() == Town ? 1 : 0;
	}
	int32 Missing = Settings->Stalls.GetStalls(Town) - Standing;
	if (Missing <= 0)
	{
		return true;
	}

	UClass* StallClass = Settings->StallClass.IsNull() ? nullptr : Settings->StallClass.LoadSynchronous();
	if (!StallClass)
	{
		StallClass = ADAMarketStall::StaticClass();
	}
	// Several spots for each stall, as houses, wells and slopes take some.
	const TArray<FTransform> Spots = FDAStallPlanner::PlanSpots(Settlement.GetMarketLocation(), Settlement.GetMarketAreaRadius(), Settings->StallSpacingCm, Missing * 4 + 12);
	bool bAnyGround = false;
	for (const FTransform& Spot : Spots)
	{
		if (Missing <= 0)
		{
			break;
		}
		FTransform Ground;
		bool bGroundLoaded = false;
		const bool bFree = FindGround(Spot, Ground, bGroundLoaded);
		bAnyGround |= bGroundLoaded;
		if (!bFree)
		{
			continue;
		}
		ADAMarketStall* Stall = World->SpawnActorDeferred<ADAMarketStall>(StallClass, Ground, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (Stall)
		{
			Stall->ConfigureStall(Town);
			Stall->FinishSpawning(Ground);
			--Missing;
		}
	}
	if (!bAnyGround)
	{
		return false;
	}
	if (Missing > 0)
	{
		UE_LOG(LogDALivelihoods, Log, TEXT("Market stalls: no clear ground for %d more in %s. Sellers there share the stalls that stand."), Missing, *Town.ToString());
	}
	return true;
}

bool UDAStallSubsystem::FindGround(const FTransform& Spot, FTransform& OutTransform, bool& bOutGroundLoaded) const
{
	using namespace DAStallSubsystemPrivate;
	bOutGroundLoaded = false;
	const UWorld* World = GetWorld();
	const FCollisionObjectQueryParams StaticOnly(ECC_WorldStatic);
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(DAStallGround), false);
	double Lowest = TNumericLimits<double>::Max();
	double Highest = -TNumericLimits<double>::Max();
	const FVector2D Corners[] = {FVector2D(0.0, 0.0), FVector2D(1.0, 1.0), FVector2D(1.0, -1.0), FVector2D(-1.0, 1.0), FVector2D(-1.0, -1.0)};
	for (const FVector2D& Corner : Corners)
	{
		const FVector Point = Spot.TransformPosition(FVector(Corner.X * StallHalfExtent.X, Corner.Y * StallHalfExtent.Y, 0.0));
		TArray<FHitResult> Hits;
		World->LineTraceMultiByObjectType(Hits, Point + FVector(0.0, 0.0, 5000.0), Point - FVector(0.0, 0.0, 5000.0), StaticOnly, Params);
		// The lowest solid thing is the ground; anything above it is a roof or a branch.
		double Ground = TNumericLimits<double>::Max();
		for (const FHitResult& Hit : Hits)
		{
			if (BlocksPeople(Hit.GetComponent()))
			{
				Ground = FMath::Min(Ground, static_cast<double>(Hit.ImpactPoint.Z));
			}
		}
		if (Ground == TNumericLimits<double>::Max())
		{
			return false;
		}
		bOutGroundLoaded = true;
		Lowest = FMath::Min(Lowest, Ground);
		Highest = FMath::Max(Highest, Ground);
	}
	if (Highest - Lowest > GetDefault<UDAEconomySettings>()->MaxStallSlopeCm)
	{
		return false;
	}
	const FVector Spotted(Spot.GetLocation().X, Spot.GetLocation().Y, Lowest);
	const FVector Middle(Spotted.X, Spotted.Y, Highest + ClearanceAboveGround + StallHalfExtent.Z);
	TArray<FOverlapResult> InTheWay;
	World->OverlapMultiByObjectType(InTheWay, Middle, Spot.GetRotation(), StaticOnly, FCollisionShape::MakeBox(StallHalfExtent), Params);
	for (const FOverlapResult& Overlap : InTheWay)
	{
		if (BlocksPeople(Overlap.GetComponent()))
		{
			return false;
		}
	}
	OutTransform = FTransform(Spot.GetRotation(), Spotted);
	return true;
}

// ---- Requests ----

EDAStallResult UDAStallSubsystem::CheckTrader(const ADAPlayerState& Player, FName& OutTown) const
{
	OutTown = NAME_None;
	if (!IsOpen() || !UDAPersistenceSubsystem::IsPlayerReadyToTrade(&Player))
	{
		return EDAStallResult::Closed;
	}
	const UAbilitySystemComponent* Abilities = Player.GetAbilitySystemComponent();
	const APawn* Pawn = Player.GetPawn();
	if (!Pawn || (Abilities && (Abilities->HasMatchingGameplayTag(DAGameplayTags::State_Dead) || Abilities->HasMatchingGameplayTag(DAGameplayTags::State_Downed))))
	{
		return EDAStallResult::NotAtStall;
	}
	double Nearest = FMath::Square(static_cast<double>(GetDefault<UDAEconomySettings>()->StallRangeCm));
	for (const TWeakObjectPtr<ADAMarketStall>& Entry : Stalls)
	{
		const ADAMarketStall* Stall = Entry.Get();
		const double Distance = Stall ? FVector::DistSquared(Stall->GetActorLocation(), Pawn->GetActorLocation()) : TNumericLimits<double>::Max();
		if (Stall && !Stall->GetTown().IsNone() && Distance <= Nearest)
		{
			Nearest = Distance;
			OutTown = Stall->GetTown();
		}
	}
	return OutTown.IsNone() ? EDAStallResult::NotAtStall : EDAStallResult::Ok;
}

bool UDAStallSubsystem::OpenFor(ADAPlayerState& Player, const ADAMarketStall& Stall)
{
	if (!IsOpen() || Stall.GetTown().IsNone())
	{
		return false;
	}
	UDAStallComponent* Component = EnsureComponent(&Player);
	Component->SendOpened(Stall.GetTown());
	return true;
}

EDAStallResult UDAStallSubsystem::BuildViews(ADAPlayerState& Player, const FDAStallQuery& Query, FDAStallPage& OutPage, FDAStallOwnerView& OutOwnerView) const
{
	FName Town;
	const EDAStallResult Check = CheckTrader(Player, Town);
	const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this);
	if (Check != EDAStallResult::Ok || !Catalog)
	{
		return Check != EDAStallResult::Ok ? Check : EDAStallResult::Closed;
	}
	const UDAEconomySettings* Settings = GetDefault<UDAEconomySettings>();
	const FDATraderId Trader = UDAMarketComponent::MakeTraderId(&Player);
	FDAStallQuery Asked = Query;
	if (!Settings->bBrowseOtherTowns)
	{
		Asked.Town = Town;
	}
	OutPage = Market.Browse(*Catalog, Goods, Asked, Trader, Settings->PageSize);
	if (!Settings->bBrowseOtherTowns)
	{
		OutPage.Towns = {Town};
	}
	OutOwnerView = Market.GetOwnerView(Settings->Stalls, Trader, Town);
	return EDAStallResult::Ok;
}

FDAStallReceipt UDAStallSubsystem::Post(ADAPlayerState& Player, FName ItemId, int32 Quantity, int64 UnitPrice, int32 Wear)
{
	FDAStallReceipt Receipt;
	Receipt.Action = EDAStallAction::Post;
	Receipt.ItemId = ItemId;
	Receipt.Quantity = Quantity;
	EnsureGoods();
	FName Town;
	Receipt.Result = CheckTrader(Player, Town);
	if (Receipt.Result != EDAStallResult::Ok)
	{
		return Receipt;
	}
	const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this);
	UDAInventoryComponent* Bags = Player.GetInventoryComponent();
	UDAWalletComponent* Wallet = Player.GetWalletComponent();
	UDATownSubsystem* Towns = UDATownSubsystem::Get(this);
	if (!Catalog || !Bags || !Wallet || !Towns)
	{
		Receipt.Result = EDAStallResult::Closed;
		return Receipt;
	}
	DAStallSubsystemPrivate::FStallPlayerAccount Account(UDAMarketComponent::MakeTraderId(&Player), *Bags, *Wallet, *Catalog);
	int64 ListingId = 0;
	int64 Sink = 0;
	const DAStallSubsystemPrivate::FStallJournal Journal(*this, Market);
	Receipt.Result = Market.Post(*Catalog, Goods, GetDefault<UDAEconomySettings>()->Stalls, Towns->GetMutableTreasury(), Account, Player.GetPlayerName(),
		Town, ItemId, Quantity, UnitPrice, Wear, ListingId, Receipt.Coins, Sink);
	Journal.Finish(Receipt.Result == EDAStallResult::Ok ? Sink : 0);
	if (Receipt.Result == EDAStallResult::Ok)
	{
		if (UDAEconomySubsystem* Economy = Sink > 0 ? UDAEconomySubsystem::Get(this) : nullptr)
		{
			Economy->RecordSink(TEXT("StallFees"), Sink);
		}
		RefreshKeepers(Town);
		UE_LOG(LogDALivelihoods, Verbose, TEXT("Market stalls: %s listed %d %s (wear %d) at %lld in %s (listing %lld, fee %lld)"), *Player.GetPlayerName(), Quantity,
			*ItemId.ToString(), Wear, UnitPrice, *Town.ToString(), ListingId, Receipt.Coins);
	}
	return Receipt;
}

FDAStallReceipt UDAStallSubsystem::Buy(ADAPlayerState& Player, int64 ListingId, int32 Quantity)
{
	FDAStallReceipt Receipt;
	Receipt.Action = EDAStallAction::Buy;
	Receipt.Quantity = Quantity;
	FName Town;
	Receipt.Result = CheckTrader(Player, Town);
	if (Receipt.Result != EDAStallResult::Ok)
	{
		return Receipt;
	}
	const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this);
	UDAInventoryComponent* Bags = Player.GetInventoryComponent();
	UDAWalletComponent* Wallet = Player.GetWalletComponent();
	UDATownSubsystem* Towns = UDATownSubsystem::Get(this);
	if (!Catalog || !Bags || !Wallet || !Towns)
	{
		Receipt.Result = EDAStallResult::Closed;
		return Receipt;
	}
	DAStallSubsystemPrivate::FStallPlayerAccount Account(UDAMarketComponent::MakeTraderId(&Player), *Bags, *Wallet, *Catalog);
	FDAStallSale Sale;
	const DAStallSubsystemPrivate::FStallJournal Journal(*this, Market);
	Receipt.Result = Market.Buy(GetDefault<UDAEconomySettings>()->Stalls, Towns->GetMutableTreasury(), Account, Town, ListingId, Quantity, Sale);
	Journal.Finish(0);
	if (Receipt.Result == EDAStallResult::Ok)
	{
		if (UDAEconomySubsystem* Economy = UDAEconomySubsystem::Get(this))
		{
			// The stall price is the seller's asking price, the same for every buyer; the watch looks at who sells to whom.
			FDATradeObservation Trade;
			Trade.Venue = Town;
			Trade.ItemId = Sale.ItemId;
			Trade.Buyer = FName(*FString::Printf(TEXT("Player:%s"), *Sale.Buyer.Key.ToString()));
			Trade.Seller = FName(*FString::Printf(TEXT("Player:%s"), *Sale.Seller.Key.ToString()));
			Trade.Quantity = Sale.Quantity;
			Trade.UnitPrice = Sale.Quantity > 0 ? Sale.Price / Sale.Quantity : 0;
			Economy->ObserveTrade(Trade);
		}
		Receipt.ItemId = Sale.ItemId;
		Receipt.Coins = Sale.Price;
		if (Sale.bSoldOut)
		{
			RefreshKeepers(Town);
		}
		Notify(Sale.Seller, FText::Format(NSLOCTEXT("DALivelihoods", "StallSold", "Sold {0} {1} at the {2} market. Your takings wait there."),
			FText::AsNumber(Sale.Quantity), ItemName(Sale.ItemId), DAStallSubsystemPrivate::TownName(Town)), false);
		OnSale.Broadcast(Sale);
		UE_LOG(LogDALivelihoods, Verbose, TEXT("Market stalls: %s bought %d %s in %s for %lld (tax %lld)"), *Player.GetPlayerName(), Quantity,
			*Sale.ItemId.ToString(), *Town.ToString(), Sale.Price, Sale.Tax);
	}
	return Receipt;
}

FDAStallReceipt UDAStallSubsystem::Cancel(ADAPlayerState& Player, int64 ListingId)
{
	FDAStallReceipt Receipt;
	Receipt.Action = EDAStallAction::Cancel;
	FName Town;
	Receipt.Result = CheckTrader(Player, Town);
	if (Receipt.Result != EDAStallResult::Ok)
	{
		return Receipt;
	}
	FDAStallListing Listing;
	Receipt.Result = Market.Cancel(UDAMarketComponent::MakeTraderId(&Player), ListingId, Listing);
	if (Receipt.Result == EDAStallResult::Ok)
	{
		Receipt.ItemId = Listing.ItemId;
		Receipt.Quantity = Listing.Quantity;
		RefreshKeepers(Listing.Town);
	}
	return Receipt;
}

FDAStallReceipt UDAStallSubsystem::Collect(ADAPlayerState& Player)
{
	FDAStallReceipt Receipt;
	Receipt.Action = EDAStallAction::Collect;
	FName Town;
	Receipt.Result = CheckTrader(Player, Town);
	if (Receipt.Result != EDAStallResult::Ok)
	{
		return Receipt;
	}
	const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this);
	UDAInventoryComponent* Bags = Player.GetInventoryComponent();
	UDAWalletComponent* Wallet = Player.GetWalletComponent();
	if (!Catalog || !Bags || !Wallet)
	{
		Receipt.Result = EDAStallResult::Closed;
		return Receipt;
	}
	DAStallSubsystemPrivate::FStallPlayerAccount Account(UDAMarketComponent::MakeTraderId(&Player), *Bags, *Wallet, *Catalog);
	FDAMarketCollectResult Collected;
	const DAStallSubsystemPrivate::FStallJournal Journal(*this, Market);
	Receipt.Result = Market.Collect(Account, Town, Collected);
	Journal.Finish(0);
	Receipt.Coins = Collected.CoinsCollected;
	Receipt.bSomethingLeft = Collected.bSomethingLeft;
	int64 NumItems = 0;
	for (const FDAMarketClaimItem& Item : Collected.ItemsCollected)
	{
		NumItems += Item.Count;
	}
	Receipt.Quantity = static_cast<int32>(FMath::Min<int64>(NumItems, MAX_int32));
	return Receipt;
}

// ---- Words ----

FText UDAStallSubsystem::ItemName(FName ItemId) const
{
	const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this);
	const UDAItemDefinition* Item = Catalog ? Catalog->FindItemDefinition(ItemId) : nullptr;
	return Item && !Item->DisplayName.IsEmpty() ? Item->DisplayName : FText::FromName(ItemId);
}

void UDAStallSubsystem::Notify(const FDATraderId& Trader, const FText& Text, bool bBad) const
{
	const UWorld* World = GetWorld();
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	if (!GameState)
	{
		return;
	}
	for (APlayerState* PlayerState : GameState->PlayerArray)
	{
		ADAPlayerState* Player = Cast<ADAPlayerState>(PlayerState);
		if (Player && Player->GetInteractionComponent() && UDAMarketComponent::MakeTraderId(Player) == Trader)
		{
			Player->GetInteractionComponent()->ServerNotify(Text, bBad);
			return;
		}
	}
}

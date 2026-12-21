// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Loot/DABarrowChest.h"
#include "Components/StaticMeshComponent.h"
#include "DAPlayerState.h"
#include "Dice/DADiceSubsystem.h"
#include "Economy/DAWalletComponent.h"
#include "Engine/World.h"
#include "Items/DAInventoryComponent.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Math/RandomStream.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

bool FDABarrowChestLogic::EvaluateUnlock(const int32 LockDC, const int32 Modifier, FRandomStream& Stream,
	const int32 CoinMin, const int32 CoinMax, int64& OutCoinsAwarded)
{
	OutCoinsAwarded = 0;
	const FDADiceRollResult Roll = UDADiceSubsystem::RollD20(
		Modifier, FMath::Max(1, LockDC), EDADiceRollMode::Normal, TEXT("BarrowLockpick"), &Stream);
	if (!Roll.bSuccess)
	{
		return false;
	}

	const int32 SafeMin = FMath::Max(0, CoinMin);
	const int32 SafeMax = FMath::Max(SafeMin, CoinMax);
	OutCoinsAwarded = SafeMax > SafeMin ? Stream.RandRange(SafeMin, SafeMax) : SafeMin;
	return true;
}

ADABarrowChest::ADABarrowChest()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetNetUpdateFrequency(1.f);
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
}

void ADABarrowChest::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADABarrowChest, bOpened);
}

FText ADABarrowChest::GetInteractionPrompt(const APawn* Interactor) const
{
	if (bOpened)
	{
		return FText::GetEmpty();
	}
	return FText::Format(
		NSLOCTEXT("DarkAge", "BarrowChestPrompt", "Pick Lock (DC {0})"),
		FText::AsNumber(LockDC));
}

void ADABarrowChest::OnInteractLocal(APawn* Interactor)
{
	if (bOpened)
	{
		return;
	}
	if (UDAInteractionComponent* Interaction = UDAInteractionComponent::FindFor(Interactor))
	{
		Interaction->RequestInteract(this);
	}
}

EDAInteractResult ADABarrowChest::ServerInteract(ADAPlayerState& Player, APawn& Pawn)
{
	if (!HasAuthority())
	{
		return EDAInteractResult::InvalidTarget;
	}
	if (bOpened)
	{
		return EDAInteractResult::NotAvailable;
	}

	const UWorld* World = GetWorld();
	const double NowSeconds = World ? World->GetTimeSeconds() : 0.0;
	if (const double* LastAttempt = LastAttemptByPlayer.Find(&Player))
	{
		if (NowSeconds - *LastAttempt < PerPlayerCooldownSeconds)
		{
			return EDAInteractResult::TooFrequent;
		}
	}
	LastAttemptByPlayer.Add(&Player, NowSeconds);

	++AttemptCounter;
	const uint64 Seed = (static_cast<uint64>(GetTypeHash(GetFName())) << 32)
		^ (static_cast<uint64>(AttemptCounter) * 0x9E3779B97F4A7C15ull)
		^ static_cast<uint64>(GFrameCounter);
	FRandomStream Stream(static_cast<int32>(Seed ^ (Seed >> 32)));

	int64 CoinsAwarded = 0;
	if (!FDABarrowChestLogic::EvaluateUnlock(LockDC, 0, Stream, CoinRewardMin, CoinRewardMax, CoinsAwarded))
	{
		return EDAInteractResult::MissingRequirement;
	}

	if (CoinsAwarded > 0)
	{
		if (UDAWalletComponent* Wallet = Player.GetWalletComponent())
		{
			Wallet->AddCoins(CoinsAwarded);
		}
	}

	if (!BonusItemId.IsNone() && BonusItemCount > 0)
	{
		const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this);
		UDAInventoryComponent* Inventory = Player.GetInventoryComponent();
		if (Catalog && Inventory && Catalog->FindItemDefinition(BonusItemId))
		{
			Inventory->AddItem(BonusItemId, BonusItemCount);
		}
	}

	bOpened = true;
	OnRep_Opened();

	if (RespawnSeconds > 0.f && World)
	{
		World->GetTimerManager().SetTimer(RespawnTimer, this, &ADABarrowChest::ResetChest, RespawnSeconds, false);
	}
	return EDAInteractResult::Ok;
}

void ADABarrowChest::OnRep_Opened()
{
	OnChestStateChanged(bOpened);
}

void ADABarrowChest::ResetChest()
{
	if (!HasAuthority())
	{
		return;
	}
	bOpened = false;
	LastAttemptByPlayer.Reset();
	OnRep_Opened();
}

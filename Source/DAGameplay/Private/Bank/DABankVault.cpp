// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Bank/DABankVault.h"
#include "Bank/DABankPersistence.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"
#include "DAPlayerState.h"
#include "Economy/DACoinPurse.h"
#include "Economy/DAEconomyJournal.h"
#include "Economy/DAEconomySubsystem.h"
#include "Economy/DAWalletComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Items/DAInventoryComponent.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Loop/DALoopEvents.h"
#include "Net/UnrealNetwork.h"

UDABankComponent::UDABankComponent()
{
	SetIsReplicatedByDefault(true);
	VaultInventory.Initialize(DefaultVaultSlots, 0.f);
}

void UDABankComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UDABankComponent, VaultInventory, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UDABankComponent, StoredCoins, COND_OwnerOnly);
}

EDAInventoryResult UDABankComponent::TransferItem(const FDAItemCatalog& Catalog, FDAInventory& From, FDAInventory& To, FName ItemId, int32 Count)
{
	if (Count <= 0 || ItemId.IsNone())
	{
		return EDAInventoryResult::InvalidCount;
	}
	return FDAInventory::Transfer(Catalog, From, To, ItemId, Count);
}

EDAInventoryResult UDABankComponent::ServerDepositItem(UDAInventoryComponent& PlayerInv, FName ItemId, int32 Count)
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return EDAInventoryResult::UnknownItem;
	}
	const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this);
	if (!Catalog)
	{
		return EDAInventoryResult::UnknownItem;
	}
	FDAInventory PlayerCopy = PlayerInv.GetInventory();
	FDAInventory VaultCopy = VaultInventory;
	const EDAInventoryResult Res = TransferItem(*Catalog, PlayerCopy, VaultCopy, ItemId, Count);
	if (Res != EDAInventoryResult::Success)
	{
		return Res;
	}
	const EDAInventoryResult Commit = PlayerInv.CommitServerInventory(PlayerCopy);
	if (Commit == EDAInventoryResult::Success)
	{
		VaultInventory = MoveTemp(VaultCopy);
		OnBankChanged.Broadcast();
	}
	return Commit;
}

EDAInventoryResult UDABankComponent::ServerWithdrawItem(UDAInventoryComponent& PlayerInv, FName ItemId, int32 Count)
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return EDAInventoryResult::UnknownItem;
	}
	const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this);
	if (!Catalog)
	{
		return EDAInventoryResult::UnknownItem;
	}
	FDAInventory VaultCopy = VaultInventory;
	FDAInventory PlayerCopy = PlayerInv.GetInventory();
	const EDAInventoryResult Res = TransferItem(*Catalog, VaultCopy, PlayerCopy, ItemId, Count);
	if (Res != EDAInventoryResult::Success)
	{
		return Res;
	}
	const EDAInventoryResult Commit = PlayerInv.CommitServerInventory(PlayerCopy);
	if (Commit == EDAInventoryResult::Success)
	{
		VaultInventory = MoveTemp(VaultCopy);
		OnBankChanged.Broadcast();
	}
	return Commit;
}

bool UDABankComponent::ServerDepositCoins(UDAWalletComponent& Wallet, int64 Amount)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || Amount <= 0 || !Wallet.CanAfford(Amount) || StoredCoins > FDACoinPurse::MaxCoins - Amount)
	{
		return false;
	}
	FDAEconomyReasonScope Why(DAEconomyReasons::Bank);
	if (!Wallet.RemoveCoins(Amount))
	{
		return false;
	}
	StoredCoins += Amount;
	if (UDAEconomySubsystem* Economy = UDAEconomySubsystem::Get(this))
	{
		Economy->PostCoin(DAEconomyHolders::PlayerBanks, Amount);
	}
	OnBankChanged.Broadcast();
	return true;
}

bool UDABankComponent::ServerWithdrawCoins(UDAWalletComponent& Wallet, int64 Amount)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || Amount <= 0 || StoredCoins < Amount)
	{
		return false;
	}
	FDAEconomyReasonScope Why(DAEconomyReasons::Bank);
	if (!Wallet.AddCoins(Amount))
	{
		return false;
	}
	StoredCoins -= Amount;
	if (UDAEconomySubsystem* Economy = UDAEconomySubsystem::Get(this))
	{
		Economy->PostCoin(DAEconomyHolders::PlayerBanks, -Amount);
	}
	OnBankChanged.Broadcast();
	return true;
}

bool UDABankComponent::RestoreFromSave(const FDASavedBank& Saved, FString& OutError)
{
	const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this);
	if (!GetOwner() || !GetOwner()->HasAuthority() || !Catalog)
	{
		OutError = TEXT("bank: not on the server, or no item catalog");
		return false;
	}
	if (!DABankPersistence::Restore(Saved, *Catalog, VaultInventory, StoredCoins, OutError))
	{
		return false;
	}
	OnBankChanged.Broadcast();
	return true;
}

void UDABankComponent::OnRep_VaultInventory()
{
	OnBankChanged.Broadcast();
}

void UDABankComponent::OnRep_StoredCoins()
{
	OnBankChanged.Broadcast();
}

void UDABankComponent::RequestDepositItem_Implementation(FName ItemId, int32 Count)
{
	ADAPlayerState* PS = Cast<ADAPlayerState>(GetOwner());
	APawn* Pawn = PS ? PS->GetPawn() : nullptr;
	UDAInventoryComponent* Inv = PS ? PS->GetInventoryComponent() : nullptr;
	if (Pawn && Inv && ADABankVault::FindVaultInReach(*Pawn))
	{
		ServerDepositItem(*Inv, ItemId, Count);
	}
}

void UDABankComponent::RequestWithdrawItem_Implementation(FName ItemId, int32 Count)
{
	ADAPlayerState* PS = Cast<ADAPlayerState>(GetOwner());
	APawn* Pawn = PS ? PS->GetPawn() : nullptr;
	UDAInventoryComponent* Inv = PS ? PS->GetInventoryComponent() : nullptr;
	if (Pawn && Inv && ADABankVault::FindVaultInReach(*Pawn))
	{
		ServerWithdrawItem(*Inv, ItemId, Count);
	}
}

void UDABankComponent::RequestDepositCoins_Implementation(int64 Amount)
{
	ADAPlayerState* PS = Cast<ADAPlayerState>(GetOwner());
	APawn* Pawn = PS ? PS->GetPawn() : nullptr;
	UDAWalletComponent* Wallet = PS ? PS->GetWalletComponent() : nullptr;
	if (Pawn && Wallet && ADABankVault::FindVaultInReach(*Pawn))
	{
		ServerDepositCoins(*Wallet, Amount);
	}
}

void UDABankComponent::RequestWithdrawCoins_Implementation(int64 Amount)
{
	ADAPlayerState* PS = Cast<ADAPlayerState>(GetOwner());
	APawn* Pawn = PS ? PS->GetPawn() : nullptr;
	UDAWalletComponent* Wallet = PS ? PS->GetWalletComponent() : nullptr;
	if (Pawn && Wallet && ADABankVault::FindVaultInReach(*Pawn))
	{
		ServerWithdrawCoins(*Wallet, Amount);
	}
}

ADABankVault::ADABankVault()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
	// An engine shape until a pack mesh is drawn over it (DarkAge Placeholder Art). The interaction prompt is a visibility
	// sweep, so without a shape nobody could use this at all.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaceholderMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (PlaceholderMesh.Succeeded())
	{
		Mesh->SetStaticMesh(PlaceholderMesh.Object);
	}
	VaultName = NSLOCTEXT("DarkAge", "TownBankName", "Town Bank Vault");
}

const ADABankVault* ADABankVault::FindVaultInReach(const AActor& Body, float MaxRange)
{
	const UWorld* World = Body.GetWorld();
	if (!World)
	{
		return nullptr;
	}
	const FVector Loc = Body.GetActorLocation();
	const float MaxDistSq = FMath::Square(FMath::Max(50.f, MaxRange));
	const ADABankVault* Best = nullptr;
	float BestDistSq = MaxDistSq;
	for (TActorIterator<ADABankVault> It(const_cast<UWorld*>(World)); It; ++It)
	{
		const ADABankVault* Candidate = *It;
		if (!Candidate)
		{
			continue;
		}
		const float DistSq = FVector::DistSquared(Loc, Candidate->GetActorLocation());
		if (DistSq <= BestDistSq)
		{
			BestDistSq = DistSq;
			Best = Candidate;
		}
	}
	return Best;
}

FText ADABankVault::GetInteractionPrompt(const APawn* Interactor) const
{
	return FText::Format(NSLOCTEXT("DarkAge", "BankPrompt", "[E] Open {0}"), VaultName);
}

void ADABankVault::OnInteractLocal(APawn* Interactor)
{
	FDALoopClientEvents::OnOpenBank().Broadcast(this, Interactor);
}

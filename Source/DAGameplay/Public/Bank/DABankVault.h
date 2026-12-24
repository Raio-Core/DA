// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Interaction/DAInteractable.h"
#include "Items/DAInventory.h"
#include "DABankVault.generated.h"

class UDAInventoryComponent;
struct FDASavedBank;
class UDAWalletComponent;
class UStaticMeshComponent;

/**
 * Per-player town bank storage (Stage 2.0 Economy & Storage).
 * Holds safe item slots and stored coin on the server, surviving zone deaths, logout and restarts (DABankPersistence).
 * One account per player: what is put in at one town's vault can be taken out at any other.
 */
UCLASS(ClassGroup = (DA), meta = (BlueprintSpawnableComponent))
class DAGAMEPLAY_API UDABankComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDABankComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	static constexpr int32 DefaultVaultSlots = 40;

	/** Pure, all-or-nothing item deposit between two FDAInventory structs (testable without a world). Items keep their wear. */
	static EDAInventoryResult TransferItem(const FDAItemCatalog& Catalog, FDAInventory& From, FDAInventory& To, FName ItemId, int32 Count);

	/** Server: deposits Count of ItemId from PlayerInv into the player's bank vault. */
	EDAInventoryResult ServerDepositItem(UDAInventoryComponent& PlayerInv, FName ItemId, int32 Count);

	/** Server: withdraws Count of ItemId from the player's bank vault into PlayerInv. */
	EDAInventoryResult ServerWithdrawItem(UDAInventoryComponent& PlayerInv, FName ItemId, int32 Count);

	/** Server: deposits Amount coins from Wallet into the bank vault. */
	bool ServerDepositCoins(UDAWalletComponent& Wallet, int64 Amount);

	/** Server: withdraws Amount coins from the bank vault into Wallet. */
	bool ServerWithdrawCoins(UDAWalletComponent& Wallet, int64 Amount);

	/** Server: replaces the vault and its coin with a loaded save. False (with a reason, and no change) if it can't all be put back. */
	bool RestoreFromSave(const FDASavedBank& Saved, FString& OutError);

	/** Client -> Server validated bank requests (require an ADABankVault within reach). */
	UFUNCTION(Server, Reliable, BlueprintCallable, Category = "Bank|Requests")
	void RequestDepositItem(FName ItemId, int32 Count);

	UFUNCTION(Server, Reliable, BlueprintCallable, Category = "Bank|Requests")
	void RequestWithdrawItem(FName ItemId, int32 Count);

	UFUNCTION(Server, Reliable, BlueprintCallable, Category = "Bank|Requests")
	void RequestDepositCoins(int64 Amount);

	UFUNCTION(Server, Reliable, BlueprintCallable, Category = "Bank|Requests")
	void RequestWithdrawCoins(int64 Amount);

	UFUNCTION(BlueprintPure, Category = "Bank")
	int32 GetStoredItemCount(FName ItemId) const { return VaultInventory.CountItem(ItemId); }

	UFUNCTION(BlueprintPure, Category = "Bank")
	int64 GetStoredCoins() const { return StoredCoins; }

	const FDAInventory& GetVaultInventory() const { return VaultInventory; }

	DECLARE_MULTICAST_DELEGATE(FDAOnBankChangedNative);
	FDAOnBankChangedNative OnBankChanged;

protected:
	UFUNCTION()
	void OnRep_VaultInventory();

	UFUNCTION()
	void OnRep_StoredCoins();

	UPROPERTY(ReplicatedUsing = OnRep_VaultInventory)
	FDAInventory VaultInventory;

	UPROPERTY(ReplicatedUsing = OnRep_StoredCoins)
	int64 StoredCoins = 0;
};

/**
 * Placeable town bank vault actor. Players interact within reach to open or use town storage.
 */
UCLASS(Blueprintable)
class DAGAMEPLAY_API ADABankVault : public AActor, public IDAInteractable
{
	GENERATED_BODY()

public:
	ADABankVault();

	static const ADABankVault* FindVaultInReach(const AActor& Body, float MaxRange = 450.f);

	// IDAInteractable
	virtual FText GetInteractionPrompt(const APawn* Interactor) const override;
	virtual float GetInteractionRange() const override { return InteractionRange; }
	virtual void OnInteractLocal(APawn* Interactor) override;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bank")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bank")
	FText VaultName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bank", meta = (ClampMin = "50.0", Units = "cm"))
	float InteractionRange = 250.f;
};

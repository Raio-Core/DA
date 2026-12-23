// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Crafting/DACraftQuality.h"
#include "Components/ActorComponent.h"
#include "Net/Serialization/FastArraySerializer.h"
#include "Items/DAConsumable.h"
#include "Items/DAInventory.h"
#include "DAInventoryComponent.generated.h"

class UDAInventoryComponent;

/** Replicated copy of one slot. Entries are keyed by SlotIndex and created once per slot. */
USTRUCT()
struct DAGAMEPLAY_API FDAInventorySlotEntry : public FFastArraySerializerItem
{
	GENERATED_BODY()

	UPROPERTY()
	int32 SlotIndex = INDEX_NONE;

	UPROPERTY()
	FDAInventorySlot Slot;

	void PostReplicatedAdd(const struct FDAInventoryList& InArraySerializer);
	void PostReplicatedChange(const struct FDAInventoryList& InArraySerializer);
	void PreReplicatedRemove(const struct FDAInventoryList& InArraySerializer);
};

/** Delta-replicated slot list. Only changed slots go over the wire. */
USTRUCT()
struct DAGAMEPLAY_API FDAInventoryList : public FFastArraySerializer
{
	GENERATED_BODY()

	FDAInventoryList() = default;
	explicit FDAInventoryList(UDAInventoryComponent* InOwner) : Owner(InOwner) {}

	bool NetDeltaSerialize(FNetDeltaSerializeInfo& DeltaParms)
	{
		return FFastArraySerializer::FastArrayDeltaSerialize<FDAInventorySlotEntry, FDAInventoryList>(Entries, DeltaParms, *this);
	}

	UPROPERTY()
	TArray<FDAInventorySlotEntry> Entries;

	UPROPERTY(NotReplicated)
	TObjectPtr<UDAInventoryComponent> Owner = nullptr;
};

template<>
struct TStructOpsTypeTraits<FDAInventoryList> : public TStructOpsTypeTraitsBase2<FDAInventoryList>
{
	enum
	{
		WithNetDeltaSerializer = true,
	};
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDAOnInventorySlotChanged, int32, SlotIndex);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDAOnInventoryRequestRejected, EDAInventoryResult, Reason);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDAOnItemUsed, FName, ItemId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDAOnCraftStarted, FName, RecipeId, float, Seconds);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDAOnCraftFinished, FName, RecipeId, EDAInventoryResult, Result);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDAOnCraftQualityRolled, FName, RecipeId, const FDACraftQualityRoll&, Roll);

/**
 * A player's inventory: a thin wrapper around FDAInventory that the server changes and the owning
 * client sees through delta replication.
 *
 * Authority: only the server mutates. Clients call the Request* functions, which send a Server RPC
 * carrying intent only (slot indices, counts, a recipe ID). The server re-checks every request against
 * its own copy and the item catalog; nothing the client sends describes an item.
 * Adding items (loot, rewards, trades) is server-only and has no client entry point.
 *
 * Lives on ADAPlayerState so it survives death and respawn; death-drop rules decide what leaves it.
 */
UCLASS(ClassGroup = (DA), meta = (BlueprintSpawnableComponent))
class DAGAMEPLAY_API UDAInventoryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDAInventoryComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// ---- Read (client and server) ----

	/** The local copy: authoritative on the server, replicated on the owning client. */
	const FDAInventory& GetInventory() const { return Inventory; }

	UFUNCTION(BlueprintPure, Category = "Inventory")
	TArray<FDAInventorySlot> GetSlots() const { return Inventory.Slots; }

	UFUNCTION(BlueprintPure, Category = "Inventory")
	int32 CountItem(FName ItemId) const { return Inventory.CountItem(ItemId); }

	/** How many are as new. Traders and quest givers only take these. */
	UFUNCTION(BlueprintPure, Category = "Inventory")
	int32 CountUnwornItem(FName ItemId) const { return Inventory.CountUnwornItem(ItemId); }

	UFUNCTION(BlueprintPure, Category = "Inventory")
	float GetTotalWeight() const;

	UFUNCTION(BlueprintPure, Category = "Inventory")
	bool IsCrafting() const { return !ActiveRecipeId.IsNone(); }

	// ---- Server-only mutations (no client entry point) ----

	/** Gives items to this inventory. All or nothing. Server only. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Inventory")
	EDAInventoryResult AddItem(FName ItemId, int32 Count);

	/** Takes items from this inventory. All or nothing. Server only. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Inventory")
	EDAInventoryResult RemoveItem(FName ItemId, int32 Count);

	/** RemoveItem that only takes items that are as new. Server only. */
	EDAInventoryResult RemoveUnwornItem(FName ItemId, int32 Count);

	/**
	 * Server only, C++ only. Replaces the inventory with Updated, a copy another server system (equipment) has
	 * already changed with the FDAInventory rules as part of a combined, all-or-nothing operation.
	 * Refused unless Updated has the same slots and weight limit. Not exposed to Blueprints or clients.
	 */
	EDAInventoryResult CommitServerInventory(const FDAInventory& Updated);

	// ---- Client requests (sent to the server, validated there) ----

	/** Move, split, merge or swap. Count must not exceed what the source slot holds. */
	UFUNCTION(BlueprintCallable, Category = "Inventory|Requests")
	void RequestMoveItem(int32 FromSlot, int32 ToSlot, int32 Count);

	/** Destroys Count items in a slot. */
	UFUNCTION(BlueprintCallable, Category = "Inventory|Requests")
	void RequestDiscardFromSlot(int32 SlotIndex, int32 Count);

	/** Eats or applies one of the item in a slot (see UDAItemDefinition::Consumable). Nothing is spent if it would do nothing. */
	UFUNCTION(BlueprintCallable, Category = "Inventory|Requests")
	void RequestUseItem(int32 SlotIndex);

	/** Starts a timed craft. The server consumes inputs and produces outputs when the time is up. */
	UFUNCTION(BlueprintCallable, Category = "Inventory|Requests")
	void RequestCraft(const FPrimaryAssetId& RecipeId);

	// ---- Events ----

	/** A slot changed. Fires on the server and on the owning client. */
	UPROPERTY(BlueprintAssignable, Category = "Inventory")
	FDAOnInventorySlotChanged OnSlotChanged;

	/** The server turned down one of this client's requests. Fires on the owning client. */
	UPROPERTY(BlueprintAssignable, Category = "Inventory")
	FDAOnInventoryRequestRejected OnRequestRejected;

	/** One of this item was used up. Fires on the owning client. */
	UPROPERTY(BlueprintAssignable, Category = "Inventory")
	FDAOnItemUsed OnItemUsed;

	/** Fires on the server and the owning client. */
	UPROPERTY(BlueprintAssignable, Category = "Inventory")
	FDAOnCraftStarted OnCraftStarted;

	/** Fires on the server and the owning client. */
	UPROPERTY(BlueprintAssignable, Category = "Inventory")
	FDAOnCraftFinished OnCraftFinished;

	/**
	 * How well a finished craft came out. Fires on the server and the owning client, just after OnCraftFinished, for
	 * crafts that roll (see FDACraftQualityRules). The item itself doesn't record it yet.
	 */
	UPROPERTY(BlueprintAssignable, Category = "Inventory")
	FDAOnCraftQualityRolled OnCraftQualityRolled;

	// ---- Saving (server only, C++ only) ----

	/**
	 * Replaces the inventory with a saved one when the player's record loads. Slots are copied by index into this
	 * component's own slot layout; items from saved slots past the end are stacked into free space. If anything
	 * would not fit, nothing changes and NotEnoughSpace is returned, so no saved item is ever dropped.
	 * Used only by UDAPersistenceSubsystem.
	 */
	EDAInventoryResult RestoreFromSave(TConstArrayView<FDAInventorySlot> SavedSlots);

protected:
	// ---- Tuning (Blueprint defaults only) ----

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Inventory|Tuning", meta = (ClampMin = "1", ClampMax = "512", UIMin = "1"))
	int32 SlotCount = 30;

	/** 0 means no weight limit. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Inventory|Tuning", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float MaxWeight = 0.f;

private:
	friend struct FDAInventorySlotEntry;

	UFUNCTION(Server, Reliable)
	void ServerMoveItem(int32 FromSlot, int32 ToSlot, int32 Count);

	UFUNCTION(Server, Reliable)
	void ServerDiscardFromSlot(int32 SlotIndex, int32 Count);

	/** ItemId is what the client saw in the slot, so a slot that changed on the way is refused, not eaten. */
	UFUNCTION(Server, Reliable)
	void ServerUseItem(int32 SlotIndex, FName ItemId);

	UFUNCTION(Server, Reliable)
	void ServerRequestCraft(const FPrimaryAssetId& RecipeId);

	/** Unreliable so a client spamming bad requests cannot fill its own reliable buffer from our side. */
	UFUNCTION(Client, Unreliable)
	void ClientRequestRejected(EDAInventoryResult Reason);

	UFUNCTION(Client, Unreliable)
	void ClientItemUsed(FName ItemId);

	UFUNCTION(Client, Reliable)
	void ClientCraftStarted(FName RecipeId, float Seconds);

	UFUNCTION(Client, Reliable)
	void ClientCraftFinished(FName RecipeId, EDAInventoryResult Result);

	UFUNCTION(Client, Reliable)
	void ClientCraftQualityRolled(FName RecipeId, const FDACraftQualityRoll& Roll);

	bool HasServerAuthority() const;
	const FDAItemCatalog* GetCatalog() const;

	/** Server: after any successful change, copy changed slots into the replicated list. */
	void SyncReplicatedSlots();

	/** Server: report a refused request to the owning client. */
	void RejectRequest(const TCHAR* What, EDAInventoryResult Reason);

	/** Server: the craft timer fired. Re-checks everything (station included), then crafts. */
	void FinishCraft();

	/** The mark for what this player is finishing now, with the tier of Roll. Unset when marks are switched off. */
	FDAItemProvenance MakeMakersMark(const TOptional<FDACraftQualityRoll>& Roll) const;

	/** Server: checks and uses one of ItemId from a slot. Anything but Success changed nothing. */
	EDAInventoryResult UseFromSlot(int32 SlotIndex, FName ItemId);
>>>>>>> feature/usable-consumables

	/** The body whose position decides station recipes: the owning player state's pawn, or null. */
	const AActor* GetCraftingBody() const;

	/** Server: gives the inventory its slots and the replicated list its entries, once. */
	void EnsureServerInitialized();

	/** Client: apply one replicated entry to the local copy. */
	void HandleReplicatedEntry(const FDAInventorySlotEntry& Entry);

	/** Authoritative on the server; rebuilt from replication on the owning client. Not replicated itself. */
	UPROPERTY(Transient)
	FDAInventory Inventory;

	/** Owner-only replicated mirror of Inventory.Slots. */
	UPROPERTY(Replicated)
	FDAInventoryList ReplicatedSlots;

	/** The recipe being crafted, or None. Set on the server, mirrored to the owning client by RPC. */
	FName ActiveRecipeId;
	FTimerHandle CraftTimerHandle;

	/** Server: world time at which each kind of consumable may be used again. */
	TMap<EDAConsumableKind, double> ConsumableReadyTimes;

	bool bServerInitialized = false;
};

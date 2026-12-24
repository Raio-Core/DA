// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/TimerHandle.h"
#include "GameplayEffectTypes.h"
#include "Templates/Function.h"
#include "Items/DADurability.h"
#include "Items/DAEquipment.h"
#include "Items/DARepair.h"
#include "DAEquipmentComponent.generated.h"

class UAbilitySystemComponent;
class UDAInventoryComponent;
struct FDASavedGear;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDAOnEquipmentSlotChanged, int32, SlotIndex);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDAOnEquipmentRequestRejected, EDAEquipmentResult, Reason);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDAOnRepairStarted, int32, EquipSlot, float, Seconds);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDAOnRepairResult, int32, EquipSlot, EDARepairResult, Result);

/**
 * A player's worn gear: a thin wrapper around FDAEquipment on ADAPlayerState, next to the inventory and the
 * ability system, so gear and its stats survive death and respawn until a death-drop rule takes them.
 *
 * Authority: only the server changes equipment. Clients call the Request* functions, which send a Server RPC
 * carrying slot indices only. The server re-checks the request against its own inventory, equipment, layout
 * and item catalog. Nothing the client sends names or describes an item.
 *
 * Stats: on the server, each worn item's EquippedEffects (Infinite gameplay effects) are applied to the
 * player's ability system when it goes on and removed when it comes off. Attributes replicate as usual.
 *
 * Replication: the owner gets the full contents. Everyone else gets only item IDs in slots the layout marks
 * visible (for drawing gear); Tether slots are hidden by default, so nobody can read off what will not drop.
 */
UCLASS(ClassGroup = (DA), meta = (BlueprintSpawnableComponent))
class DAGAMEPLAY_API UDAEquipmentComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDAEquipmentComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// ---- Read ----

	/** The slot layout: LayoutAsset if one is set, otherwise FDAEquipmentLayout::MakeDefault(). Same on every machine. */
	const FDAEquipmentLayout& GetLayout() const;

	/** Full contents. Authoritative on the server, replicated on the owning client, empty on other clients. */
	const FDAEquipment& GetEquipment() const { return Equipment; }

	UFUNCTION(BlueprintPure, Category = "Equipment")
	int32 NumSlots() const { return GetLayout().NumSlots(); }

	UFUNCTION(BlueprintPure, Category = "Equipment")
	FDAEquipmentSlotDefinition GetSlotDefinition(int32 SlotIndex) const;

	UFUNCTION(BlueprintPure, Category = "Equipment")
	bool IsTetherSlot(int32 SlotIndex) const { return GetLayout().IsTetherSlot(SlotIndex); }

	/** What is in a slot. Server and owning client only; None elsewhere. */
	UFUNCTION(BlueprintPure, Category = "Equipment")
	FName GetEquippedItem(int32 SlotIndex) const { return Equipment.GetItem(SlotIndex); }

	/** What other players see in a slot (None for hidden slots). Works on every machine; use it to draw gear. */
	UFUNCTION(BlueprintPure, Category = "Equipment")
	FName GetAppearanceItem(int32 SlotIndex) const;

	/**
	 * The weapon item that is wielded now: the first main-hand weapon among the slots that grant stats (a Tether slot
	 * stands in for an empty main hand). None = fighting unarmed. Server and owning client agree, so a predicted swing
	 * uses the same numbers the server checks.
	 */
	UFUNCTION(BlueprintPure, Category = "Equipment")
	FName GetWieldedWeaponItem() const;

	/** The slot GetWieldedWeaponItem comes from. INDEX_NONE = fighting unarmed. */
	UFUNCTION(BlueprintPure, Category = "Equipment")
	int32 GetWieldedWeaponSlot() const;

	/** How well the worn armour holds for its quality (FDAEquipment::GetArmourResistance). Damage is divided by it; 1 = as the items say. */
	UFUNCTION(BlueprintPure, Category = "Equipment")
	float GetArmourResistance() const;

	/**
	 * The slot holding the shield a raised guard uses: the first off-hand item tagged Item.Gear.Shield among the slots
	 * that grant stats. INDEX_NONE = no shield. A broken shield still counts here; ask GetSlotDurability.
	 */
	UFUNCTION(BlueprintPure, Category = "Equipment")
	int32 GetShieldSlot() const;

	/** Server: items in Tether slots, which death-drop rules must never take in any zone tier. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Equipment")
	TArray<FName> GetProtectedItems() const;

	/** Server: occupied slots that are not protected. Zone-tier loot rules decide which of these drop. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Equipment")
	TArray<int32> GetUnprotectedOccupiedSlots() const;

	// ---- Durability & Repair ----
	// Wear belongs to the item (FDAEquipment::Wear, FDAInventorySlot::Wear), so taking it off does not mend it.

	UFUNCTION(BlueprintPure, Category = "Equipment|Durability")
	int32 GetSlotDurability(int32 EquipSlot) const;

	/** Durability of the worn item when as new. Its quality counts (FDAQualityEffects::Durability). 0 = never wears. */
	UFUNCTION(BlueprintPure, Category = "Equipment|Durability")
	int32 GetSlotMaxDurability(int32 EquipSlot) const;

	UFUNCTION(BlueprintPure, Category = "Equipment|Durability")
	EDADurabilityCondition GetSlotCondition(int32 EquipSlot) const;

	UFUNCTION(BlueprintPure, Category = "Equipment|Durability")
	float GetSlotEffectiveness(int32 EquipSlot) const;

	/** Server: applies Amount wear to EquipSlot. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Equipment|Durability")
	bool ApplySlotWear(int32 EquipSlot, int32 Amount = 1);

	/**
	 * Could the wearer repair EquipSlot here and now? OutQuote holds the cost whenever there is one, also when the answer
	 * is no. Works on the server and the owning client, so the window shows what the server will check.
	 */
	EDARepairResult CheckRepair(int32 EquipSlot, FDARepairQuote& OutQuote) const;

	/** A repair is running. Server and owning client. */
	UFUNCTION(BlueprintPure, Category = "Equipment|Durability")
	bool IsRepairing() const { return RepairingSlot != INDEX_NONE; }

	/**
	 * Asks the server to repair the item in EquipSlot to full. Timed like a craft: checked when it starts and again when
	 * it ends, and the materials are only taken then. Answers through OnRepairStarted, OnRepairFinished and OnRepairRejected.
	 */
	UFUNCTION(Server, Reliable, BlueprintCallable, Category = "Equipment|Durability")
	void RequestRepairSlot(int32 EquipSlot);

	// ---- Server-only changes (no client entry point beyond the validated requests below) ----

	/** Wears one item from an inventory slot. If the equip slot is occupied, the old item goes back to the inventory. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Equipment")
	EDAEquipmentResult EquipFromInventory(int32 InventorySlot, int32 EquipSlot);

	/** Takes an item off into the inventory: into InventorySlot, or anywhere when it is -1. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Equipment")
	EDAEquipmentResult UnequipToInventory(int32 EquipSlot, int32 InventorySlot = -1);

	/** Moves an item between equipment slots, swapping if needed (for example into a Tether slot). */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Equipment")
	EDAEquipmentResult MoveEquipped(int32 FromSlot, int32 ToSlot);

	/**
	 * Server, C++ only. Empties a slot and returns the item ID and its wear without putting it anywhere, for death drops.
	 * Refuses protected (Tether) slots unless bAllowProtected, so a drop rule cannot take Tether gear by mistake.
	 */
	EDAEquipmentResult RemoveFromSlot(int32 SlotIndex, FName& OutItemId, bool bAllowProtected = false, int32* OutWear = nullptr,
		FDAItemProvenance* OutProvenance = nullptr);

	// ---- Client requests (sent to the server, validated there) ----

	UFUNCTION(BlueprintCallable, Category = "Equipment|Requests")
	void RequestEquip(int32 InventorySlot, int32 EquipSlot);

	/** InventorySlot -1 means anywhere it fits. */
	UFUNCTION(BlueprintCallable, Category = "Equipment|Requests")
	void RequestUnequip(int32 EquipSlot, int32 InventorySlot = -1);

	UFUNCTION(BlueprintCallable, Category = "Equipment|Requests")
	void RequestMoveEquipped(int32 FromSlot, int32 ToSlot);

	// ---- Events ----

	/** A slot changed. Fires on the server and the owning client (full contents), and on other clients for visible slots. */
	UPROPERTY(BlueprintAssignable, Category = "Equipment")
	FDAOnEquipmentSlotChanged OnSlotChanged;

	/** The server turned down one of this client's requests. Fires on the owning client. */
	UPROPERTY(BlueprintAssignable, Category = "Equipment")
	FDAOnEquipmentRequestRejected OnRequestRejected;

	/** Fires on the server and the owning client. */
	UPROPERTY(BlueprintAssignable, Category = "Equipment|Durability")
	FDAOnRepairStarted OnRepairStarted;

	/** A started repair ended, well or not. Fires on the server and the owning client. */
	UPROPERTY(BlueprintAssignable, Category = "Equipment|Durability")
	FDAOnRepairResult OnRepairFinished;

	/** The server would not start a repair. Fires on the owning client. */
	UPROPERTY(BlueprintAssignable, Category = "Equipment|Durability")
	FDAOnRepairResult OnRepairRejected;

	// ---- Saving (server only, C++ only) ----

	/**
	 * Puts on the gear from a player's save when their record loads, after their bags (see DAEquipmentPersistence::Restore
	 * for gear that no longer fits). False, with a reason and nothing changed, if an item would have been lost.
	 * Used only by UDAPersistenceSubsystem.
	 */
	bool RestoreFromSave(const TArray<FDASavedGear>& Gear, FString& OutError);

protected:
	// ---- Tuning (Blueprint defaults only) ----

	/** Which slots exist and what each accepts. Leave empty for the built-in default (ten gear slots + three Tether slots). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Equipment|Tuning")
	TObjectPtr<UDAEquipmentLayoutAsset> LayoutAsset;

private:
	UFUNCTION(Server, Reliable)
	void ServerEquip(int32 InventorySlot, int32 EquipSlot);

	UFUNCTION(Server, Reliable)
	void ServerUnequip(int32 EquipSlot, int32 InventorySlot);

	UFUNCTION(Server, Reliable)
	void ServerMoveEquipped(int32 FromSlot, int32 ToSlot);

	/** Unreliable so a client spamming bad requests cannot fill its own reliable buffer from our side. */
	UFUNCTION(Client, Unreliable)
	void ClientRequestRejected(EDAEquipmentResult Reason);

	UFUNCTION(Client, Reliable)
	void ClientRepairStarted(int32 EquipSlot, float Seconds);

	UFUNCTION(Client, Reliable)
	void ClientRepairFinished(int32 EquipSlot, EDARepairResult Result);

	/** Unreliable for the same reason as ClientRequestRejected. */
	UFUNCTION(Client, Unreliable)
	void ClientRepairRejected(int32 EquipSlot, EDARepairResult Reason);

	UFUNCTION()
	void OnRep_Equipment(const FDAEquipment& OldEquipment);

	UFUNCTION()
	void OnRep_AppearanceItems(const TArray<FName>& OldAppearanceItems);

	bool HasServerAuthority() const;
	const FDAItemCatalog* GetCatalog() const;
	UDAInventoryComponent* GetInventoryComponent() const;
	UAbilitySystemComponent* GetAbilitySystem() const;

	/** Server: sizes equipment, appearance and effect bookkeeping to the layout, once. */
	void EnsureServerInitialized();

	/** Server: runs Op on copies of equipment (and inventory when bUsesInventory) and commits both only if it succeeds. */
	EDAEquipmentResult RunServerChange(bool bUsesInventory, TFunctionRef<EDAEquipmentResult(const FDAItemCatalog&, FDAEquipment&, FDAInventory&)> Op);

	/** Server: stores NewEquipment, swaps gear effects and appearance for every slot that changed, and notifies. */
	void CommitEquipment(const FDAEquipment& NewEquipment);

	/** CheckRepair without the "already busy" part, for the end of a repair. */
	EDARepairResult CheckRepairIgnoringBusy(int32 EquipSlot, FDARepairQuote& OutQuote) const;

	/** Server: the repair timer fired. Checks everything again, then takes the materials and mends the item. */
	void FinishRepair();

	/** Server: applies the gear effects of the item in SlotIndex and appends their handles to OutHandles. */
	void ApplySlotEffects(int32 SlotIndex, TArray<FActiveGameplayEffectHandle>& OutHandles);

	/** Server: removes the given gear effects. */
	void RemoveEffectHandles(TArray<FActiveGameplayEffectHandle>& Handles);

	/** Server: sets the wearer's Armour.Class.* loose tag to the heaviest armour in the stat-granting slots, and what they resist. */
	void UpdateArmourTag();

	/** Server: removes every gear effect this component granted. */
	void RemoveAllSlotEffects();

	/** Server: report a refused request to the owning client. */
	void RejectRequest(const TCHAR* What, EDAEquipmentResult Reason);

	/** Authoritative on the server; replicated to the owner only. */
	UPROPERTY(ReplicatedUsing = OnRep_Equipment)
	FDAEquipment Equipment;

	/** Item IDs in visible slots (None elsewhere), for every client but the owner. */
	UPROPERTY(ReplicatedUsing = OnRep_AppearanceItems)
	TArray<FName> AppearanceItems;

	/** The slot being repaired, or INDEX_NONE. Set on the server, mirrored to the owning client by RPC. */
	int32 RepairingSlot = INDEX_NONE;
	/** Server: what was in it when the work began. Anything else at the end and the repair is off. */
	FName RepairingItem;
	int32 RepairingWear = 0;
	FTimerHandle RepairTimerHandle;

	/** Server: active gear effects per equipment slot. */
	TArray<TArray<FActiveGameplayEffectHandle>> SlotEffectHandles;

	/** Server: which slots currently grant stats (see FDAEquipment::GetStatActiveSlots). */
	TArray<bool> StatActiveSlots;

	/** Owning client: full contents have arrived at least once. */
	bool bHasOwnerContents = false;
	bool bServerInitialized = false;

	/** Built once from LayoutAsset or the default. */
	mutable TOptional<FDAEquipmentLayout> CachedLayout;
};

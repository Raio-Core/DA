// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "Items/DAItemProvenance.h"
#include "Items/DAItemTypes.h"
#include "DAEquipment.generated.h"

struct FDAInventory;
struct FDAQualityEffects;

/** Why an equipment operation did or did not happen. Every failed operation leaves equipment and inventory untouched. */
UENUM(BlueprintType)
enum class EDAEquipmentResult : uint8
{
	Success,
	/** An equipment slot index was out of range, source and target were the same, or the equipment does not match its layout. */
	InvalidSlot,
	/** An inventory slot index was out of range. */
	InvalidInventorySlot,
	/** There was nothing in the source slot. */
	EmptySlot,
	/** The item ID is not a known item definition. */
	UnknownItem,
	/** The item has no EquipSlot, so it cannot be worn. */
	NotEquippable,
	/** The equipment slot does not take this kind of gear. */
	WrongSlotType,
	/** The slot is a Tether slot and the item is not Tether eligible. */
	NotTetherEligible,
	/** The inventory has no room for the item coming out of equipment. */
	NotEnoughSpace,
	/** The item coming out of equipment would push the inventory over its weight limit. */
	OverWeight,
	/** The chosen inventory slot holds something the item cannot stack with. */
	SlotOccupied,
	/** The slot is a protected (Tether) slot and the caller may not take from it. */
	Protected,
	/** Called somewhere other than the server. */
	NoAuthority,
};

/** One slot in an equipment layout. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAEquipmentSlotDefinition
{
	GENERATED_BODY()

	FDAEquipmentSlotDefinition() = default;
	FDAEquipmentSlotDefinition(FName InName, const FGameplayTagContainer& InAccepted, bool bInTether, bool bInVisible)
		: SlotName(InName), AcceptedItemSlots(InAccepted), bTether(bInTether), bVisibleToOthers(bInVisible)
	{
	}

	/** For UI and logs ("Head", "Tether 1"). Index in the layout is what code and the network use. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Equipment")
	FName SlotName;

	/** Item EquipSlot tags this slot takes. A parent tag takes all its children ("Equip.Slot" takes any gear). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Equipment", meta = (Categories = "Equip.Slot"))
	FGameplayTagContainer AcceptedItemSlots;

	/** Tether slot: only Tether-eligible items go here, and what is here never drops on death in any zone tier. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Equipment")
	bool bTether = false;

	/** Whether other players see what is in this slot (item ID only, for appearance). The owner always sees everything. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Equipment")
	bool bVisibleToOthers = true;
};

/**
 * The slots a character can wear gear in, as plain data. Players and NPCs can share one layout.
 * Slot order is part of the network and save format: append new slots, do not reorder shipped ones.
 */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAEquipmentLayout
{
	GENERATED_BODY()

	/** The design calls for three Tether slots. Layout validation warns if a layout has a different number. */
	static constexpr int32 ExpectedTetherSlots = 3;
	static constexpr int32 MaxSlots = 64;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Equipment", meta = (TitleProperty = "SlotName"))
	TArray<FDAEquipmentSlotDefinition> Slots;

	int32 NumSlots() const { return Slots.Num(); }
	bool IsValidSlot(int32 SlotIndex) const { return Slots.IsValidIndex(SlotIndex); }
	bool IsTetherSlot(int32 SlotIndex) const { return IsValidSlot(SlotIndex) && Slots[SlotIndex].bTether; }
	int32 NumTetherSlots() const;

	/** Head, Chest, Hands, Legs, Feet, MainHand, OffHand, Neck, Ring, Ring, then three Tether slots that take any eligible gear. */
	static FDAEquipmentLayout MakeDefault();
};

/** Tunable equipment layout. Assign one on the equipment component; with none, FDAEquipmentLayout::MakeDefault() is used. */
UCLASS(BlueprintType, Const)
class DAGAMEPLAY_API UDAEquipmentLayoutAsset : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Equipment", meta = (ShowOnlyInnerProperties))
	FDAEquipmentLayout Layout;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};

/**
 * What a character is wearing, as plain data: one item ID per layout slot (None = empty) and how worn that item is.
 * Equipped items always count as one each. No actor, component or world is needed, so the server NPC simulation can read
 * and change equipment with the same rules players use. UDAEquipmentComponent wraps one for players.
 *
 * Every mutating call either fully succeeds or returns a failure and leaves equipment (and any inventory
 * passed in) exactly as it was. Only server code should call the mutating ones.
 */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAEquipment
{
	GENERATED_BODY()

	/** One entry per layout slot. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Equipment")
	TArray<FName> Items;

	/** Durability each worn item has lost (0 = as new), by slot; see FDAInventorySlot::Wear. Use GetWear and SetWear. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Equipment")
	TArray<int32> Wear;

	/** Maker's mark of each worn item, by slot (unset for unmarked gear). May be shorter than Items. Use GetProvenance and SetProvenance. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Equipment")
	TArray<FDAItemProvenance> Provenance;

	/** Clears the equipment and sizes it to the layout. */
	void Initialize(const FDAEquipmentLayout& Layout);

	int32 NumSlots() const { return Items.Num(); }
	bool MatchesLayout(const FDAEquipmentLayout& Layout) const { return Items.Num() == Layout.NumSlots(); }
	bool IsValidSlot(int32 SlotIndex) const { return Items.IsValidIndex(SlotIndex); }
	FName GetItem(int32 SlotIndex) const { return IsValidSlot(SlotIndex) ? Items[SlotIndex] : NAME_None; }
	bool IsSlotEmpty(int32 SlotIndex) const { return GetItem(SlotIndex).IsNone(); }

	/** 0 for an empty slot. */
	int32 GetWear(int32 SlotIndex) const { return !IsSlotEmpty(SlotIndex) && Wear.IsValidIndex(SlotIndex) ? Wear[SlotIndex] : 0; }

	/** Server only. Does nothing to an empty slot. */
	void SetWear(int32 SlotIndex, int32 NewWear);

	/** The mark of what is in SlotIndex; an unset mark for an empty slot, unmarked gear or a bad index. */
	const FDAItemProvenance& GetProvenance(int32 SlotIndex) const;

	/** Server only. Does nothing to an empty slot. */
	void SetProvenance(int32 SlotIndex, const FDAItemProvenance& NewProvenance);

	bool operator==(const FDAEquipment& Other) const;
	bool operator!=(const FDAEquipment& Other) const { return !(*this == Other); }

	// ---- Rules (queries) ----

	/** Whether ItemId may be worn in SlotIndex of Layout: known, equippable, right slot type, Tether eligible if needed. */
	static EDAEquipmentResult CanItemGoInSlot(const FDAItemCatalog& Catalog, const FDAEquipmentLayout& Layout, FName ItemId, int32 SlotIndex);

	// ---- Death and loot queries (server) ----

	/** True if what is in SlotIndex can never drop on death: Tether slots. */
	static bool IsProtectedSlot(const FDAEquipmentLayout& Layout, int32 SlotIndex) { return Layout.IsTetherSlot(SlotIndex); }

	/** Item IDs in protected (Tether) slots. Future loot-drop rules must leave these alone in every zone tier. */
	void GetProtectedItems(const FDAEquipmentLayout& Layout, TArray<FName>& OutItemIds) const;

	/** Indices of occupied slots that are not protected. Zone-tier loot rules decide which of these actually drop. */
	void GetUnprotectedOccupiedSlots(const FDAEquipmentLayout& Layout, TArray<int32>& OutSlotIndices) const;

	// ---- Gear stats (server) ----

	/**
	 * Which slots grant their item's stats. OutActive gets one entry per slot.
	 * Every occupied regular slot does. A Tether slot does only while its item stands in for an empty regular slot
	 * that would accept it (a Tether sword with the main hand empty, a Tether helm with no helm worn). Each empty
	 * regular slot covers one Tether item, earlier Tether slots first. So Tether gear is protected, but it never adds
	 * a second weapon, helm or ring on top of what is worn.
	 */
	void GetStatActiveSlots(const FDAItemCatalog& Catalog, const FDAEquipmentLayout& Layout, TArray<bool>& OutActive) const;

	/**
	 * How well the worn armour holds for its quality: the average of FDAQualityEffects::ArmourResistance over the body
	 * slots (head, chest, hands, legs, feet), where an empty slot, unmarked gear and anything without an armour class
	 * count as 1. Damage is divided by it. Always > 0.
	 */
	float GetArmourResistance(const FDAItemCatalog& Catalog, const FDAEquipmentLayout& Layout, const FDAQualityEffects& Effects) const;

	// ---- Mutations (server only) ----

	/**
	 * Takes one item from InventorySlot and wears it in EquipSlot. If EquipSlot was occupied, the old item goes
	 * back to InventorySlot when that slot is now empty, otherwise anywhere it fits. All or nothing across both.
	 */
	EDAEquipmentResult EquipFromInventory(const FDAItemCatalog& Catalog, const FDAEquipmentLayout& Layout, FDAInventory& Inventory, int32 InventorySlot, int32 EquipSlot);

	/**
	 * Takes the item out of EquipSlot and puts it in the inventory: into InventorySlot (empty, or the same item,
	 * equally worn, with stack room), or anywhere it fits when InventorySlot is INDEX_NONE. All or nothing across both.
	 */
	EDAEquipmentResult UnequipToInventory(const FDAItemCatalog& Catalog, const FDAEquipmentLayout& Layout, FDAInventory& Inventory, int32 EquipSlot, int32 InventorySlot = INDEX_NONE);

	/** Moves an item between two equipment slots, swapping if the target is occupied. Both items must fit their new slots. */
	EDAEquipmentResult MoveEquipped(const FDAItemCatalog& Catalog, const FDAEquipmentLayout& Layout, int32 FromSlot, int32 ToSlot);

	/**
	 * Empties SlotIndex and returns what was there in OutItemId, its wear in OutWear and its maker's mark in OutProvenance.
	 * For server systems such as death drops; does not touch an inventory. A caller that hands the item on must hand its
	 * wear and mark on too.
	 */
	EDAEquipmentResult RemoveFromSlot(int32 SlotIndex, FName& OutItemId, int32* OutWear = nullptr, FDAItemProvenance* OutProvenance = nullptr);

private:
	/** Sets what a slot holds. */
	void PutInSlot(int32 SlotIndex, FName ItemId, int32 NewWear, const FDAItemProvenance& NewProvenance);
};

// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Items/DAEquipmentComponent.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Crafting/DACraftingStation.h"
#include "Crafting/DAQualityEffects.h"
#include "DAGameplay.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "GameplayEffect.h"
#include "DAAbilitySystemComponent.h"
#include "Items/DAInventory.h"
#include "Items/DAInventoryComponent.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Items/DAItemDefinition.h"
#include "Items/DAEquipmentPersistence.h"
#include "Items/DAEquipmentTags.h"
#include "Items/DAItemTags.h"
#include "Items/DAWeaponTypes.h"
#include "Net/UnrealNetwork.h"
#include "Skills/DASkillActivities.h"
#include "Skills/DASkillComponent.h"
#include "Skills/DASkillSettings.h"
#include "TimerManager.h"

UDAEquipmentComponent::UDAEquipmentComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UDAEquipmentComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	// Full contents, Tether slots included, go to the owner only.
	DOREPLIFETIME_CONDITION_NOTIFY(UDAEquipmentComponent, Equipment, COND_OwnerOnly, REPNOTIFY_Always);
	// Everyone else gets appearance IDs for visible slots. The owner already has the full copy.
	DOREPLIFETIME_CONDITION_NOTIFY(UDAEquipmentComponent, AppearanceItems, COND_SkipOwner, REPNOTIFY_Always);
}

void UDAEquipmentComponent::BeginPlay()
{
	Super::BeginPlay();

	if (HasServerAuthority())
	{
		EnsureServerInitialized();
	}
}

void UDAEquipmentComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (const UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RepairTimerHandle);
	}
	if (HasServerAuthority())
	{
		RemoveAllSlotEffects();
	}
	Super::EndPlay(EndPlayReason);
}

const FDAEquipmentLayout& UDAEquipmentComponent::GetLayout() const
{
	if (!CachedLayout.IsSet())
	{
		const bool bUseAsset = LayoutAsset && LayoutAsset->Layout.NumSlots() > 0 && LayoutAsset->Layout.NumSlots() <= FDAEquipmentLayout::MaxSlots;
		CachedLayout = bUseAsset ? LayoutAsset->Layout : FDAEquipmentLayout::MakeDefault();
	}
	return CachedLayout.GetValue();
}

FDAEquipmentSlotDefinition UDAEquipmentComponent::GetSlotDefinition(int32 SlotIndex) const
{
	const FDAEquipmentLayout& Layout = GetLayout();
	return Layout.IsValidSlot(SlotIndex) ? Layout.Slots[SlotIndex] : FDAEquipmentSlotDefinition();
}

FName UDAEquipmentComponent::GetAppearanceItem(int32 SlotIndex) const
{
	const FDAEquipmentLayout& Layout = GetLayout();
	if (!Layout.IsValidSlot(SlotIndex))
	{
		return NAME_None;
	}
	if (HasServerAuthority() || bHasOwnerContents)
	{
		return Layout.Slots[SlotIndex].bVisibleToOthers ? Equipment.GetItem(SlotIndex) : NAME_None;
	}
	return AppearanceItems.IsValidIndex(SlotIndex) ? AppearanceItems[SlotIndex] : NAME_None;
}

TArray<FName> UDAEquipmentComponent::GetProtectedItems() const
{
	TArray<FName> Result;
	if (HasServerAuthority())
	{
		Equipment.GetProtectedItems(GetLayout(), Result);
	}
	return Result;
}

TArray<int32> UDAEquipmentComponent::GetUnprotectedOccupiedSlots() const
{
	TArray<int32> Result;
	if (HasServerAuthority())
	{
		Equipment.GetUnprotectedOccupiedSlots(GetLayout(), Result);
	}
	return Result;
}

bool UDAEquipmentComponent::HasServerAuthority() const
{
	const AActor* Owner = GetOwner();
	return Owner && Owner->HasAuthority();
}

const FDAItemCatalog* UDAEquipmentComponent::GetCatalog() const
{
	return UDAItemCatalogSubsystem::Get(this);
}

UDAInventoryComponent* UDAEquipmentComponent::GetInventoryComponent() const
{
	const AActor* Owner = GetOwner();
	return Owner ? Owner->FindComponentByClass<UDAInventoryComponent>() : nullptr;
}

UAbilitySystemComponent* UDAEquipmentComponent::GetAbilitySystem() const
{
	return UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
}

void UDAEquipmentComponent::EnsureServerInitialized()
{
	if (bServerInitialized || !HasServerAuthority())
	{
		return;
	}
	bServerInitialized = true;

	const FDAEquipmentLayout& Layout = GetLayout();
	Equipment.Initialize(Layout);
	AppearanceItems.Init(NAME_None, Equipment.NumSlots());
	SlotEffectHandles.Reset();
	SlotEffectHandles.SetNum(Equipment.NumSlots());
	StatActiveSlots.Init(false, Equipment.NumSlots());
}

// ---- Server-only changes ----

EDAEquipmentResult UDAEquipmentComponent::RunServerChange(bool bUsesInventory, TFunctionRef<EDAEquipmentResult(const FDAItemCatalog&, FDAEquipment&, FDAInventory&)> Op)
{
	if (!HasServerAuthority())
	{
		return EDAEquipmentResult::NoAuthority;
	}
	const FDAItemCatalog* Catalog = GetCatalog();
	if (!Catalog)
	{
		return EDAEquipmentResult::UnknownItem;
	}
	EnsureServerInitialized();

	UDAInventoryComponent* InventoryComponent = bUsesInventory ? GetInventoryComponent() : nullptr;
	if (bUsesInventory && !InventoryComponent)
	{
		return EDAEquipmentResult::InvalidInventorySlot;
	}

	// Work on copies; commit only if the whole operation succeeds.
	FDAEquipment WorkingEquipment = Equipment;
	FDAInventory WorkingInventory = InventoryComponent ? InventoryComponent->GetInventory() : FDAInventory();
	const EDAEquipmentResult Result = Op(*Catalog, WorkingEquipment, WorkingInventory);
	if (Result != EDAEquipmentResult::Success)
	{
		return Result;
	}

	if (InventoryComponent)
	{
		// Validates shape only; the rules already ran on the copy. Nothing has changed yet if this fails.
		if (InventoryComponent->CommitServerInventory(WorkingInventory) != EDAInventoryResult::Success)
		{
			return EDAEquipmentResult::InvalidInventorySlot;
		}
	}
	CommitEquipment(WorkingEquipment);
	return EDAEquipmentResult::Success;
}

EDAEquipmentResult UDAEquipmentComponent::EquipFromInventory(int32 InventorySlot, int32 EquipSlot)
{
	const FDAEquipmentLayout& Layout = GetLayout();
	return RunServerChange(true, [&](const FDAItemCatalog& Catalog, FDAEquipment& Equip, FDAInventory& Inv)
	{
		return Equip.EquipFromInventory(Catalog, Layout, Inv, InventorySlot, EquipSlot);
	});
}

EDAEquipmentResult UDAEquipmentComponent::UnequipToInventory(int32 EquipSlot, int32 InventorySlot)
{
	const FDAEquipmentLayout& Layout = GetLayout();
	const int32 Target = InventorySlot < 0 ? INDEX_NONE : InventorySlot;
	return RunServerChange(true, [&](const FDAItemCatalog& Catalog, FDAEquipment& Equip, FDAInventory& Inv)
	{
		return Equip.UnequipToInventory(Catalog, Layout, Inv, EquipSlot, Target);
	});
}

EDAEquipmentResult UDAEquipmentComponent::MoveEquipped(int32 FromSlot, int32 ToSlot)
{
	const FDAEquipmentLayout& Layout = GetLayout();
	return RunServerChange(false, [&](const FDAItemCatalog& Catalog, FDAEquipment& Equip, FDAInventory&)
	{
		return Equip.MoveEquipped(Catalog, Layout, FromSlot, ToSlot);
	});
}

EDAEquipmentResult UDAEquipmentComponent::RemoveFromSlot(int32 SlotIndex, FName& OutItemId, bool bAllowProtected, int32* OutWear,
	FDAItemProvenance* OutProvenance)
{
	OutItemId = NAME_None;
	if (!bAllowProtected && FDAEquipment::IsProtectedSlot(GetLayout(), SlotIndex))
	{
		return EDAEquipmentResult::Protected;
	}
	FName Removed;
	int32 RemovedWear = 0;
	FDAItemProvenance RemovedProvenance;
	const EDAEquipmentResult Result = RunServerChange(false, [&](const FDAItemCatalog&, FDAEquipment& Equip, FDAInventory&)
	{
		return Equip.RemoveFromSlot(SlotIndex, Removed, &RemovedWear, &RemovedProvenance);
	});
	if (Result == EDAEquipmentResult::Success)
	{
		OutItemId = Removed;
		if (OutWear)
		{
			*OutWear = RemovedWear;
		}
		if (OutProvenance)
		{
			*OutProvenance = MoveTemp(RemovedProvenance);
		}
	}
	return Result;
}

bool UDAEquipmentComponent::RestoreFromSave(const TArray<FDASavedGear>& Gear, FString& OutError)
{
	const FDAEquipmentLayout& Layout = GetLayout();
	const EDAEquipmentResult Result = RunServerChange(true, [&](const FDAItemCatalog& Catalog, FDAEquipment& Equip, FDAInventory& Inv)
	{
		return DAEquipmentPersistence::Restore(Gear, Catalog, Layout, Equip, Inv, OutError) ? EDAEquipmentResult::Success : EDAEquipmentResult::NotEnoughSpace;
	});
	if (Result != EDAEquipmentResult::Success && OutError.IsEmpty())
	{
		OutError = FString::Printf(TEXT("equipment restore failed (%s)"), *UEnum::GetValueAsString(Result));
	}
	return Result == EDAEquipmentResult::Success;
}

void UDAEquipmentComponent::CommitEquipment(const FDAEquipment& NewEquipment)
{
	check(NewEquipment.NumSlots() == Equipment.NumSlots());

	const FDAEquipmentLayout& Layout = GetLayout();
	TArray<bool> NewStatActive;
	if (const FDAItemCatalog* Catalog = GetCatalog())
	{
		NewEquipment.GetStatActiveSlots(*Catalog, Layout, NewStatActive);
	}
	else
	{
		NewStatActive.Init(false, NewEquipment.NumSlots());
	}

	// Slots whose item (or its wear or mark) changed, and slots whose gear effects need redoing (item changed, or a Tether item
	// started or stopped standing in for an empty regular slot).
	TArray<int32, TInlineAllocator<4>> Changed;
	TArray<int32, TInlineAllocator<4>> StatsChanged;
	for (int32 Index = 0; Index < NewEquipment.NumSlots(); ++Index)
	{
		const bool bItemChanged = NewEquipment.Items[Index] != Equipment.Items[Index];
		if (bItemChanged || NewEquipment.GetWear(Index) != Equipment.GetWear(Index)
			|| NewEquipment.GetProvenance(Index) != Equipment.GetProvenance(Index))
		{
			Changed.Add(Index);
		}
		if (bItemChanged || !StatActiveSlots.IsValidIndex(Index) || StatActiveSlots[Index] != NewStatActive[Index])
		{
			StatsChanged.Add(Index);
		}
	}
	Equipment = NewEquipment;
	StatActiveSlots = NewStatActive;

	// Apply the new gear effects before removing the old ones. Removing first would briefly lower max values and
	// clamp current Health (and the like) down, so swapping a helm for an equal one would cost health.
	TArray<FActiveGameplayEffectHandle> OldHandles;
	for (const int32 Index : StatsChanged)
	{
		if (SlotEffectHandles.IsValidIndex(Index))
		{
			OldHandles.Append(SlotEffectHandles[Index]);
			SlotEffectHandles[Index].Reset();
		}
	}
	for (const int32 Index : StatsChanged)
	{
		if (SlotEffectHandles.IsValidIndex(Index) && StatActiveSlots[Index])
		{
			ApplySlotEffects(Index, SlotEffectHandles[Index]);
		}
	}
	RemoveEffectHandles(OldHandles);
	if (!StatsChanged.IsEmpty())
	{
		UpdateArmourTag();
	}

	for (const int32 Index : Changed)
	{
		if (AppearanceItems.IsValidIndex(Index))
		{
			AppearanceItems[Index] = Layout.Slots[Index].bVisibleToOthers ? Equipment.Items[Index] : NAME_None;
		}
		OnSlotChanged.Broadcast(Index);
	}
}

void UDAEquipmentComponent::ApplySlotEffects(int32 SlotIndex, TArray<FActiveGameplayEffectHandle>& OutHandles)
{
	const FName ItemId = Equipment.GetItem(SlotIndex);
	const FDAItemCatalog* Catalog = GetCatalog();
	const UDAItemDefinition* Def = (Catalog && !ItemId.IsNone()) ? Catalog->FindItemDefinition(ItemId) : nullptr;
	if (!Def || Def->EquippedEffects.IsEmpty())
	{
		return;
	}
	UAbilitySystemComponent* ASC = GetAbilitySystem();
	if (!ASC)
	{
		UE_LOG(LogDAGameplay, Warning, TEXT("%s: no ability system, so gear stats for %s were not applied"), *GetNameSafe(GetOwner()), *ItemId.ToString());
		return;
	}

	for (const TSubclassOf<UGameplayEffect>& EffectClass : Def->EquippedEffects)
	{
		const UGameplayEffect* EffectCDO = EffectClass ? EffectClass->GetDefaultObject<UGameplayEffect>() : nullptr;
		if (!EffectCDO)
		{
			continue;
		}
		if (EffectCDO->DurationPolicy != EGameplayEffectDurationType::Infinite)
		{
			// Instant or timed effects would re-apply on every equip and could be farmed. Data validation flags these too.
			UE_LOG(LogDAGameplay, Warning, TEXT("%s: %s is not Infinite; skipped as gear stats"), *ItemId.ToString(), *EffectClass->GetName());
			continue;
		}

		FGameplayEffectContextHandle Context = ASC->MakeEffectContext();
		Context.AddSourceObject(Def);
		const FGameplayEffectSpecHandle Spec = ASC->MakeOutgoingSpec(EffectClass, FMath::Max(1.f, Def->EquippedEffectLevel), Context);
		if (Spec.IsValid())
		{
			const FActiveGameplayEffectHandle Handle = ASC->ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());
			if (Handle.IsValid())
			{
				OutHandles.Add(Handle);
			}
		}
	}
}

void UDAEquipmentComponent::RemoveEffectHandles(TArray<FActiveGameplayEffectHandle>& Handles)
{
	if (UAbilitySystemComponent* ASC = GetAbilitySystem())
	{
		for (const FActiveGameplayEffectHandle& Handle : Handles)
		{
			if (Handle.IsValid())
			{
				ASC->RemoveActiveGameplayEffect(Handle);
			}
		}
	}
	Handles.Reset();
}

void UDAEquipmentComponent::RemoveAllSlotEffects()
{
	for (TArray<FActiveGameplayEffectHandle>& Handles : SlotEffectHandles)
	{
		RemoveEffectHandles(Handles);
	}
	StatActiveSlots.Init(false, SlotEffectHandles.Num());
}

void UDAEquipmentComponent::RejectRequest(const TCHAR* What, EDAEquipmentResult Reason)
{
	UE_LOG(LogDAGameplay, Verbose, TEXT("%s: rejected %s (%s)"), *GetNameSafe(GetOwner()), What, *UEnum::GetValueAsString(Reason));
	ClientRequestRejected(Reason);
}

// ---- Client requests ----

void UDAEquipmentComponent::RequestEquip(int32 InventorySlot, int32 EquipSlot)
{
	ServerEquip(InventorySlot, EquipSlot);
}

void UDAEquipmentComponent::RequestUnequip(int32 EquipSlot, int32 InventorySlot)
{
	ServerUnequip(EquipSlot, InventorySlot);
}

void UDAEquipmentComponent::RequestMoveEquipped(int32 FromSlot, int32 ToSlot)
{
	ServerMoveEquipped(FromSlot, ToSlot);
}

// ---- Server RPC handlers: the client sent slot indices only; everything is re-checked here ----

void UDAEquipmentComponent::ServerEquip_Implementation(int32 InventorySlot, int32 EquipSlot)
{
	const EDAEquipmentResult Result = EquipFromInventory(InventorySlot, EquipSlot);
	if (Result != EDAEquipmentResult::Success)
	{
		RejectRequest(TEXT("equip"), Result);
	}
}

void UDAEquipmentComponent::ServerUnequip_Implementation(int32 EquipSlot, int32 InventorySlot)
{
	const EDAEquipmentResult Result = UnequipToInventory(EquipSlot, InventorySlot);
	if (Result != EDAEquipmentResult::Success)
	{
		RejectRequest(TEXT("unequip"), Result);
	}
}

void UDAEquipmentComponent::ServerMoveEquipped_Implementation(int32 FromSlot, int32 ToSlot)
{
	const EDAEquipmentResult Result = MoveEquipped(FromSlot, ToSlot);
	if (Result != EDAEquipmentResult::Success)
	{
		RejectRequest(TEXT("move equipment"), Result);
	}
}

// ---- Client side ----

void UDAEquipmentComponent::ClientRequestRejected_Implementation(EDAEquipmentResult Reason)
{
	OnRequestRejected.Broadcast(Reason);
}

void UDAEquipmentComponent::OnRep_Equipment(const FDAEquipment& OldEquipment)
{
	bHasOwnerContents = true;
	const int32 Num = FMath::Max(OldEquipment.NumSlots(), Equipment.NumSlots());
	for (int32 Index = 0; Index < Num; ++Index)
	{
		if (OldEquipment.GetItem(Index) != Equipment.GetItem(Index) || OldEquipment.GetWear(Index) != Equipment.GetWear(Index)
			|| OldEquipment.GetProvenance(Index) != Equipment.GetProvenance(Index))
		{
			OnSlotChanged.Broadcast(Index);
		}
	}
}

void UDAEquipmentComponent::OnRep_AppearanceItems(const TArray<FName>& OldAppearanceItems)
{
	const int32 Num = FMath::Max(OldAppearanceItems.Num(), AppearanceItems.Num());
	for (int32 Index = 0; Index < Num; ++Index)
	{
		const FName Old = OldAppearanceItems.IsValidIndex(Index) ? OldAppearanceItems[Index] : NAME_None;
		const FName New = AppearanceItems.IsValidIndex(Index) ? AppearanceItems[Index] : NAME_None;
		if (Old != New)
		{
			OnSlotChanged.Broadcast(Index);
		}
	}
}

FName UDAEquipmentComponent::GetWieldedWeaponItem() const
{
	return Equipment.GetItem(GetWieldedWeaponSlot());
}

float UDAEquipmentComponent::GetArmourResistance() const
{
	const FDAItemCatalog* Catalog = GetCatalog();
	return Catalog ? Equipment.GetArmourResistance(*Catalog, GetLayout(), FDAQualityEffects::Get()) : 1.f;
}

int32 UDAEquipmentComponent::GetWieldedWeaponSlot() const
{
	const FDAItemCatalog* Catalog = GetCatalog();
	if (!Catalog || Equipment.NumSlots() == 0)
	{
		return INDEX_NONE;
	}
	TArray<bool> Active;
	Equipment.GetStatActiveSlots(*Catalog, GetLayout(), Active);
	for (int32 Index = 0; Index < Equipment.NumSlots(); ++Index)
	{
		if (!Active.IsValidIndex(Index) || !Active[Index])
		{
			continue;
		}
		const FName ItemId = Equipment.GetItem(Index);
		const UDAItemDefinition* Def = ItemId.IsNone() ? nullptr : Catalog->FindItemDefinition(ItemId);
		if (Def && Def->bIsWeapon && Def->EquipSlot.MatchesTag(DAEquipmentTags::Equip_Slot_MainHand))
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

int32 UDAEquipmentComponent::GetShieldSlot() const
{
	const FDAItemCatalog* Catalog = GetCatalog();
	if (!Catalog || Equipment.NumSlots() == 0)
	{
		return INDEX_NONE;
	}
	TArray<bool> Active;
	Equipment.GetStatActiveSlots(*Catalog, GetLayout(), Active);
	for (int32 Index = 0; Index < Equipment.NumSlots(); ++Index)
	{
		const FName ItemId = Active.IsValidIndex(Index) && Active[Index] ? Equipment.GetItem(Index) : NAME_None;
		const UDAItemDefinition* Def = ItemId.IsNone() ? nullptr : Catalog->FindItemDefinition(ItemId);
		if (Def && Def->ItemTags.HasTag(DAItemTags::Item_Gear_Shield) && Def->EquipSlot.MatchesTag(DAEquipmentTags::Equip_Slot_OffHand))
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

void UDAEquipmentComponent::UpdateArmourTag()
{
	UAbilitySystemComponent* ASC = GetAbilitySystem();
	const FDAItemCatalog* Catalog = GetCatalog();
	if (!ASC || !Catalog || !HasServerAuthority())
	{
		return;
	}
	TArray<FName> Worn;
	for (int32 Index = 0; Index < Equipment.NumSlots(); ++Index)
	{
		if (StatActiveSlots.IsValidIndex(Index) && StatActiveSlots[Index])
		{
			Worn.Add(Equipment.GetItem(Index));
		}
	}
	const EDAArmourClass Heaviest = FDAWeaponRules::HeaviestArmour(*Catalog, Worn);
	for (const EDAArmourClass Armour : {EDAArmourClass::Cloth, EDAArmourClass::Leather, EDAArmourClass::Mail, EDAArmourClass::Plate})
	{
		ASC->SetLooseGameplayTagCount(FDAWeaponRules::ArmourClassTag(Armour), Armour == Heaviest ? 1 : 0, EGameplayTagReplicationState::TagOnly);
	}
	if (UDAAbilitySystemComponent* Fighter = Cast<UDAAbilitySystemComponent>(ASC))
	{
		const FDADamageTypeSettings& TypeSettings = FDADamageTypeSettings::Get();
		FDADamageResistances Resistances = FDADamageRules::WornResistances(*Catalog, Worn, TypeSettings);
		Resistances.Add(TypeSettings.GetBody(Fighter->GetBodySurface()));
		Fighter->SetDamageResistances(Resistances);
	}
}

int32 UDAEquipmentComponent::GetSlotDurability(int32 EquipSlot) const
{
	return FDADurabilityRules::Remaining(Equipment.GetWear(EquipSlot), GetSlotMaxDurability(EquipSlot));
}

int32 UDAEquipmentComponent::GetSlotMaxDurability(int32 EquipSlot) const
{
	const FName ItemId = Equipment.GetItem(EquipSlot);
	if (ItemId.IsNone())
	{
		return 0;
	}
	const FDAItemCatalog* Catalog = GetCatalog();
	const UDAItemDefinition* Def = Catalog ? Catalog->FindItemDefinition(ItemId) : nullptr;
	return Def ? FDAQualityEffects::Get().MaxDurability(Def->MaxDurability, Equipment.GetProvenance(EquipSlot)) : 100;
}

EDADurabilityCondition UDAEquipmentComponent::GetSlotCondition(int32 EquipSlot) const
{
	return FDADurabilityRules::GetCondition(GetSlotDurability(EquipSlot), GetSlotMaxDurability(EquipSlot));
}

float UDAEquipmentComponent::GetSlotEffectiveness(int32 EquipSlot) const
{
	return FDADurabilityRules::GetEffectivenessMultiplier(GetSlotDurability(EquipSlot), GetSlotMaxDurability(EquipSlot));
}

bool UDAEquipmentComponent::ApplySlotWear(int32 EquipSlot, int32 Amount)
{
	if (!HasServerAuthority() || Equipment.IsSlotEmpty(EquipSlot))
	{
		return false;
	}
	const int32 MaxDur = GetSlotMaxDurability(EquipSlot);
	if (MaxDur <= 0)
	{
		return false;
	}
	const int32 Current = GetSlotDurability(EquipSlot);
	const int32 Updated = FDADurabilityRules::ApplyWear(Current, MaxDur, Amount);
	if (Updated == Current)
	{
		return false;
	}
	Equipment.SetWear(EquipSlot, MaxDur - Updated);
	OnSlotChanged.Broadcast(EquipSlot);
	return true;
}

// ---- Repair ----

EDARepairResult UDAEquipmentComponent::CheckRepair(int32 EquipSlot, FDARepairQuote& OutQuote) const
{
	const EDARepairResult Result = CheckRepairIgnoringBusy(EquipSlot, OutQuote);
	const UDAInventoryComponent* InventoryComponent = GetInventoryComponent();
	const bool bBusy = IsRepairing() || (InventoryComponent && InventoryComponent->IsCrafting());
	return Result == EDARepairResult::Success && bBusy ? EDARepairResult::Busy : Result;
}

EDARepairResult UDAEquipmentComponent::CheckRepairIgnoringBusy(int32 EquipSlot, FDARepairQuote& OutQuote) const
{
	OutQuote = FDARepairQuote();
	const FDAItemCatalog* Catalog = GetCatalog();
	const UDAInventoryComponent* InventoryComponent = GetInventoryComponent();
	if (!Catalog || !InventoryComponent)
	{
		return EDARepairResult::NotRepairable;
	}

	const FDARepairTuning& Tuning = FDARepairTuning::Get();
	const UDASkillComponent* Skills = Tuning.RepairSkill.IsNone() ? nullptr : UDASkillComponent::FindFor(GetOwner());
	const int32 SkillLevel = Skills ? Skills->GetSkillLevel(Tuning.RepairSkill) : 0;
	const EDARepairResult Quoted = FDARepairRules::Quote(*Catalog, Equipment.GetItem(EquipSlot), Equipment.GetWear(EquipSlot), SkillLevel, Tuning, OutQuote,
		&Equipment.GetProvenance(EquipSlot));
	if (Quoted != EDARepairResult::Success)
	{
		return Quoted;
	}

	if (Tuning.Station.IsValid())
	{
		// Gear lives on the player state; what stands at the forge is its pawn.
		const APlayerState* PlayerState = Cast<APlayerState>(GetOwner());
		const AActor* Body = PlayerState ? PlayerState->GetPawn() : nullptr;
		if (!Body || !FDACraftingRules::FindStationInReach(*Body, Tuning.Station))
		{
			return EDARepairResult::MissingStation;
		}
	}
	if (!Tuning.RepairSkill.IsNone() && Tuning.RequiredSkillLevel > 1 && SkillLevel < Tuning.RequiredSkillLevel)
	{
		return EDARepairResult::SkillTooLow;
	}
	for (const FDAItemAmount& Material : OutQuote.Materials)
	{
		if (InventoryComponent->CountItem(Material.GetItemId()) < Material.Count)
		{
			return EDARepairResult::MissingMaterials;
		}
	}
	return EDARepairResult::Success;
}

void UDAEquipmentComponent::RequestRepairSlot_Implementation(int32 EquipSlot)
{
	EnsureServerInitialized();

	FDARepairQuote Quote;
	const EDARepairResult Check = CheckRepair(EquipSlot, Quote);
	if (Check != EDARepairResult::Success)
	{
		UE_LOG(LogDAGameplay, Verbose, TEXT("%s: rejected repair (%s)"), *GetNameSafe(GetOwner()), *UEnum::GetValueAsString(Check));
		ClientRepairRejected(EquipSlot, Check);
		return;
	}

	RepairingSlot = EquipSlot;
	RepairingItem = Equipment.GetItem(EquipSlot);
	RepairingWear = Equipment.GetWear(EquipSlot);
	OnRepairStarted.Broadcast(EquipSlot, Quote.Seconds);
	ClientRepairStarted(EquipSlot, Quote.Seconds);

	UWorld* World = GetWorld();
	if (Quote.Seconds <= 0.f || !World)
	{
		FinishRepair();
		return;
	}
	World->GetTimerManager().SetTimer(RepairTimerHandle, this, &UDAEquipmentComponent::FinishRepair, Quote.Seconds, false);
}

void UDAEquipmentComponent::FinishRepair()
{
	const int32 EquipSlot = RepairingSlot;
	RepairingSlot = INDEX_NONE;
	RepairTimerHandle.Invalidate();
	if (!HasServerAuthority() || EquipSlot == INDEX_NONE)
	{
		return;
	}

	// Anything may have changed while the timer ran, so check from scratch. Nothing has been spent yet.
	FDARepairQuote Quote;
	EDARepairResult Result = EDARepairResult::Interrupted;
	if (Equipment.GetItem(EquipSlot) == RepairingItem && Equipment.GetWear(EquipSlot) == RepairingWear)
	{
		Result = CheckRepairIgnoringBusy(EquipSlot, Quote);
	}
	if (Result == EDARepairResult::Success)
	{
		UDAInventoryComponent* InventoryComponent = GetInventoryComponent();
		FDAInventory Updated = InventoryComponent->GetInventory();
		if (Updated.Exchange(*GetCatalog(), Quote.Materials, {}) != EDAInventoryResult::Success
			|| InventoryComponent->CommitServerInventory(Updated) != EDAInventoryResult::Success)
		{
			Result = EDARepairResult::MissingMaterials;
		}
	}
	if (Result == EDARepairResult::Success)
	{
		Equipment.SetWear(EquipSlot, 0);
		OnSlotChanged.Broadcast(EquipSlot);

		// Counted like a craft of the same length.
		UDASkillComponent* Skills = FDARepairTuning::Get().bTrainsSkill ? UDASkillComponent::FindFor(GetOwner()) : nullptr;
		if (Skills)
		{
			const FDASkillRules& Rules = UDASkillSettings::Get().Rules;
			const FName Activity = DASkillActivities::ForRepair();
			Skills->ServerRecordUse(MakeArrayView(&Activity, 1), Quote.BaseSeconds * Rules.ChallengePerCraftSecond,
				FMath::Max(1.f, Quote.BaseSeconds / FMath::Max(0.1f, Rules.CraftSecondsPerUse)), NAME_None);
		}
	}
	OnRepairFinished.Broadcast(EquipSlot, Result);
	ClientRepairFinished(EquipSlot, Result);
}

void UDAEquipmentComponent::ClientRepairStarted_Implementation(int32 EquipSlot, float Seconds)
{
	if (HasServerAuthority())
	{
		return; // Listen-server host already broadcast this.
	}
	RepairingSlot = EquipSlot;
	OnRepairStarted.Broadcast(EquipSlot, Seconds);
}

void UDAEquipmentComponent::ClientRepairFinished_Implementation(int32 EquipSlot, EDARepairResult Result)
{
	if (HasServerAuthority())
	{
		return;
	}
	RepairingSlot = INDEX_NONE;
	OnRepairFinished.Broadcast(EquipSlot, Result);
}

void UDAEquipmentComponent::ClientRepairRejected_Implementation(int32 EquipSlot, EDARepairResult Reason)
{
	OnRepairRejected.Broadcast(EquipSlot, Reason);
}

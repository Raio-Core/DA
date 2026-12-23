// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Items/DAInventoryComponent.h"
#include "AbilitySystemComponent.h"
#include "Crafting/DACraftingStation.h"
#include "DAAttributeSet.h"
#include "DAPlayerState.h"
#include "GameFramework/PlayerState.h"
#include "GameplayEffect.h"
#include "Persistence/DAPersistenceRules.h"
#include "DAGameplay.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Items/DAEquipmentComponent.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Items/DAItemDefinition.h"
#include "Items/DARecipeDefinition.h"
#include "Market/DAMarketComponent.h"
#include "Misc/DateTime.h"
#include "Net/UnrealNetwork.h"
#include "Skills/DASkillActivities.h"
#include "Skills/DASkillComponent.h"
#include "TimerManager.h"
#include "Zones/DAZoneRiskSubsystem.h"

// ---- FDAInventorySlotEntry (client callbacks) ----

void FDAInventorySlotEntry::PostReplicatedAdd(const FDAInventoryList& InArraySerializer)
{
	if (InArraySerializer.Owner)
	{
		InArraySerializer.Owner->HandleReplicatedEntry(*this);
	}
}

void FDAInventorySlotEntry::PostReplicatedChange(const FDAInventoryList& InArraySerializer)
{
	if (InArraySerializer.Owner)
	{
		InArraySerializer.Owner->HandleReplicatedEntry(*this);
	}
}

void FDAInventorySlotEntry::PreReplicatedRemove(const FDAInventoryList& InArraySerializer)
{
	// Entries are never removed on the server; a removed entry means the slot is gone.
	if (InArraySerializer.Owner)
	{
		FDAInventorySlotEntry Emptied = *this;
		Emptied.Slot.Clear();
		InArraySerializer.Owner->HandleReplicatedEntry(Emptied);
	}
}

// ---- UDAInventoryComponent ----

UDAInventoryComponent::UDAInventoryComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
	, ReplicatedSlots(this)
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UDAInventoryComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	// Nobody but the owner sees what is in a player's bags.
	DOREPLIFETIME_CONDITION(UDAInventoryComponent, ReplicatedSlots, COND_OwnerOnly);
}

void UDAInventoryComponent::BeginPlay()
{
	Super::BeginPlay();

	if (HasServerAuthority())
	{
		EnsureServerInitialized();
	}
	else
	{
		// Replicated entries may already have arrived; only grow, never wipe.
		Inventory.MaxWeight = MaxWeight;
		if (Inventory.Slots.Num() < SlotCount)
		{
			Inventory.Slots.SetNum(SlotCount);
		}
	}
}

void UDAInventoryComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (const UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(CraftTimerHandle);
	}
	Super::EndPlay(EndPlayReason);
}

bool UDAInventoryComponent::HasServerAuthority() const
{
	const AActor* Owner = GetOwner();
	return Owner && Owner->HasAuthority();
}

const FDAItemCatalog* UDAInventoryComponent::GetCatalog() const
{
	return UDAItemCatalogSubsystem::Get(this);
}

float UDAInventoryComponent::GetTotalWeight() const
{
	const FDAItemCatalog* Catalog = GetCatalog();
	return Catalog ? Inventory.GetTotalWeight(*Catalog) : 0.f;
}

void UDAInventoryComponent::EnsureServerInitialized()
{
	if (bServerInitialized || !HasServerAuthority())
	{
		return;
	}
	bServerInitialized = true;

	Inventory.Initialize(SlotCount, MaxWeight);

	ReplicatedSlots.Entries.Reset(Inventory.NumSlots());
	for (int32 Index = 0; Index < Inventory.NumSlots(); ++Index)
	{
		FDAInventorySlotEntry& Entry = ReplicatedSlots.Entries.AddDefaulted_GetRef();
		Entry.SlotIndex = Index;
		Entry.Slot = Inventory.Slots[Index];
		ReplicatedSlots.MarkItemDirty(Entry);
	}
	ReplicatedSlots.MarkArrayDirty();
}

void UDAInventoryComponent::SyncReplicatedSlots()
{
	check(Inventory.NumSlots() == ReplicatedSlots.Entries.Num());

	for (FDAInventorySlotEntry& Entry : ReplicatedSlots.Entries)
	{
		const FDAInventorySlot& Current = Inventory.Slots[Entry.SlotIndex];
		if (Entry.Slot != Current)
		{
			Entry.Slot = Current;
			ReplicatedSlots.MarkItemDirty(Entry);
			OnSlotChanged.Broadcast(Entry.SlotIndex);
		}
	}
}

void UDAInventoryComponent::HandleReplicatedEntry(const FDAInventorySlotEntry& Entry)
{
	if (Entry.SlotIndex < 0 || Entry.SlotIndex >= FDAInventory::MaxSlotCount)
	{
		return;
	}
	if (Inventory.Slots.Num() <= Entry.SlotIndex)
	{
		Inventory.Slots.SetNum(Entry.SlotIndex + 1);
	}
	Inventory.Slots[Entry.SlotIndex] = Entry.Slot;
	OnSlotChanged.Broadcast(Entry.SlotIndex);
}

void UDAInventoryComponent::RejectRequest(const TCHAR* What, EDAInventoryResult Reason)
{
	UE_LOG(LogDAGameplay, Verbose, TEXT("%s: rejected %s (%s)"), *GetNameSafe(GetOwner()), What, *UEnum::GetValueAsString(Reason));
	ClientRequestRejected(Reason);
}

// ---- Server-only mutations ----

EDAInventoryResult UDAInventoryComponent::AddItem(FName ItemId, int32 Count)
{
	if (!HasServerAuthority())
	{
		return EDAInventoryResult::NoAuthority;
	}
	const FDAItemCatalog* Catalog = GetCatalog();
	if (!Catalog)
	{
		return EDAInventoryResult::UnknownItem;
	}
	EnsureServerInitialized();

	const EDAInventoryResult Result = Inventory.AddItem(*Catalog, ItemId, Count);
	if (Result == EDAInventoryResult::Success)
	{
		SyncReplicatedSlots();
	}
	return Result;
}

EDAInventoryResult UDAInventoryComponent::RemoveItem(FName ItemId, int32 Count)
{
	if (!HasServerAuthority())
	{
		return EDAInventoryResult::NoAuthority;
	}
	EnsureServerInitialized();

	const EDAInventoryResult Result = Inventory.RemoveItem(ItemId, Count);
	if (Result == EDAInventoryResult::Success)
	{
		SyncReplicatedSlots();
	}
	return Result;
}

EDAInventoryResult UDAInventoryComponent::RemoveUnwornItem(FName ItemId, int32 Count)
{
	if (!HasServerAuthority())
	{
		return EDAInventoryResult::NoAuthority;
	}
	EnsureServerInitialized();

	const EDAInventoryResult Result = Inventory.RemoveUnwornItem(ItemId, Count);
	if (Result == EDAInventoryResult::Success)
	{
		SyncReplicatedSlots();
	}
	return Result;
}

EDAInventoryResult UDAInventoryComponent::CommitServerInventory(const FDAInventory& Updated)
{
	if (!HasServerAuthority())
	{
		return EDAInventoryResult::NoAuthority;
	}
	EnsureServerInitialized();

	if (Updated.NumSlots() != Inventory.NumSlots() || !FMath::IsNearlyEqual(Updated.MaxWeight, Inventory.MaxWeight))
	{
		return EDAInventoryResult::InvalidSlot;
	}
	Inventory.Slots = Updated.Slots;
	SyncReplicatedSlots();
	return EDAInventoryResult::Success;
}

// ---- Client requests ----

void UDAInventoryComponent::RequestMoveItem(int32 FromSlot, int32 ToSlot, int32 Count)
{
	ServerMoveItem(FromSlot, ToSlot, Count);
}

void UDAInventoryComponent::RequestDiscardFromSlot(int32 SlotIndex, int32 Count)
{
	ServerDiscardFromSlot(SlotIndex, Count);
}

void UDAInventoryComponent::RequestCraft(const FPrimaryAssetId& RecipeId)
{
	ServerRequestCraft(RecipeId);
}

// ---- Server RPC handlers: the client sent intent only; every value is re-checked here ----

void UDAInventoryComponent::ServerMoveItem_Implementation(int32 FromSlot, int32 ToSlot, int32 Count)
{
	const FDAItemCatalog* Catalog = GetCatalog();
	if (!Catalog)
	{
		return RejectRequest(TEXT("move"), EDAInventoryResult::UnknownItem);
	}
	EnsureServerInitialized();

	const EDAInventoryResult Result = Inventory.MoveItem(*Catalog, FromSlot, ToSlot, Count);
	if (Result != EDAInventoryResult::Success)
	{
		return RejectRequest(TEXT("move"), Result);
	}
	SyncReplicatedSlots();
}

void UDAInventoryComponent::ServerDiscardFromSlot_Implementation(int32 SlotIndex, int32 Count)
{
	EnsureServerInitialized();

	const EDAInventoryResult Result = Inventory.RemoveFromSlot(SlotIndex, Count);
	if (Result != EDAInventoryResult::Success)
	{
		return RejectRequest(TEXT("discard"), Result);
	}
	SyncReplicatedSlots();
}

void UDAInventoryComponent::ServerRequestCraft_Implementation(const FPrimaryAssetId& RecipeId)
{
	// One pair of hands: no craft while a repair is running (UDAEquipmentComponent::CheckRepair is the other way round).
	const UDAEquipmentComponent* Gear = GetOwner() ? GetOwner()->FindComponentByClass<UDAEquipmentComponent>() : nullptr;
	if (IsCrafting() || (Gear && Gear->IsRepairing()))
	{
		return RejectRequest(TEXT("craft"), EDAInventoryResult::Busy);
	}
	const FDAItemCatalog* Catalog = GetCatalog();
	const UDARecipeDefinition* Recipe = (Catalog && RecipeId.PrimaryAssetType == UDARecipeDefinition::RecipeAssetType)
		? Catalog->FindRecipeDefinition(RecipeId.PrimaryAssetName)
		: nullptr;
	if (!Recipe || !FDACraftingRules::IsEnabled(*Recipe))
	{
		return RejectRequest(TEXT("craft"), EDAInventoryResult::UnknownRecipe);
	}
	EnsureServerInitialized();

	// Station recipes need the player's body next to the right station (forge, workbench...), from the server's view.
	if (!FDACraftingRules::CanCraftHere(GetCraftingBody(), *Recipe))
	{
		return RejectRequest(TEXT("craft"), EDAInventoryResult::MissingStation);
	}

	// Hard recipes need practice. Checked once: a level can't be lost in the seconds a craft takes.
	const FDACraftSkillGate Gate = FDACraftingRules::GetSkillGate(*Recipe);
	if (!UDASkillComponent::MeetsRequirement(GetOwner(), Gate.Skill, Gate.Level))
	{
		return RejectRequest(TEXT("craft"), EDAInventoryResult::NotSkilled);
	}

	// Check now so the client gets an immediate answer; checked again when the timer fires.
	const EDAInventoryResult Check = Inventory.CanCraft(*Catalog, *Recipe);
	if (Check != EDAInventoryResult::Success)
	{
		return RejectRequest(TEXT("craft"), Check);
	}

	ActiveRecipeId = Recipe->GetRecipeId();
	float Seconds = FMath::Max(0.f, Recipe->CraftSeconds);
	// Skill in the recipe's craft makes it quicker (decided here on the server; the client is told the result).
	if (const UDASkillComponent* Skills = UDASkillComponent::FindFor(GetOwner()))
	{
		const TArray<FName> Activities = DASkillActivities::ForRecipe(*Recipe);
		Seconds *= Skills->GetMultiplier(EDASkillEffect::CraftTime, Activities);
	}
	OnCraftStarted.Broadcast(ActiveRecipeId, Seconds);
	ClientCraftStarted(ActiveRecipeId, Seconds);

	UWorld* World = GetWorld();
	if (Seconds <= 0.f || !World)
	{
		FinishCraft();
		return;
	}
	World->GetTimerManager().SetTimer(CraftTimerHandle, this, &UDAInventoryComponent::FinishCraft, Seconds, false);
}

const AActor* UDAInventoryComponent::GetCraftingBody() const
{
	// The inventory lives on the player state; the body is its pawn. Any other owner has no body to stand anywhere.
	const APlayerState* PlayerState = Cast<APlayerState>(GetOwner());
	return PlayerState ? PlayerState->GetPawn() : nullptr;
}

FDAItemProvenance UDAInventoryComponent::MakeMakersMark(const TOptional<FDACraftQualityRoll>& Roll) const
{
	const APlayerState* PlayerState = Cast<APlayerState>(GetOwner());
	if (!PlayerState || !FDAMakersMarkRules::Get().bMarkCraftedGear)
	{
		return FDAItemProvenance();
	}
	const FDATraderId Maker = UDAMarketComponent::MakeTraderId(PlayerState);
	const AActor* Body = GetCraftingBody();
	const UDAZoneRiskSubsystem* Zones = UDAZoneRiskSubsystem::Get(this);
	return FDAItemProvenanceRules::MakeCraftStamp(
		PlayerState->GetPlayerName(),
		Maker.IsPersistable() ? Maker.Key.ToString() : FString(),
		Body && Zones ? Zones->GetSettlementAt(Body->GetActorLocation()) : FName(),
		Roll.IsSet() ? TOptional<EDACraftQualityTier>(Roll->Tier) : TOptional<EDACraftQualityTier>(),
		FDateTime::UtcNow().ToUnixTimestamp());
}

void UDAInventoryComponent::FinishCraft()
{
	const FName RecipeId = ActiveRecipeId;
	ActiveRecipeId = NAME_None;
	CraftTimerHandle.Invalidate();

	if (!HasServerAuthority() || RecipeId.IsNone())
	{
		return;
	}

	// The inventory may have changed while the timer ran, so validate from scratch.
	EDAInventoryResult Result = EDAInventoryResult::UnknownRecipe;
	TOptional<FDACraftQualityRoll> QualityRoll;
	const FDAItemCatalog* Catalog = GetCatalog();
	if (const UDARecipeDefinition* Recipe = Catalog ? Catalog->FindRecipeDefinition(RecipeId) : nullptr)
	{
		// Walked away from the station (or died) while the timer ran: nothing is spent.
		Result = FDACraftingRules::CanCraftHere(GetCraftingBody(), *Recipe)
			? Inventory.CanCraft(*Catalog, *Recipe)
			: EDAInventoryResult::MissingStation;
		if (Result == EDAInventoryResult::Success)
		{
			// Rolled before anyone hears of the craft: finishing it can raise the skill, and the screen showed the odds without that.
			if (FDACraftingRules::RollsQuality(*Catalog, *Recipe))
			{
				QualityRoll = FDACraftQuality::Roll(FDACraftingRules::GetQualityRules(),
					FDACraftingRules::GetQualityCheck(GetOwner(), GetCraftingBody(), *Recipe));
			}
			Result = Inventory.CraftWithProvenance(*Catalog, *Recipe, MakeMakersMark(QualityRoll));
		}
	}
	if (Result == EDAInventoryResult::Success)
	{
		SyncReplicatedSlots();
	}

	OnCraftFinished.Broadcast(RecipeId, Result);
	ClientCraftFinished(RecipeId, Result);
	if (QualityRoll.IsSet() && Result == EDAInventoryResult::Success)
	{
		OnCraftQualityRolled.Broadcast(RecipeId, QualityRoll.GetValue());
		ClientCraftQualityRolled(RecipeId, QualityRoll.GetValue());
	}
}

// ---- Client RPC handlers ----

void UDAInventoryComponent::ClientRequestRejected_Implementation(EDAInventoryResult Reason)
{
	OnRequestRejected.Broadcast(Reason);
}

void UDAInventoryComponent::ClientCraftStarted_Implementation(FName RecipeId, float Seconds)
{
	if (HasServerAuthority())
	{
		return; // Listen-server host already broadcast this.
	}
	ActiveRecipeId = RecipeId;
	OnCraftStarted.Broadcast(RecipeId, Seconds);
}

void UDAInventoryComponent::ClientCraftFinished_Implementation(FName RecipeId, EDAInventoryResult Result)
{
	if (HasServerAuthority())
	{
		return;
	}
	ActiveRecipeId = NAME_None;
	OnCraftFinished.Broadcast(RecipeId, Result);
}

void UDAInventoryComponent::ClientCraftQualityRolled_Implementation(FName RecipeId, const FDACraftQualityRoll& Roll)
{
	if (HasServerAuthority())
	{
		return; // Listen-server host already broadcast this.
	}
	OnCraftQualityRolled.Broadcast(RecipeId, Roll);
}

// ---- Saving ----

EDAInventoryResult UDAInventoryComponent::RestoreFromSave(TConstArrayView<FDAInventorySlot> SavedSlots)
{
	if (!HasServerAuthority())
	{
		return EDAInventoryResult::NoAuthority;
	}
	EnsureServerInitialized();

	const FDAItemCatalog* Catalog = GetCatalog();
	if (!Catalog)
	{
		return EDAInventoryResult::UnknownItem;
	}

	FDAInventory Restored = Inventory;
	const EDAInventoryResult Result = FDAPersistenceRules::RestoreInventory(Restored, SavedSlots, *Catalog);
	if (Result != EDAInventoryResult::Success)
	{
		return Result;
	}
	Inventory.Slots = MoveTemp(Restored.Slots);
	SyncReplicatedSlots();
	return EDAInventoryResult::Success;
}

void UDAInventoryComponent::RequestUseConsumable(int32 InventorySlot)
{
	ServerUseConsumable(InventorySlot);
}

void UDAInventoryComponent::ServerUseConsumable_Implementation(int32 InventorySlot)
{
	UseConsumableOnServer(InventorySlot);
}

EDAConsumeResult UDAInventoryComponent::UseConsumableOnServer(int32 InventorySlot)
{
	if (!HasServerAuthority())
	{
		return EDAConsumeResult::NotConsumable;
	}
	EnsureServerInitialized();

	if (!Inventory.IsValidSlot(InventorySlot) || Inventory.Slots[InventorySlot].IsEmpty())
	{
		return EDAConsumeResult::NotConsumable;
	}

	const FDAItemCatalog* Catalog = GetCatalog();
	const FName ItemId = Inventory.Slots[InventorySlot].ItemId;
	const UDAItemDefinition* Def = Catalog ? Catalog->FindItemDefinition(ItemId) : nullptr;

	UAbilitySystemComponent* ASC = nullptr;
	if (ADAPlayerState* PS = Cast<ADAPlayerState>(GetOwner()))
	{
		ASC = PS->GetAbilitySystemComponent();
	}
	const bool bInCombat = ASC && ASC->HasMatchingGameplayTag(FGameplayTag::RequestGameplayTag(TEXT("State.InCombat"), false));
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	const double CooldownEnd = Def ? ConsumableCooldownEnds.FindRef(Def->Consumable.Kind) : 0.0;

	const EDAConsumeResult Check = FDAConsumableRules::CanConsume(Def, bInCombat, Now, CooldownEnd);
	if (Check != EDAConsumeResult::Success)
	{
		return Check;
	}

	if (Inventory.RemoveFromSlot(InventorySlot, 1) != EDAInventoryResult::Success)
	{
		return EDAConsumeResult::NotConsumable;
	}
	SyncReplicatedSlots();

	const FDAConsumableStats& Stats = Def->Consumable;
	ConsumableCooldownEnds.Add(Stats.Kind, FDAConsumableRules::ComputeNextCooldownEnd(Now, Stats.CooldownSeconds));

	if (ASC)
	{
		if (Stats.RestoreHealth > 0.f)
		{
			const float Cur = ASC->GetNumericAttribute(UDAAttributeSet::GetHealthAttribute());
			const float Max = ASC->GetNumericAttribute(UDAAttributeSet::GetMaxHealthAttribute());
			ASC->SetNumericAttributeBase(UDAAttributeSet::GetHealthAttribute(), FMath::Min(Max, Cur + Stats.RestoreHealth));
		}
		if (Stats.RestoreStamina > 0.f)
		{
			const float Cur = ASC->GetNumericAttribute(UDAAttributeSet::GetStaminaAttribute());
			const float Max = ASC->GetNumericAttribute(UDAAttributeSet::GetMaxStaminaAttribute());
			ASC->SetNumericAttributeBase(UDAAttributeSet::GetStaminaAttribute(), FMath::Min(Max, Cur + Stats.RestoreStamina));
		}
		if (Stats.RestoreMana > 0.f)
		{
			const float Cur = ASC->GetNumericAttribute(UDAAttributeSet::GetManaAttribute());
			const float Max = ASC->GetNumericAttribute(UDAAttributeSet::GetMaxManaAttribute());
			ASC->SetNumericAttributeBase(UDAAttributeSet::GetManaAttribute(), FMath::Min(Max, Cur + Stats.RestoreMana));
		}

		if (Stats.BuffDurationSeconds > 0.f && (Stats.BonusMaxHealth > 0.f || Stats.BonusMaxStamina > 0.f || Stats.BonusStaminaRegenRate > 0.f))
		{
			if (Stats.Kind == EDAConsumableKind::Food && ActiveFoodBuffHandle.IsValid())
			{
				ASC->RemoveActiveGameplayEffect(ActiveFoodBuffHandle);
				ActiveFoodBuffHandle.Invalidate();
			}
			UGameplayEffect* BuffGE = NewObject<UGameplayEffect>(GetTransientPackage(), NAME_None, RF_Transient);
			BuffGE->DurationPolicy = EGameplayEffectDurationType::HasDuration;
			BuffGE->DurationMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(Stats.BuffDurationSeconds));

			auto AddMod = [&](const FGameplayAttribute& Attr, float Magnitude)
			{
				if (Magnitude > 0.f)
				{
					FGameplayModifierInfo& Mod = BuffGE->Modifiers.AddDefaulted_GetRef();
					Mod.Attribute = Attr;
					Mod.ModifierOp = EGameplayModOp::Additive;
					Mod.ModifierMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(Magnitude));
				}
			};
			AddMod(UDAAttributeSet::GetMaxHealthAttribute(), Stats.BonusMaxHealth);
			AddMod(UDAAttributeSet::GetMaxStaminaAttribute(), Stats.BonusMaxStamina);
			AddMod(UDAAttributeSet::GetStaminaRegenRateAttribute(), Stats.BonusStaminaRegenRate);

			const FActiveGameplayEffectHandle Handle = ASC->ApplyGameplayEffectToSelf(BuffGE, 1.f, ASC->MakeEffectContext());
			if (Stats.Kind == EDAConsumableKind::Food)
			{
				ActiveFoodBuffHandle = Handle;
			}
		}
	}
	return EDAConsumeResult::Success;
}

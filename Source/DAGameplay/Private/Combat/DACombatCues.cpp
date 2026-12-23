// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Combat/DACombatCues.h"
#include "Abilities/DAGA_Dodge.h"
#include "Abilities/DAGA_MeleeAttack.h"
#include "AbilitySystemComponent.h"
#include "Combat/DACombatHit.h"
#include "Engine/HitResult.h"
#include "GameFramework/Pawn.h"
#include "Items/DAEquipmentComponent.h"
#include "Items/DAEquipmentTags.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Items/DAItemDefinition.h"

FDACombatCueNative UDACombatCueComponent::OnCueNative;

namespace DACombatCuesPrivate
{
	/** Server: the material of what Owner (the actor with the gear) holds up to guard with. */
	EDAImpactMaterial GuardMaterial(const AActor* Owner)
	{
		const UDAEquipmentComponent* Gear = Owner ? Owner->FindComponentByClass<UDAEquipmentComponent>() : nullptr;
		const UDAItemCatalogSubsystem* Catalog = Gear ? UDAItemCatalogSubsystem::Get(Owner) : nullptr;
		if (!Catalog)
		{
			return EDAImpactMaterial::Metal; // Enemies: their weapon.
		}
		EDAArmourClass Shield = EDAArmourClass::None;
		for (int32 Slot = 0; Slot < Gear->NumSlots(); ++Slot)
		{
			const FName ItemId = Gear->GetEquippedItem(Slot);
			const UDAItemDefinition* Item = ItemId.IsNone() ? nullptr : Catalog->FindItemDefinition(ItemId);
			if (Item && !Item->bIsWeapon && Item->EquipSlot.MatchesTag(DAEquipmentTags::Equip_Slot_OffHand))
			{
				Shield = Item->ArmourClass;
				break;
			}
		}
		const FName WeaponId = Gear->GetWieldedWeaponItem();
		const UDAItemDefinition* Weapon = WeaponId.IsNone() ? nullptr : Catalog->FindItemDefinition(WeaponId);
		return FDACombatCueRules::ForGuard(Shield, Weapon ? Weapon->Weapon.Kind : EDAWeaponKind::Unarmed);
	}
}

EDAImpactMaterial FDACombatCueRules::ForBody(EDAArmourClass Armour)
{
	return Armour == EDAArmourClass::Mail || Armour == EDAArmourClass::Plate ? EDAImpactMaterial::Metal : EDAImpactMaterial::Flesh;
}

EDAImpactMaterial FDACombatCueRules::ForGuard(EDAArmourClass Shield, EDAWeaponKind Weapon)
{
	if (Shield != EDAArmourClass::None)
	{
		// The roundshield counts as Cloth and the iron-faced one as Mail (DAItemPresets).
		return ForBody(Shield) == EDAImpactMaterial::Metal ? EDAImpactMaterial::Metal : EDAImpactMaterial::Wood;
	}
	switch (Weapon)
	{
	case EDAWeaponKind::Dagger:
	case EDAWeaponKind::Sword:
	case EDAWeaponKind::Axe:
		return EDAImpactMaterial::Metal;
	case EDAWeaponKind::Spear:
	case EDAWeaponKind::Bow:
	case EDAWeaponKind::Staff:
		return EDAImpactMaterial::Wood;
	default:
		return EDAImpactMaterial::Flesh;
	}
}

bool FDACombatCueRules::IsHeard(EDACombatHitOutcome Outcome)
{
	return Outcome == EDACombatHitOutcome::Parried || Outcome == EDACombatHitOutcome::Executed || FDACombatHits::Landed(Outcome);
}

UDACombatCueComponent::UDACombatCueComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true); // For the multicast; it has no replicated state.
}

void UDACombatCueComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Unbind();
	Super::EndPlay(EndPlayReason);
}

void UDACombatCueComponent::BindAbilities(UAbilitySystemComponent* AbilitySystem)
{
	if (BoundAbilities.Get() == AbilitySystem && CommitHandle.IsValid())
	{
		return;
	}
	Unbind();
	if (AbilitySystem)
	{
		BoundAbilities = AbilitySystem;
		// Committed, not activated: a swing there is no stamina for makes no sound. Runs on the server and, predicted,
		// on the client of the player who pressed the button.
		CommitHandle = AbilitySystem->AbilityCommittedCallbacks.AddUObject(this, &UDACombatCueComponent::OnAbilityCommitted);
	}
}

void UDACombatCueComponent::Unbind()
{
	if (UAbilitySystemComponent* AbilitySystem = BoundAbilities.Get())
	{
		AbilitySystem->AbilityCommittedCallbacks.Remove(CommitHandle);
	}
	BoundAbilities.Reset();
	CommitHandle.Reset();
}

bool UDACombatCueComponent::IsLocalPlayer() const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	return Pawn && Pawn->IsLocallyControlled() && Pawn->IsPlayerControlled();
}

void UDACombatCueComponent::OnAbilityCommitted(UGameplayAbility* Ability)
{
	const UAbilitySystemComponent* AbilitySystem = BoundAbilities.Get();
	if (!Ability || !AbilitySystem || AbilitySystem->GetAvatarActor() != GetOwner())
	{
		return;
	}
	FDACombatCue Cue;
	if (const UDAGA_MeleeAttack* Attack = Cast<UDAGA_MeleeAttack>(Ability))
	{
		const FDAWeaponStats& Stats = Attack->GetActiveWeapon();
		Cue.Kind = EDACombatCueKind::Swing;
		Cue.Weapon = Stats.Kind;
		Cue.Delay = Stats.HitDelay;
		Cue.bHeavy = Attack->IsHeavyAttack();
		const AActor* GearOwner = AbilitySystem->GetOwnerActor();
		const UDAEquipmentComponent* Gear = GearOwner ? GearOwner->FindComponentByClass<UDAEquipmentComponent>() : nullptr;
		Cue.WeaponItem = Gear ? Gear->GetWieldedWeaponItem() : NAME_None;
	}
	else if (Ability->IsA<UDAGA_Dodge>())
	{
		Cue.Kind = EDACombatCueKind::Dodge;
	}
	else
	{
		return;
	}

	if (IsLocalPlayer())
	{
		Broadcast(Cue);
	}
	if (GetOwner()->HasAuthority() && GetNetMode() != NM_Standalone)
	{
		MulticastCue(Cue);
	}
}

void UDACombatCueComponent::ServerCue(const FDACombatCue& Cue)
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}
	if (GetNetMode() == NM_Standalone)
	{
		Broadcast(Cue);
	}
	else
	{
		MulticastCue(Cue);
	}
}

void UDACombatCueComponent::MulticastCue_Implementation(const FDACombatCue& Cue)
{
	const bool bPredicted = Cue.Kind == EDACombatCueKind::Swing || Cue.Kind == EDACombatCueKind::Dodge;
	if (GetNetMode() == NM_DedicatedServer || (bPredicted && IsLocalPlayer()))
	{
		return; // Nobody to hear it, or they already have.
	}
	Broadcast(Cue);
}

void UDACombatCueComponent::Broadcast(const FDACombatCue& Cue) const
{
	if (AActor* Character = GetOwner())
	{
		OnCueNative.Broadcast(*Character, Cue);
	}
}

void UDACombatCueComponent::ServerReportHit(const UAbilitySystemComponent& TargetASC, EDACombatHitOutcome Outcome, const FDACombatHit& Hit)
{
	const AActor* Target = TargetASC.GetAvatarActor();
	UDACombatCueComponent* Cues = IsValid(Target) ? Target->FindComponentByClass<UDACombatCueComponent>() : nullptr;
	if (!Cues || !FDACombatCueRules::IsHeard(Outcome))
	{
		return;
	}
	FDACombatCue Cue;
	Cue.Kind = EDACombatCueKind::Impact;
	Cue.bHeavy = Hit.bHeavy;
	Cue.bParried = Outcome == EDACombatHitOutcome::Parried;
	Cue.bGuarded = Cue.bParried || Outcome == EDACombatHitOutcome::Blocked;
	Cue.Location = Target->GetActorLocation();
	if (Cue.bGuarded)
	{
		Cue.Material = DACombatCuesPrivate::GuardMaterial(TargetASC.GetOwnerActor());
	}
	else if (Cues->BodyMaterial.IsSet())
	{
		Cue.Material = Cues->BodyMaterial.GetValue();
	}
	else
	{
		FGameplayTagContainer Tags;
		TargetASC.GetOwnedGameplayTags(Tags);
		Cue.Material = FDACombatCueRules::ForBody(FDAWeaponRules::ArmourFromTags(Tags));
	}
	Cues->ServerCue(Cue);
}

void UDACombatCueComponent::ServerReportWorldHit(const AActor* Attacker, const FHitResult& Hit, bool bHeavy)
{
	if (UDACombatCueComponent* Cues = IsValid(Attacker) ? Attacker->FindComponentByClass<UDACombatCueComponent>() : nullptr)
	{
		FDACombatCue Cue;
		Cue.Kind = EDACombatCueKind::WorldImpact;
		Cue.bHeavy = bHeavy;
		Cue.Location = Hit.ImpactPoint;
		Cue.Normal = Hit.ImpactNormal;
		Cues->ServerCue(Cue);
	}
}

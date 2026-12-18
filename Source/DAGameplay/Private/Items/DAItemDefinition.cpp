// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Items/DAItemDefinition.h"
#include "GameplayEffect.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "DAItemDefinition"

const FPrimaryAssetType UDAItemDefinition::ItemAssetType(TEXT("DAItem"));

FPrimaryAssetId UDAItemDefinition::GetPrimaryAssetId() const
{
	if (HasAnyFlags(RF_ClassDefaultObject))
	{
		return Super::GetPrimaryAssetId();
	}
	return FPrimaryAssetId(ItemAssetType, GetFName());
}

#if WITH_EDITOR
EDataValidationResult UDAItemDefinition::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	if (Result == EDataValidationResult::NotValidated)
	{
		Result = EDataValidationResult::Valid;
	}

	if (MaxStack < 1)
	{
		Context.AddError(LOCTEXT("BadMaxStack", "MaxStack must be at least 1."));
		Result = EDataValidationResult::Invalid;
	}
	if (Weight < 0.f)
	{
		Context.AddError(LOCTEXT("BadWeight", "Weight cannot be negative."));
		Result = EDataValidationResult::Invalid;
	}
	if (DisplayName.IsEmpty())
	{
		Context.AddWarning(LOCTEXT("NoDisplayName", "Item has no DisplayName."));
	}

	if (bTetherEligible && !EquipSlot.IsValid())
	{
		Context.AddWarning(LOCTEXT("TetherNotGear", "Item is Tether eligible but has no EquipSlot, so it can never go in a Tether slot."));
	}
	if (!EquipSlot.IsValid() && !EquippedEffects.IsEmpty())
	{
		Context.AddWarning(LOCTEXT("EffectsNotGear", "Item has EquippedEffects but no EquipSlot, so they never apply."));
	}
	if (bIsWeapon)
	{
		const FString WeaponProblem = FDAWeaponRules::Validate(Weapon);
		if (!WeaponProblem.IsEmpty())
		{
			Context.AddError(FText::Format(LOCTEXT("BadWeapon", "Weapon: {0}."), FText::FromString(WeaponProblem)));
			Result = EDataValidationResult::Invalid;
		}
		if (!EquipSlot.IsValid())
		{
			Context.AddWarning(LOCTEXT("WeaponNotGear", "Item is a weapon but has no EquipSlot, so it can never be wielded."));
		}
	}
	for (int32 Index = 0; Index < EquippedEffects.Num(); ++Index)
	{
		const TSubclassOf<UGameplayEffect>& EffectClass = EquippedEffects[Index];
		const UGameplayEffect* Effect = EffectClass ? EffectClass->GetDefaultObject<UGameplayEffect>() : nullptr;
		if (!Effect)
		{
			Context.AddError(FText::Format(LOCTEXT("NullEffect", "EquippedEffects[{0}] is empty."), Index));
			Result = EDataValidationResult::Invalid;
		}
		else if (Effect->DurationPolicy != EGameplayEffectDurationType::Infinite)
		{
			// An instant or timed effect would apply again on every equip, which players could farm.
			Context.AddError(FText::Format(LOCTEXT("NotInfinite", "EquippedEffects[{0}] ({1}) must be an Infinite effect."), Index, FText::FromString(EffectClass->GetName())));
			Result = EDataValidationResult::Invalid;
		}
	}
	return Result;
}
#endif

#undef LOCTEXT_NAMESPACE

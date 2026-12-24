// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Enemies/DAEnemyDefinition.h"
#include "Enemies/DAEnemyPresets.h"
#include "Misc/DataValidation.h"

const FPrimaryAssetType UDAEnemyDefinition::AssetType(TEXT("DAEnemy"));

UDAEnemyDefinition::UDAEnemyDefinition()
{
	// One default attack so a freshly made asset is valid: a slow overhead swing.
	FDAEnemyAttack Swing;
	Swing.Name = TEXT("Swing");
	Attacks.Add(Swing);
}

FPrimaryAssetId UDAEnemyDefinition::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(AssetType, GetFName());
}

FDADamageResistances UDAEnemyDefinition::GetTotalResistances() const
{
	const FName Names[] = {GetEnemyId(), bRootrotTouched ? DAEnemyPresets::RootrotFaction : FName(), Faction};
	return FDADamageRules::CreatureResistances(ArmourClass, BodySurface, Names, Resistances, FDADamageTypeSettings::Get());
}

FString UDAEnemyDefinition::Validate() const
{
	if (MaxHealth < 1.f)
	{
		return TEXT("MaxHealth must be at least 1.");
	}
	if (MaxPosture < 0.f)
	{
		return TEXT("MaxPosture can't be negative. Use 0 for an enemy that never staggers.");
	}
	if (Attacks.IsEmpty())
	{
		return TEXT("An enemy needs at least one attack.");
	}
	if (Aggro.LeashRadius <= Aggro.AggroRadius)
	{
		return TEXT("LeashRadius must be larger than AggroRadius, or the enemy resets as soon as it notices someone.");
	}
	for (const FDAEnemyAttack& Attack : Attacks)
	{
		const FString Problem = Attack.Validate();
		if (!Problem.IsEmpty())
		{
			return Problem;
		}
	}
	if (Loot.MaxCoins > 0 && Loot.MinCoins > Loot.MaxCoins)
	{
		return TEXT("Loot MinCoins is above MaxCoins.");
	}
	return Animal.Validate();
}

#if WITH_EDITOR
EDataValidationResult UDAEnemyDefinition::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	const FString Problem = Validate();
	if (!Problem.IsEmpty())
	{
		Context.AddError(FText::FromString(Problem));
		Result = EDataValidationResult::Invalid;
	}
	return Result == EDataValidationResult::NotValidated ? EDataValidationResult::Valid : Result;
}
#endif

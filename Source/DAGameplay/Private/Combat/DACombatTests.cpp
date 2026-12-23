// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Misc/AutomationTest.h"
#include "Abilities/DAGA_Block.h"
#include "Abilities/DAGA_Heal.h"
#include "Abilities/DAGA_MeleeAttack.h"
#include "Bank/DABankVault.h"
#include "Combat/DACombatTuning.h"
#include "World/DALoreMarker.h"
#include "Combat/DAProjectile.h"
#include "Combat/DARespawnShrine.h"
#include "Items/DAItemDefinition.h"
#include "Items/DAItemPresets.h"
#include "DAGameplayTags.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACombatBlockMitigationTest, "DA.Gameplay.Combat.BlockMitigation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDACombatBlockMitigationTest::RunTest(const FString& Parameters)
{
	FDACombatTuningSettings Tuning;
	const FDADefenseResolution Res = FDACombatRules::ResolveDefense(
		40.f, false, false, true, false, 100.f, 50.f, Tuning);

	TestTrue(TEXT("Blocked flag is set"), Res.bBlocked);
	TestFalse(TEXT("Not parried"), Res.bParried);
	TestFalse(TEXT("Posture holds on first light hit"), Res.bPostureBroken);
	TestEqual(TEXT("75% damage mitigated (40 -> 10)"), Res.FinalHealthDamage, 10.f);
	TestEqual(TEXT("Light posture damage applied"), Res.DefenderPostureDamage, 15.f);
	TestEqual(TEXT("Block stamina cost applied"), Res.DefenderStaminaCost, 12.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACombatParryTest, "DA.Gameplay.Combat.ParryNegatesDamageAndCountersPosture",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDACombatParryTest::RunTest(const FString& Parameters)
{
	FDACombatTuningSettings Tuning;
	const FDADefenseResolution Res = FDACombatRules::ResolveDefense(
		60.f, false, true, true, true, 100.f, 50.f, Tuning);

	TestTrue(TEXT("Parry succeeded"), Res.bParried);
	TestFalse(TEXT("Parry bypasses regular block cost"), Res.bBlocked);
	TestEqual(TEXT("Parry negates all HP damage"), Res.FinalHealthDamage, 0.f);
	TestEqual(TEXT("Parry deals counter posture damage to attacker"), Res.AttackerPostureDamage, 45.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACombatPostureBreakTest, "DA.Gameplay.Combat.PostureBreakThreshold",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDACombatPostureBreakTest::RunTest(const FString& Parameters)
{
	FDACombatTuningSettings Tuning;
	const FDADefenseResolution Res = FDACombatRules::ResolveDefense(
		50.f, false, false, true, true, 20.f, 40.f, Tuning);

	TestTrue(TEXT("Heavy attack breaks remaining 20 posture"), Res.bPostureBroken);
	TestEqual(TEXT("Guard-break leaks full unmitigated damage"), Res.FinalHealthDamage, 50.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACombatHeavyScalingTest, "DA.Gameplay.Combat.HeavyAttackScaling",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDACombatHeavyScalingTest::RunTest(const FString& Parameters)
{
	FDACombatTuningSettings Tuning;
	FDAWeaponStats Light;
	Light.BaseDamage = 20.f;
	Light.StaminaCost = 10.f;
	Light.HitDelay = 0.3f;
	Light.SwingDuration = 0.6f;

	const FDAWeaponStats Heavy = FDACombatRules::ComputeHeavyStats(Light, Tuning);
	TestEqual(TEXT("Heavy damage scales x1.65"), Heavy.BaseDamage, 33.f);
	TestEqual(TEXT("Heavy stamina scales x1.75"), Heavy.StaminaCost, 17.5f);
	TestTrue(TEXT("Heavy swing duration scales slower"), Heavy.SwingDuration > Light.SwingDuration);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACombatDownedDefaultsTest, "DA.Gameplay.Combat.DownedAndReviveDefaults",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDACombatDownedDefaultsTest::RunTest(const FString& Parameters)
{
	FDACombatTuningSettings Tuning;
	TestEqual(TEXT("Downed timer matches 20s GDD spec"), Tuning.DownedDurationSeconds, 20.f);
	TestTrue(TEXT("Revive fraction is positive and <= 1"), Tuning.ReviveHealthFraction > 0.f && Tuning.ReviveHealthFraction <= 1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACombatHeavyAbilityDefaultsTest, "DA.Gameplay.Combat.HeavyAbilityDefaults",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDACombatHeavyAbilityDefaultsTest::RunTest(const FString& Parameters)
{
	const UDAGA_HeavyAttack* HeavyCDO = GetDefault<UDAGA_HeavyAttack>();
	TestNotNull(TEXT("Heavy attack CDO exists"), HeavyCDO);
	if (HeavyCDO)
	{
		TestTrue(TEXT("Heavy attack binds Input.Melee.Heavy"), HeavyCDO->InputTag == DAGameplayTags::Input_Melee_Heavy);
		TestTrue(TEXT("Heavy attack carries Ability.Melee.Heavy"),
			HeavyCDO->GetAssetTags().HasTagExact(DAGameplayTags::Ability_Melee_Heavy));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACombatBlockAbilityDefaultsTest, "DA.Gameplay.Combat.BlockAbilityDefaults",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDACombatBlockAbilityDefaultsTest::RunTest(const FString& Parameters)
{
	const UDAGA_Block* BlockCDO = GetDefault<UDAGA_Block>();
	TestNotNull(TEXT("Block ability CDO exists"), BlockCDO);
	if (BlockCDO)
	{
		TestTrue(TEXT("Block binds Input.Block"), BlockCDO->InputTag == DAGameplayTags::Input_Block);
		TestTrue(TEXT("Block carries Ability.Block"),
			BlockCDO->GetAssetTags().HasTagExact(DAGameplayTags::Ability_Block));
		TestEqual(TEXT("Parry window comes from Project Settings"), BlockCDO->ResolveParryWindowSeconds(),
			FDACombatTuningSettings::Get().ParryWindowSeconds);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACombatPostureRegenTest, "DA.Gameplay.Combat.PostureRegen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDACombatPostureRegenTest::RunTest(const FString& Parameters)
{
	FDACombatTuningSettings Tuning;
	// Before delay expires: no posture regen.
	const float Locked = FDACombatRules::ComputePostureRegen(
		40.f, 100.f, Tuning.PostureRegenPerSecond, Tuning.PostureRegenDelaySeconds, 1.0f, 0.5f);
	TestEqual(TEXT("Posture does not regenerate before delay"), Locked, 40.f);

	// After delay expires: regenerates at 12/s * 0.5s = +6.
	const float Regen = FDACombatRules::ComputePostureRegen(
		40.f, 100.f, Tuning.PostureRegenPerSecond, Tuning.PostureRegenDelaySeconds, 2.5f, 0.5f);
	TestEqual(TEXT("Posture regenerates after delay"), Regen, 46.f);

	// Clamps at MaxPosture.
	const float Clamped = FDACombatRules::ComputePostureRegen(
		98.f, 100.f, Tuning.PostureRegenPerSecond, Tuning.PostureRegenDelaySeconds, 3.0f, 1.0f);
	TestEqual(TEXT("Posture clamps at MaxPosture"), Clamped, 100.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACombatReviveHealthTest, "DA.Gameplay.Combat.ReviveHealthCalculation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDACombatReviveHealthTest::RunTest(const FString& Parameters)
{
	FDACombatTuningSettings Tuning;
	TestEqual(TEXT("Revive restores 35% of 200 MaxHealth"), FDACombatRules::ComputeReviveHealth(200.f, Tuning), 70.f);
	TestEqual(TEXT("Zero MaxHealth returns 0 safely"), FDACombatRules::ComputeReviveHealth(0.f, Tuning), 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACombatHealAbilityDefaultsTest, "DA.Gameplay.Combat.HealAbilityDefaults",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDACombatHealAbilityDefaultsTest::RunTest(const FString& Parameters)
{
	const UDAGA_Heal* HealCDO = GetDefault<UDAGA_Heal>();
	TestNotNull(TEXT("Heal ability CDO exists"), HealCDO);
	if (HealCDO)
	{
		TestTrue(TEXT("Heal binds Input.Heal"), HealCDO->InputTag == DAGameplayTags::Input_Heal);
		TestTrue(TEXT("Heal carries Ability.Heal"),
			HealCDO->GetAssetTags().HasTagExact(DAGameplayTags::Ability_Heal));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACombatBandageRulesTest, "DA.Gameplay.Combat.BandageHealRules",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDACombatBandageRulesTest::RunTest(const FString& Parameters)
{
	FDACombatTuningSettings Tuning;
	TestFalse(TEXT("Cannot bandage at full health"), FDACombatRules::CanBandageHeal(100.f, 100.f, 10.f, false, Tuning));
	TestFalse(TEXT("Cannot bandage while busy in combat"), FDACombatRules::CanBandageHeal(60.f, 100.f, 10.f, true, Tuning));
	TestFalse(TEXT("Cannot bandage before out-of-combat delay"), FDACombatRules::CanBandageHeal(60.f, 100.f, 2.f, false, Tuning));
	TestTrue(TEXT("Can bandage out of combat when injured"), FDACombatRules::CanBandageHeal(60.f, 100.f, 5.f, false, Tuning));

	const float TickHeal = FDACombatRules::ComputeBandageTickHeal(60.f, 100.f, Tuning.BandageTotalHeal, Tuning.BandageDurationSeconds, Tuning.BandageTickIntervalSeconds);
	TestEqual(TEXT("Bandage heals 5 HP per 0.5s tick (45 over 4.5s)"), TickHeal, 5.f);
	const float ClampedTick = FDACombatRules::ComputeBandageTickHeal(98.f, 100.f, Tuning.BandageTotalHeal, Tuning.BandageDurationSeconds, Tuning.BandageTickIntervalSeconds);
	TestEqual(TEXT("Bandage tick clamps at MaxHealth"), ClampedTick, 2.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACombatLockOnScoringTest, "DA.Gameplay.Combat.LockOnCandidateScoring",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDACombatLockOnScoringTest::RunTest(const FString& Parameters)
{
	const float MinCos = FMath::Cos(FMath::DegreesToRadians(45.f));
	TestTrue(TEXT("Out of range rejected"), FDACombatRules::ScoreLockOnCandidate(2000.f, 1.f, 1800.f, MinCos) < 0.f);
	TestTrue(TEXT("Outside cone rejected"), FDACombatRules::ScoreLockOnCandidate(500.f, 0.2f, 1800.f, MinCos) < 0.f);

	const float CenterClose = FDACombatRules::ScoreLockOnCandidate(400.f, 0.99f, 1800.f, MinCos);
	const float OffCenterFar = FDACombatRules::ScoreLockOnCandidate(1200.f, 0.75f, 1800.f, MinCos);
	TestTrue(TEXT("Centered closer target outscores off-center farther target"), CenterClose > OffCenterFar);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACombatArmourMobilityTest, "DA.Gameplay.Combat.ArmourMobilityDifferences",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDACombatArmourMobilityTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("Cloth moves faster than Plate"),
		FDACombatRules::GetArmourMoveSpeedMultiplier(EDAArmourClass::Cloth) > FDACombatRules::GetArmourMoveSpeedMultiplier(EDAArmourClass::Plate));
	const FDACombatTuningSettings Tuning;
	const FDADodgePlan Leather = FDACombatRules::ComputeDodge(EDAArmourClass::Leather, Tuning);
	const FDADodgePlan Plate = FDACombatRules::ComputeDodge(EDAArmourClass::Plate, Tuning);
	TestTrue(TEXT("Plate dodge costs more stamina than Leather"), Plate.StaminaCost > Leather.StaminaCost);
	TestTrue(TEXT("and carries less far"), Plate.Distance < Leather.Distance);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACombatShrineHelperTest, "DA.Gameplay.Combat.ShrineRespawnHelper",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDACombatShrineHelperTest::RunTest(const FString& Parameters)
{
	TestNull(TEXT("Null world returns null shrine safely"), ADARespawnShrine::FindNearestShrine(nullptr, FVector::ZeroVector));
	const ADARespawnShrine* ShrineCDO = GetDefault<ADARespawnShrine>();
	TestNotNull(TEXT("Shrine CDO exists"), ShrineCDO);
	if (ShrineCDO)
	{
		TestTrue(TEXT("Shrine is active by default"), ShrineCDO->IsShrineActive());
		TestTrue(TEXT("Shrine respawn offset clears ground"), ShrineCDO->GetRespawnTransform().GetLocation().Z > 0.f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACombatProjectileAimTest, "DA.Gameplay.Combat.ProjectileAimConvergence",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDACombatProjectileAimTest::RunTest(const FString& Parameters)
{
	const FVector Muzzle(100.f, 30.f, 150.f);
	const FVector AimPoint(2100.f, 30.f, 150.f);
	const FVector Vel = ADAProjectile::ComputeLaunchVelocity(Muzzle, AimPoint, 4200.f);
	TestTrue(TEXT("Velocity points along converged aim vector"), Vel.GetSafeNormal().Equals(FVector(1.f, 0.f, 0.f), 0.001f));
	TestEqual(TEXT("Velocity magnitude matches projectile speed"), Vel.Size(), 4200.0);

	const ADAProjectile* ProjCDO = GetDefault<ADAProjectile>();
	TestNotNull(TEXT("Projectile CDO exists"), ProjCDO);
	if (ProjCDO)
	{
		TestTrue(TEXT("Projectile replicates"), ProjCDO->GetIsReplicated());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACombatExpandedCatalogTest, "DA.Gameplay.Combat.ItemAndRecipeCatalogExpanded",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDACombatExpandedCatalogTest::RunTest(const FString& Parameters)
{
	const TArray<FName> Items = DAItemPresets::GetItemIds();
	const TArray<FName> Recipes = DAItemPresets::GetRecipeIds();
	TestTrue(TEXT("Item_Bandage preset exists"), Items.Contains(FName(TEXT("Item_Bandage"))));
	TestTrue(TEXT("Item_WarBow preset exists"), Items.Contains(FName(TEXT("Item_WarBow"))));
	TestTrue(TEXT("Item_SteelSword preset exists"), Items.Contains(FName(TEXT("Item_SteelSword"))));
	TestTrue(TEXT("Item_SteelPlate preset exists"), Items.Contains(FName(TEXT("Item_SteelPlate"))));
	TestTrue(TEXT("Recipe_SteelSword preset exists"), Recipes.Contains(FName(TEXT("Recipe_SteelSword"))));
	TestTrue(TEXT("Recipe_Bandage preset exists"), Recipes.Contains(FName(TEXT("Recipe_Bandage"))));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDABankTransferTest, "DA.Gameplay.Bank.DepositWithdrawItems",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDABankTransferTest::RunTest(const FString& Parameters)
{
	struct FStubCatalog : public FDAItemCatalog
	{
		TStrongObjectPtr<UDAItemDefinition> Def;
		virtual const UDAItemDefinition* FindItemDefinition(FName ItemId) const override
		{
			return ItemId == FName(TEXT("Item_IronIngot")) ? Def.Get() : nullptr;
		}
		virtual const UDARecipeDefinition* FindRecipeDefinition(FName RecipeId) const override
		{
			return nullptr;
		}
	};
	FStubCatalog Catalog;
	Catalog.Def.Reset(DAItemPresets::CreateItem(FName(TEXT("Item_IronIngot")), GetTransientPackage()));

	FDAInventory PlayerBag;
	PlayerBag.Initialize(4, 0.f);
	FDAInventory BankVault;
	BankVault.Initialize(10, 0.f);

	const FName Ingot(TEXT("Item_IronIngot"));
	TestEqual(TEXT("Seed player bag"), PlayerBag.AddItem(Catalog, Ingot, 5), EDAInventoryResult::Success);

	TestEqual(TEXT("Deposit 3 ingots into bank"),
		UDABankComponent::TransferItem(Catalog, PlayerBag, BankVault, Ingot, 3), EDAInventoryResult::Success);
	TestEqual(TEXT("Player holds 2"), PlayerBag.CountItem(Ingot), 2);
	TestEqual(TEXT("Bank holds 3"), BankVault.CountItem(Ingot), 3);

	TestEqual(TEXT("Withdraw 2 ingots back"),
		UDABankComponent::TransferItem(Catalog, BankVault, PlayerBag, Ingot, 2), EDAInventoryResult::Success);
	TestEqual(TEXT("Player holds 4"), PlayerBag.CountItem(Ingot), 4);
	TestEqual(TEXT("Bank holds 1"), BankVault.CountItem(Ingot), 1);

	TestEqual(TEXT("Over-withdraw rejected atomically"),
		UDABankComponent::TransferItem(Catalog, BankVault, PlayerBag, Ingot, 5), EDAInventoryResult::NotEnoughItems);
	TestEqual(TEXT("Bank unchanged after failed withdraw"), BankVault.CountItem(Ingot), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDALoreMarkerDefaultsTest, "DA.Gameplay.World.LoreMarkerDefaults",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDALoreMarkerDefaultsTest::RunTest(const FString& Parameters)
{
	const ADALoreMarker* MarkerCDO = GetDefault<ADALoreMarker>();
	TestNotNull(TEXT("Lore marker CDO exists"), MarkerCDO);
	if (MarkerCDO)
	{
		TestFalse(TEXT("Default inscription non-empty"), MarkerCDO->FormatInscription().IsEmpty());
		TestFalse(TEXT("Interaction prompt non-empty"), MarkerCDO->GetInteractionPrompt(nullptr).IsEmpty());
	}
	return true;
}

#endif

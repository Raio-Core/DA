// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for stamina, costs and dodge defaults. No world or actor is needed: the regen math is
// plain functions and the rest reads class defaults or transient objects.
// Run: Window > Test Automation, filter "DA.Gameplay.Stamina", or
//   UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.Gameplay.Stamina;Quit" -unattended -nullrhi -nosound

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Abilities/DAGA_Dodge.h"
#include "Combat/DACombatTuning.h"
#include "Combat/DADodgeTurn.h"
#include "Abilities/DAGA_MeleeAttack.h"
#include "DAAttributeSet.h"
#include "DAGameplayTags.h"
#include "Effects/DAGameplayEffects.h"
#include "Effects/DAMMC_StaminaCost.h"
#include "GameplayEffect.h"
#include "Stamina/DAStaminaRules.h"
#include "UObject/StrongObjectPtr.h"

namespace DAStaminaTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	/** Finds the Override magnitude an instant effect sets on Attribute, or -1 if it sets none. */
	float FindOverride(const UGameplayEffect* Effect, const FGameplayAttribute& Attribute)
	{
		for (const FGameplayModifierInfo& Mod : Effect->Modifiers)
		{
			float Value = 0.f;
			if (Mod.Attribute == Attribute && Mod.ModifierOp == EGameplayModOp::Override
				&& Mod.ModifierMagnitude.GetStaticMagnitudeIfPossible(1.f, Value))
			{
				return Value;
			}
		}
		return -1.f;
	}
}

using namespace DAStaminaTests;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAStaminaRegenDelayTest, "DA.Gameplay.Stamina.Regen.WaitsForDelay", DAStaminaTests::TestFlags)
bool FDAStaminaRegenDelayTest::RunTest(const FString& Parameters)
{
	// Spent 0.5s ago with a 1s delay: nothing yet.
	TestEqual(TEXT("No regen inside the delay"), DAStaminaRules::ComputeRegen(40.f, 100.f, 15.f, 1.f, 0.5f, 0.1f), 40.f);
	// Delay ended 0.05s into a 0.1s tick: half a tick of regen.
	TestEqual(TEXT("Partial tick when the delay ends mid-tick"), DAStaminaRules::ComputeRegen(40.f, 100.f, 10.f, 1.f, 1.05f, 0.1f), 40.5f, 1.e-4f);
	// Long past the delay: a full tick.
	TestEqual(TEXT("Full tick after the delay"), DAStaminaRules::ComputeRegen(40.f, 100.f, 15.f, 1.f, 10.f, 0.1f), 41.5f, 1.e-4f);
	// Negative delay data is treated as zero.
	TestEqual(TEXT("Negative delay acts as none"), DAStaminaRules::ComputeRegen(40.f, 100.f, 10.f, -3.f, 0.f, 0.1f), 40.f);
	TestEqual(TEXT("Negative delay acts as none (after spend)"), DAStaminaRules::ComputeRegen(40.f, 100.f, 10.f, -3.f, 0.1f, 0.1f), 41.f, 1.e-4f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAStaminaRegenClampTest, "DA.Gameplay.Stamina.Regen.Clamps", DAStaminaTests::TestFlags)
bool FDAStaminaRegenClampTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Stops at Max"), DAStaminaRules::ComputeRegen(99.5f, 100.f, 15.f, 0.f, 5.f, 1.f), 100.f);
	TestEqual(TEXT("Never lowers stamina above Max"), DAStaminaRules::ComputeRegen(120.f, 100.f, 15.f, 0.f, 5.f, 1.f), 120.f);
	TestEqual(TEXT("Zero rate does nothing"), DAStaminaRules::ComputeRegen(10.f, 100.f, 0.f, 0.f, 5.f, 1.f), 10.f);
	TestEqual(TEXT("Negative rate does nothing"), DAStaminaRules::ComputeRegen(10.f, 100.f, -5.f, 0.f, 5.f, 1.f), 10.f);
	TestEqual(TEXT("Zero delta does nothing"), DAStaminaRules::ComputeRegen(10.f, 100.f, 15.f, 0.f, 5.f, 0.f), 10.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAStaminaAffordTest, "DA.Gameplay.Stamina.CanAfford", DAStaminaTests::TestFlags)
bool FDAStaminaAffordTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("Exact amount is affordable"), DAStaminaRules::CanAfford(20.f, 20.f));
	TestFalse(TEXT("Short by a little is not"), DAStaminaRules::CanAfford(19.9f, 20.f));
	TestTrue(TEXT("Free is always affordable"), DAStaminaRules::CanAfford(0.f, 0.f));
	TestTrue(TEXT("Negative cost is treated as free"), DAStaminaRules::CanAfford(0.f, -5.f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAStaminaAttributeClampTest, "DA.Gameplay.Stamina.Attributes.Clamp", DAStaminaTests::TestFlags)
bool FDAStaminaAttributeClampTest::RunTest(const FString& Parameters)
{
	TStrongObjectPtr<UDAAttributeSet> Set(NewObject<UDAAttributeSet>(GetTransientPackage(), NAME_None, RF_Transient));
	TestEqual(TEXT("Stamina starts full"), Set->GetStamina(), 100.f);
	TestEqual(TEXT("MaxStamina default"), Set->GetMaxStamina(), 100.f);
	TestTrue(TEXT("Regen rate default is positive"), Set->GetStaminaRegenRate() > 0.f);
	TestTrue(TEXT("Regen delay default is not negative"), Set->GetStaminaRegenDelay() >= 0.f);

	float Value = 150.f;
	Set->PreAttributeChange(UDAAttributeSet::GetStaminaAttribute(), Value);
	TestEqual(TEXT("Stamina clamps to MaxStamina"), Value, 100.f);
	Value = -10.f;
	Set->PreAttributeChange(UDAAttributeSet::GetStaminaAttribute(), Value);
	TestEqual(TEXT("Stamina clamps to 0"), Value, 0.f);
	Value = 0.f;
	Set->PreAttributeChange(UDAAttributeSet::GetMaxStaminaAttribute(), Value);
	TestEqual(TEXT("MaxStamina never drops below 1"), Value, 1.f);
	Value = -2.f;
	Set->PreAttributeChange(UDAAttributeSet::GetStaminaRegenRateAttribute(), Value);
	TestEqual(TEXT("Regen rate clamps to 0"), Value, 0.f);
	Value = -2.f;
	Set->PreAttributeChange(UDAAttributeSet::GetStaminaRegenDelayAttribute(), Value);
	TestEqual(TEXT("Regen delay clamps to 0"), Value, 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAStaminaDefaultEffectTest, "DA.Gameplay.Stamina.DefaultAttributesEffect", DAStaminaTests::TestFlags)
bool FDAStaminaDefaultEffectTest::RunTest(const FString& Parameters)
{
	const UGameplayEffect* Defaults = GetDefault<UDAGE_PlayerDefaultAttributes>();
	TestTrue(TEXT("Sets MaxStamina"), FindOverride(Defaults, UDAAttributeSet::GetMaxStaminaAttribute()) > 0.f);
	TestTrue(TEXT("Sets StaminaRegenRate"), FindOverride(Defaults, UDAAttributeSet::GetStaminaRegenRateAttribute()) > 0.f);
	TestTrue(TEXT("Sets StaminaRegenDelay"), FindOverride(Defaults, UDAAttributeSet::GetStaminaRegenDelayAttribute()) >= 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAStaminaCostEffectTest, "DA.Gameplay.Stamina.CostEffect", DAStaminaTests::TestFlags)
bool FDAStaminaCostEffectTest::RunTest(const FString& Parameters)
{
	const UGameplayEffect* Cost = GetDefault<UDAGE_StaminaCost>();
	TestTrue(TEXT("Cost is instant"), Cost->DurationPolicy == EGameplayEffectDurationType::Instant);
	if (!TestEqual(TEXT("One modifier"), Cost->Modifiers.Num(), 1))
	{
		return false;
	}
	const FGameplayModifierInfo& Mod = Cost->Modifiers[0];
	TestTrue(TEXT("Modifies Stamina"), Mod.Attribute == UDAAttributeSet::GetStaminaAttribute());
	TestTrue(TEXT("Additive"), Mod.ModifierOp == EGameplayModOp::Additive);
	TestTrue(TEXT("Uses the stamina cost calculation"),
		Mod.ModifierMagnitude.GetCustomMagnitudeCalculationClass() == UDAMMC_StaminaCost::StaticClass());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAStaminaAbilityCostTest, "DA.Gameplay.Stamina.AbilityCosts", DAStaminaTests::TestFlags)
bool FDAStaminaAbilityCostTest::RunTest(const FString& Parameters)
{
	const UDAGA_MeleeAttack* Melee = GetDefault<UDAGA_MeleeAttack>();
	const UDAGA_Dodge* Dodge = GetDefault<UDAGA_Dodge>();

	TestTrue(TEXT("Melee costs stamina"), Melee->GetStaminaCost() > 0.f);
	TestTrue(TEXT("Dodge costs stamina"), Dodge->GetStaminaCost() > 0.f);
	TestEqual(TEXT("MMC reads the melee cost"), UDAMMC_StaminaCost::GetStaminaCostOf(Melee), Melee->GetStaminaCost());
	TestEqual(TEXT("MMC reads the dodge cost"), UDAMMC_StaminaCost::GetStaminaCostOf(Dodge), Dodge->GetStaminaCost());
	TestEqual(TEXT("MMC returns 0 for no ability"), UDAMMC_StaminaCost::GetStaminaCostOf(nullptr), 0.f);
	TestTrue(TEXT("Melee uses the shared cost effect"), Melee->GetCostGameplayEffect() == GetDefault<UDAGE_StaminaCost>());
	TestTrue(TEXT("Dodge uses the shared cost effect"), Dodge->GetCostGameplayEffect() == GetDefault<UDAGE_StaminaCost>());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAStaminaDodgeTagsTest, "DA.Gameplay.Stamina.Dodge.Tags", DAStaminaTests::TestFlags)
bool FDAStaminaDodgeTagsTest::RunTest(const FString& Parameters)
{
	const UDAGA_Dodge* Dodge = GetDefault<UDAGA_Dodge>();
	TestTrue(TEXT("Dodge is bound to Input.Dodge"), Dodge->InputTag == DAGameplayTags::Input_Dodge);
	TestTrue(TEXT("Dodge has the Ability.Dodge tag"), Dodge->GetAssetTags().HasTagExact(DAGameplayTags::Ability_Dodge));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAStaminaDodgePlanTest, "DA.Gameplay.Stamina.Dodge.Plan", DAStaminaTests::TestFlags)
bool FDAStaminaDodgePlanTest::RunTest(const FString& Parameters)
{
	FDACombatTuningSettings Tuning;
	const FDADodgePlan Light = FDACombatRules::ComputeDodge(EDAArmourClass::None, Tuning);
	TestEqual(TEXT("Rolls for 0.4 s"), Light.DurationSeconds, 0.4f);
	TestEqual(TEXT("0.2 s of it untouchable"), Light.InvulnerabilityEnd - Light.InvulnerabilityStart, 0.2f);
	TestEqual(TEXT("Costs 25 stamina"), Light.StaminaCost, 25.f);
	TestEqual(TEXT("0.8 s between dodges"), Light.CooldownSeconds, 0.8f);
	TestEqual(TEXT("Goes the full distance"), Light.Distance, Tuning.DodgeDistance);

	Tuning.DodgeArmourScales.Plate.Distance = 0.5f;
	Tuning.DodgeArmourScales.Plate.InvulnerabilitySeconds = 0.5f;
	Tuning.DodgeArmourScales.Plate.CooldownSeconds = 2.f;
	const FDADodgePlan Plate = FDACombatRules::ComputeDodge(EDAArmourClass::Plate, Tuning);
	TestEqual(TEXT("Armour shortens the roll"), Plate.Distance, Tuning.DodgeDistance * 0.5f);
	TestEqual(TEXT("and the window"), Plate.InvulnerabilityEnd, 0.1f);
	TestEqual(TEXT("and stretches the cooldown"), Plate.CooldownSeconds, 1.6f);

	Tuning.DodgeInvulnerabilityStartSeconds = 0.3f;
	TestEqual(TEXT("The window never outlasts the roll"),
		FDACombatRules::ComputeDodge(EDAArmourClass::None, Tuning).InvulnerabilityEnd, 0.4f);
	Tuning.DodgeInvulnerabilitySeconds = 0.f;
	TestFalse(TEXT("No window at all"), FDACombatRules::ComputeDodge(EDAArmourClass::None, Tuning).HasInvulnerability());
	Tuning.bDodgeCooldownStartsAfterRoll = true;
	TestEqual(TEXT("Cooldown counted from the end of the roll"),
		FDACombatRules::ComputeDodge(EDAArmourClass::None, Tuning).CooldownSeconds, 1.2f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAStaminaDodgeCooldownTest, "DA.Gameplay.Stamina.Dodge.Cooldown", DAStaminaTests::TestFlags)
bool FDAStaminaDodgeCooldownTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Never dodged"), FDACombatRules::ComputeCooldownRemaining(5.0, -1.0e9, 0.8f), 0.f);
	TestEqual(TEXT("Just dodged"), FDACombatRules::ComputeCooldownRemaining(5.0, 5.0, 0.8f), 0.8f);
	TestEqual(TEXT("Halfway"), FDACombatRules::ComputeCooldownRemaining(5.5, 5.0, 0.8f), 0.3f);
	TestEqual(TEXT("Over"), FDACombatRules::ComputeCooldownRemaining(6.0, 5.0, 0.8f), 0.f);
	TestEqual(TEXT("The clock began again"), FDACombatRules::ComputeCooldownRemaining(1.0, 500.0, 0.8f), 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAStaminaDodgeDirectionTest, "DA.Gameplay.Stamina.Dodge.Direction", DAStaminaTests::TestFlags)
bool FDAStaminaDodgeDirectionTest::RunTest(const FString& Parameters)
{
	const FVector Forward(1.f, 0.f, 0.f);
	TestTrue(TEXT("Follows movement input"),
		UDAGA_Dodge::ResolveDodgeDirection(FVector(0.f, 2048.f, 0.f), Forward).Equals(FVector(0.f, 1.f, 0.f)));
	TestTrue(TEXT("Ignores vertical input"),
		UDAGA_Dodge::ResolveDodgeDirection(FVector(300.f, 0.f, 900.f), Forward).Equals(FVector(1.f, 0.f, 0.f)));
	TestTrue(TEXT("No input dodges backwards"),
		UDAGA_Dodge::ResolveDodgeDirection(FVector::ZeroVector, Forward).Equals(FVector(-1.f, 0.f, 0.f)));
	TestTrue(TEXT("Result is a unit vector"),
		FMath::IsNearlyEqual(UDAGA_Dodge::ResolveDodgeDirection(FVector(3.f, 4.f, 0.f), Forward).Size(), 1.f));
	TestTrue(TEXT("Degenerate forward still gives a direction"),
		UDAGA_Dodge::ResolveDodgeDirection(FVector::ZeroVector, FVector(0.f, 0.f, 1.f)).IsNormalized());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAStaminaDodgeTurnTest, "DA.Gameplay.Stamina.Dodge.Turn", DAStaminaTests::TestFlags)
bool FDAStaminaDodgeTurnTest::RunTest(const FString& Parameters)
{
	const FDACombatTuningSettings Tuning;
	TestEqual(TEXT("Turns over 0.1 s"), Tuning.DodgeTurnSeconds, 0.1f);
	TestTrue(TEXT("Stays facing the roll"), Tuning.DodgeFacing == EDADodgeFacing::HoldRollDirection);
	TestFalse(TEXT("Not in first person"), Tuning.bDodgeTurnsInFirstPerson);

	FDADodgeTurn Turn;
	TestFalse(TEXT("Idle until a dodge"), Turn.IsActive());

	// Facing 10 degrees, rolling to the right.
	Turn.Start(5.0, 10.f, 100.f, 0.1f);
	TestTrue(TEXT("Starts where the body faced"), FMath::IsNearlyEqual(Turn.GetYaw(5.0), 10.f, 0.01f));
	TestTrue(TEXT("Halfway"), FMath::IsNearlyEqual(Turn.GetYaw(5.05), 55.f, 0.01f));
	TestTrue(TEXT("Asking twice changes nothing"), FMath::IsNearlyEqual(Turn.GetYaw(5.05), 55.f, 0.01f));
	TestTrue(TEXT("Faces the roll"), FMath::IsNearlyEqual(Turn.GetYaw(5.1), 100.f, 0.01f));
	TestTrue(TEXT("and stays there"), FMath::IsNearlyEqual(Turn.GetYaw(5.4), 100.f, 0.01f));
	TestFalse(TEXT("until told the roll is over"), Turn.IsFinished(5.4));

	Turn.TurnBack(5.4, 100.f, Turn.GetOriginalYaw());
	TestTrue(TEXT("Turning back"), Turn.IsTurningBack());
	TestTrue(TEXT("Halfway back"), FMath::IsNearlyEqual(Turn.GetYaw(5.45), 55.f, 0.01f));
	TestFalse(TEXT("Not there yet"), Turn.IsFinished(5.45));
	TestTrue(TEXT("Back where it was"), FMath::IsNearlyEqual(Turn.GetYaw(5.51), 10.f, 0.01f));
	TestTrue(TEXT("and done"), Turn.IsFinished(5.51));

	Turn.Start(5.0, 170.f, -170.f, 0.1f);
	TestTrue(TEXT("Takes the short way round"), FMath::IsNearlyEqual(FMath::Abs(Turn.GetYaw(5.05)), 180.f, 0.01f));

	Turn.Start(5.0, 0.f, 90.f, 0.f);
	TestTrue(TEXT("No blend time turns at once"), FMath::IsNearlyEqual(Turn.GetYaw(5.0), 90.f, 0.01f));
	Turn.Stop();
	TestFalse(TEXT("Lets go"), Turn.IsActive());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS

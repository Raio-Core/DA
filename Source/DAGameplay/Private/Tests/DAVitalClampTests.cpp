// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Engine-level test: real ability system, real UDAAttributeSet, Infinite effects like gear uses.
// Checks that lowering a max value pulls the current value down, raising it does not refill it,
// and MaxHealth never reaches zero. Builds a throwaway game world, the same way the engine's own GAS tests do.
// Run: Window > Test Automation, filter "DA.Gameplay.Vitals".

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemComponent.h"
#include "DAAttributeSet.h"
#include "DAVitalRules.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameplayEffect.h"
#include "UObject/Package.h"

namespace DAVitalClampTests
{
	/** An Infinite effect that adds Magnitude to Attribute, built at runtime like the engine's GAS tests do. */
	UGameplayEffect* MakeInfiniteModifier(const FGameplayAttribute& Attribute, float Magnitude)
	{
		UGameplayEffect* Effect = NewObject<UGameplayEffect>(GetTransientPackage(), NAME_None, RF_Transient);
		Effect->DurationPolicy = EGameplayEffectDurationType::Infinite;
		FGameplayModifierInfo& Modifier = Effect->Modifiers.AddDefaulted_GetRef();
		Modifier.Attribute = Attribute;
		Modifier.ModifierOp = EGameplayModOp::Additive;
		Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(Magnitude));
		return Effect;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAVitalClampTest, "DA.Gameplay.Vitals.GAS.LoweringMaxClampsCurrent", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FDAVitalClampTest::RunTest(const FString& Parameters)
{
	namespace V = DAVitalClampTests;

	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	FWorldContext& WorldContext = GEngine->CreateNewWorldContext(EWorldType::Game);
	WorldContext.SetCurrentWorld(World);

	AActor* Actor = World->SpawnActor<AActor>();
	UAbilitySystemComponent* ASC = NewObject<UAbilitySystemComponent>(Actor);
	ASC->RegisterComponent();
	ASC->InitAbilityActorInfo(Actor, Actor);
	ASC->AddAttributeSetSubobject(NewObject<UDAAttributeSet>(Actor));

	const FGameplayAttribute Health = UDAAttributeSet::GetHealthAttribute();
	const FGameplayAttribute MaxHealth = UDAAttributeSet::GetMaxHealthAttribute();
	const FGameplayAttribute Stamina = UDAAttributeSet::GetStaminaAttribute();
	const FGameplayAttribute MaxStamina = UDAAttributeSet::GetMaxStaminaAttribute();

	TestTrue(TEXT("Test actor has authority"), Actor->HasAuthority());
	TestEqual(TEXT("Starts at 100 health"), ASC->GetNumericAttribute(Health), 100.f);

	// Gear raises MaxHealth; the character heals up to it.
	const FActiveGameplayEffectHandle Armor = ASC->ApplyGameplayEffectToSelf(V::MakeInfiniteModifier(MaxHealth, 50.f), 1.f, ASC->MakeEffectContext());
	TestTrue(TEXT("Armor applied"), Armor.IsValid());
	TestEqual(TEXT("MaxHealth with armor"), ASC->GetNumericAttribute(MaxHealth), 150.f);
	TestEqual(TEXT("Raising max does not refill health"), ASC->GetNumericAttribute(Health), 100.f);
	ASC->SetNumericAttributeBase(Health, 150.f);
	TestEqual(TEXT("Healed to the new max"), ASC->GetNumericAttribute(Health), 150.f);

	// Taking the armor off pulls Health down to the new max.
	ASC->RemoveActiveGameplayEffect(Armor);
	TestEqual(TEXT("MaxHealth back to 100"), ASC->GetNumericAttribute(MaxHealth), 100.f);
	TestEqual(TEXT("Health clamped to the lower max"), ASC->GetNumericAttribute(Health), 100.f);

	// A big MaxHealth penalty can never kill.
	const FActiveGameplayEffectHandle Curse = ASC->ApplyGameplayEffectToSelf(V::MakeInfiniteModifier(MaxHealth, -500.f), 1.f, ASC->MakeEffectContext());
	TestEqual(TEXT("MaxHealth floored"), ASC->GetNumericAttribute(MaxHealth), DAVitalRules::MinMaxHealth);
	TestEqual(TEXT("Health follows the floor, still alive"), ASC->GetNumericAttribute(Health), DAVitalRules::MinMaxHealth);
	ASC->RemoveActiveGameplayEffect(Curse);
	TestEqual(TEXT("Lifting the penalty does not refill health"), ASC->GetNumericAttribute(Health), DAVitalRules::MinMaxHealth);

	// Same for stamina.
	const FActiveGameplayEffectHandle Heavy = ASC->ApplyGameplayEffectToSelf(V::MakeInfiniteModifier(MaxStamina, -40.f), 1.f, ASC->MakeEffectContext());
	TestEqual(TEXT("Stamina clamped to the lower max"), ASC->GetNumericAttribute(Stamina), 60.f);
	ASC->RemoveActiveGameplayEffect(Heavy);
	TestEqual(TEXT("Stamina not refilled"), ASC->GetNumericAttribute(Stamina), 60.f);

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS

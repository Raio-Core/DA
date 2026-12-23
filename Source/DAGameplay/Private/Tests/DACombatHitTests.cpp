// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// The shared hit path: guard arc, parry retry, posture, and FDACombatHits::ServerApply against real ability systems.
// Run: Window > Test Automation, filter "DA.Gameplay.Combat.Hit".

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Abilities/DAGA_Block.h"
#include "Abilities/DAGA_Dodge.h"
#include "Abilities/DAGA_Heal.h"
#include "Abilities/DAGA_MeleeAttack.h"
#include "Combat/DACombatHit.h"
#include "Combat/DACombatTuning.h"
#include "Components/SceneComponent.h"
#include "DAAbilitySystemComponent.h"
#include "DAAttributeSet.h"
#include "DAGameplayTags.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Items/DAEquipmentTags.h"
#include "Items/DAItemDefinition.h"
#include "Items/DAItemPresets.h"
#include "Items/DAItemTags.h"
#include "Misc/Guid.h"
#include "UObject/Package.h"
#include "UObject/UnrealType.h"

namespace DACombatHitTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	/** A throwaway world with two fighters at the origin, both facing +X. */
	struct FArena
	{
		UWorld* World = nullptr;
		UDAAbilitySystemComponent* Attacker = nullptr;
		UDAAbilitySystemComponent* Defender = nullptr;

		FArena()
		{
			World = UWorld::CreateWorld(EWorldType::Game, false);
			GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
			Attacker = MakeFighter();
			Defender = MakeFighter();
		}

		~FArena()
		{
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
		}

		UDAAbilitySystemComponent* MakeFighter() const
		{
			AActor* Actor = World->SpawnActor<AActor>();
			UDAAbilitySystemComponent* ASC = NewObject<UDAAbilitySystemComponent>(Actor);
			ASC->RegisterComponent();
			ASC->InitAbilityActorInfo(Actor, Actor);
			ASC->AddAttributeSetSubobject(NewObject<UDAAttributeSet>(Actor));
			return ASC;
		}

		static float Health(const UDAAbilitySystemComponent* ASC) { return ASC->GetNumericAttribute(UDAAttributeSet::GetHealthAttribute()); }
		static float Stamina(const UDAAbilitySystemComponent* ASC) { return ASC->GetNumericAttribute(UDAAttributeSet::GetStaminaAttribute()); }
		static float Posture(const UDAAbilitySystemComponent* ASC) { return ASC->GetNumericAttribute(UDAAttributeSet::GetPostureAttribute()); }

		EDACombatHitOutcome Strike(float Damage, bool bFromFront = true, bool bHeavy = false, bool bMelee = true) const
		{
			FDACombatHit Hit;
			Hit.Damage = Damage;
			Hit.bHeavy = bHeavy;
			Hit.bMelee = bMelee;
			Hit.Origin = FVector(bFromFront ? 100.0 : -100.0, 0.0, 0.0);
			return FDACombatHits::ServerApply(*Attacker, *Defender, Hit);
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACombatHitGuardArcTest, "DA.Gameplay.Combat.Hit.GuardArc", DACombatHitTests::Flags)
bool FDACombatHitGuardArcTest::RunTest(const FString& Parameters)
{
	const FVector Me = FVector::ZeroVector;
	const FVector Facing = FVector::ForwardVector;
	auto From = [](double Degrees) { return FVector::ForwardVector.RotateAngleAxis(Degrees, FVector::UpVector) * 200.0; };

	TestTrue(TEXT("Front is covered"), FDACombatRules::IsInGuardArc(Me, Facing, From(0.0), 120.f));
	TestTrue(TEXT("55 degrees off is covered"), FDACombatRules::IsInGuardArc(Me, Facing, From(55.0), 120.f));
	TestFalse(TEXT("65 degrees off is not"), FDACombatRules::IsInGuardArc(Me, Facing, From(-65.0), 120.f));
	TestFalse(TEXT("Behind is not"), FDACombatRules::IsInGuardArc(Me, Facing, From(180.0), 120.f));
	TestTrue(TEXT("A full circle covers behind"), FDACombatRules::IsInGuardArc(Me, Facing, From(180.0), 360.f));
	TestTrue(TEXT("Height does not matter"), FDACombatRules::IsInGuardArc(Me, Facing, FVector(100.0, 0.0, 900.0), 120.f));
	TestTrue(TEXT("Same spot counts as front"), FDACombatRules::IsInGuardArc(Me, Facing, Me, 120.f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACombatHitParryRetryTest, "DA.Gameplay.Combat.Hit.ParryRetry", DACombatHitTests::Flags)
bool FDACombatHitParryRetryTest::RunTest(const FString& Parameters)
{
	FDACombatTuningSettings Tuning;
	Tuning.ParryRetrySeconds = 0.8f;
	TestTrue(TEXT("First guard may parry"), FDACombatRules::CanOpenParryWindow(5.0, -1.0e9, Tuning));
	TestFalse(TEXT("Tapping again at once only blocks"), FDACombatRules::CanOpenParryWindow(5.3, 5.0, Tuning));
	TestTrue(TEXT("After the retry time it parries again"), FDACombatRules::CanOpenParryWindow(5.9, 5.0, Tuning));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACombatHitResolveTest, "DA.Gameplay.Combat.Hit.UnguardedAndBrokenPosture", DACombatHitTests::Flags)
bool FDACombatHitResolveTest::RunTest(const FString& Parameters)
{
	const FDACombatTuningSettings Tuning;
	const FDADefenseResolution Clean = FDACombatRules::ResolveDefense(40.f, false, false, false, true, 100.f, 50.f, Tuning);
	TestEqual(TEXT("Unguarded hit deals full damage"), Clean.FinalHealthDamage, 40.f);
	TestEqual(TEXT("and part of the posture damage"), Clean.DefenderPostureDamage, Tuning.PostureDamageFromHeavy * Tuning.UnguardedPostureFraction);
	TestFalse(TEXT("without breaking full posture"), Clean.bPostureBroken);

	const FDADefenseResolution Last = FDACombatRules::ResolveDefense(40.f, false, false, false, true, 5.f, 50.f, Tuning);
	TestTrue(TEXT("Breaks the last of it"), Last.bPostureBroken);

	const FDADefenseResolution NoPosture = FDACombatRules::ResolveDefense(40.f, false, false, false, true, 0.f, 50.f, Tuning);
	TestFalse(TEXT("Nothing to break without posture"), NoPosture.bPostureBroken);

	const FDADefenseResolution Stunned = FDACombatRules::ResolveDefense(40.f, false, true, true, false, 0.f, 50.f, Tuning, true);
	TestEqual(TEXT("Critical window multiplies damage"), Stunned.FinalHealthDamage, 40.f * Tuning.PostureBrokenDamageMultiplier);
	TestFalse(TEXT("A stunned defender can't parry"), Stunned.bParried);
	TestFalse(TEXT("or break twice"), Stunned.bPostureBroken);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACombatHitGuardTest, "DA.Gameplay.Combat.Hit.GuardAgainstRealHits", DACombatHitTests::Flags)
bool FDACombatHitGuardTest::RunTest(const FString& Parameters)
{
	using DACombatHitTests::FArena;
	const FArena Arena;
	const FDACombatTuningSettings& Tuning = FDACombatTuningSettings::Get();

	Arena.Defender->AddLooseGameplayTag(DAGameplayTags::State_Blocking);
	TestTrue(TEXT("Front hit is blocked"), Arena.Strike(10.f) == EDACombatHitOutcome::Blocked);
	TestEqual(TEXT("Blocking costs stamina"), FArena::Stamina(Arena.Defender), 100.f - Tuning.BlockStaminaCostPerHit);
	TestEqual(TEXT("and posture"), FArena::Posture(Arena.Defender), 100.f - Tuning.PostureDamageFromLight);

	const float StaminaBefore = FArena::Stamina(Arena.Defender);
	TestTrue(TEXT("A hit from behind goes round the guard"), Arena.Strike(10.f, false) == EDACombatHitOutcome::Hit);
	TestEqual(TEXT("and costs no stamina"), FArena::Stamina(Arena.Defender), StaminaBefore);

	Arena.Defender->AddLooseGameplayTag(DAGameplayTags::State_Parrying);
	const float HealthBefore = FArena::Health(Arena.Defender);
	TestTrue(TEXT("Parried"), Arena.Strike(10.f) == EDACombatHitOutcome::Parried);
	TestEqual(TEXT("A parry takes no damage"), FArena::Health(Arena.Defender), HealthBefore);
	TestEqual(TEXT("The attacker loses posture"), FArena::Posture(Arena.Attacker), 100.f - Tuning.ParryAttackerPostureDamage);
	TestTrue(TEXT("An arrow can be parried"), Arena.Strike(10.f, true, false, false) == EDACombatHitOutcome::Parried);
	TestEqual(TEXT("but the archer keeps their footing"), FArena::Posture(Arena.Attacker), 100.f - Tuning.ParryAttackerPostureDamage);
	TestTrue(TEXT("No parrying what comes from behind"), FDACombatHits::Landed(Arena.Strike(10.f, false)));
	TestTrue(TEXT("and it hurts"), FArena::Health(Arena.Defender) < HealthBefore);

	Arena.Defender->AddLooseGameplayTag(DAGameplayTags::State_Invulnerable);
	TestTrue(TEXT("Dodge i-frames avoid it"), Arena.Strike(10.f, false) == EDACombatHitOutcome::Avoided);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACombatParryStaggerTest, "DA.Gameplay.Combat.Parry.Stagger", DACombatHitTests::Flags)
bool FDACombatParryStaggerTest::RunTest(const FString& Parameters)
{
	using DACombatHitTests::FArena;
	UDACombatTuningDataAsset* Tuning = NewObject<UDACombatTuningDataAsset>();
	Tuning->Settings.ParryStaggerSeconds = 1.f;
	Tuning->Settings.bParryStaggerLocksGuard = false;

	auto GetParried = [Tuning](const FArena& Arena, bool bMelee)
	{
		Arena.Defender->SetLooseGameplayTagCount(DAGameplayTags::State_Parrying, 1);
		FDACombatHit Hit;
		Hit.Damage = 10.f;
		Hit.bMelee = bMelee;
		Hit.Origin = FVector(100.0, 0.0, 0.0);
		Hit.Tuning = Tuning;
		const EDACombatHitOutcome Outcome = FDACombatHits::ServerApply(*Arena.Attacker, *Arena.Defender, Hit);
		Arena.Defender->SetLooseGameplayTagCount(DAGameplayTags::State_Parrying, 0);
		return Outcome;
	};

	{
		const FArena Arena;
		TestTrue(TEXT("Arrow parried"), GetParried(Arena, false) == EDACombatHitOutcome::Parried);
		TestFalse(TEXT("The archer does not stagger"), Arena.Attacker->HasMatchingGameplayTag(DAGameplayTags::State_Staggered));

		TestTrue(TEXT("Swing parried"), GetParried(Arena, true) == EDACombatHitOutcome::Parried);
		TestTrue(TEXT("The attacker staggers"), Arena.Attacker->HasMatchingGameplayTag(DAGameplayTags::State_Staggered));
		TestTrue(TEXT("and can't attack"), Arena.Attacker->HasMatchingGameplayTag(DAGameplayTags::State_Lockout_Attack));
		TestTrue(TEXT("or dodge"), Arena.Attacker->HasMatchingGameplayTag(DAGameplayTags::State_Lockout_Dodge));
		TestFalse(TEXT("A lockout that is switched off is not applied"), Arena.Attacker->HasMatchingGameplayTag(DAGameplayTags::State_Lockout_Guard));
		TestFalse(TEXT("The parrier is free to act"), Arena.Defender->HasMatchingGameplayTag(DAGameplayTags::State_Staggered));

		Arena.Attacker->ServerClearStagger();
		TestFalse(TEXT("Cleared"), Arena.Attacker->HasMatchingGameplayTag(DAGameplayTags::State_Staggered));
		TestFalse(TEXT("with its lockouts"), Arena.Attacker->HasMatchingGameplayTag(DAGameplayTags::State_Lockout_Attack));
	}
	{
		const FArena Arena;
		GetParried(Arena, true);
		Arena.Attacker->ServerBreakPosture(nullptr);
		TestFalse(TEXT("A posture break takes the stagger's place"), Arena.Attacker->HasMatchingGameplayTag(DAGameplayTags::State_Staggered));
	}
	{
		const FArena Arena;
		Arena.Attacker->SetParryStaggerScale(0.f);
		GetParried(Arena, true);
		TestFalse(TEXT("Some enemies shrug parries off"), Arena.Attacker->HasMatchingGameplayTag(DAGameplayTags::State_Staggered));
		TestFalse(TEXT("and leave no opening"), Arena.Attacker->IsOpenToRiposte(Arena.Defender->GetAvatarActor(), true));
		TestTrue(TEXT("but still lose posture"), FArena::Posture(Arena.Attacker) < 100.f);
	}
	{
		const FArena Arena;
		USceneComponent* Root = NewObject<USceneComponent>(Arena.Attacker->GetAvatarActor()); // A bare actor has no location without one.
		Arena.Attacker->GetAvatarActor()->SetRootComponent(Root);
		Root->RegisterComponent();
		Root->SetWorldLocation(FVector(Tuning->Settings.ParryStaggerMaxDistance + 100.f, 0.0, 0.0));
		TestTrue(TEXT("A blow from far off is parried"), GetParried(Arena, true) == EDACombatHitOutcome::Parried);
		TestFalse(TEXT("but the distant attacker keeps their feet"), Arena.Attacker->HasMatchingGameplayTag(DAGameplayTags::State_Staggered));
		TestTrue(TEXT("and only loses posture"), FArena::Posture(Arena.Attacker) < 100.f);
	}
	{
		const FArena Arena;
		Tuning->Settings.ParryStaggerSeconds = 0.f;
		GetParried(Arena, true);
		TestFalse(TEXT("0 seconds switches the stagger off"), Arena.Attacker->HasMatchingGameplayTag(DAGameplayTags::State_Staggered));
		TestTrue(TEXT("The riposte is a separate switch"), Arena.Attacker->IsOpenToRiposte(Arena.Defender->GetAvatarActor(), true));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACombatRiposteTest, "DA.Gameplay.Combat.Parry.Riposte", DACombatHitTests::Flags)
bool FDACombatRiposteTest::RunTest(const FString& Parameters)
{
	using DACombatHitTests::FArena;
	FDACombatTuningSettings Rules;
	Rules.RiposteDamageMultiplier = 2.f;
	Rules.PostureBrokenDamageMultiplier = 1.5f;
	TestEqual(TEXT("A riposte hits harder"),
		FDACombatRules::ResolveDefense(10.f, false, false, false, false, 100.f, 50.f, Rules, false, true).FinalHealthDamage, 20.f);
	TestEqual(TEXT("On a broken posture the higher bonus counts, not both"),
		FDACombatRules::ResolveDefense(10.f, false, false, false, false, 0.f, 50.f, Rules, true, true).FinalHealthDamage, 20.f);
	TestEqual(TEXT("A guard answers a riposte like any hit"),
		FDACombatRules::ResolveDefense(10.f, false, false, true, false, 100.f, 50.f, Rules, false, true).FinalHealthDamage,
		10.f * (1.f - Rules.BlockDamageMitigation));

	const FArena Arena;
	const UDAAbilitySystemComponent* Bystander = Arena.MakeFighter();
	const AActor* Parrier = Arena.Defender->GetAvatarActor();
	Arena.Defender->AddLooseGameplayTag(DAGameplayTags::State_Parrying);
	TestFalse(TEXT("No opening before the parry"), Arena.Attacker->IsOpenToRiposte(Parrier, true));
	Arena.Attacker->ServerStaggerFromParry(Rules, Arena.Defender->GetAvatarActor());
	TestTrue(TEXT("The parrier may riposte"), Arena.Attacker->IsOpenToRiposte(Parrier, true));
	TestFalse(TEXT("A bystander may not"), Arena.Attacker->IsOpenToRiposte(Bystander->GetAvatarActor(), true));
	TestTrue(TEXT("unless the rules let anyone"), Arena.Attacker->IsOpenToRiposte(Bystander->GetAvatarActor(), false));

	UDACombatTuningDataAsset* Tuning = NewObject<UDACombatTuningDataAsset>();
	Tuning->Settings = Rules;
	FDACombatHit Riposte;
	Riposte.Damage = 10.f;
	Riposte.Origin = FVector(100.0, 0.0, 0.0);
	Riposte.Tuning = Tuning;
	Riposte.bMelee = false;
	FDACombatHits::ServerApply(*Arena.Defender, *Arena.Attacker, Riposte);
	TestTrue(TEXT("An arrow does not use up the opening"), Arena.Attacker->IsOpenToRiposte(Parrier, true));
	Riposte.bMelee = true;
	TestTrue(TEXT("The riposte lands"), FDACombatHits::Landed(FDACombatHits::ServerApply(*Arena.Defender, *Arena.Attacker, Riposte)));
	TestFalse(TEXT("and closes the opening"), Arena.Attacker->IsOpenToRiposte(Parrier, true));

	Arena.Attacker->ServerStaggerFromParry(Rules, Arena.Defender->GetAvatarActor());
	Arena.World->TimeSeconds += Rules.RiposteWindowSeconds + 0.1;
	TestFalse(TEXT("The opening closes by itself"), Arena.Attacker->IsOpenToRiposte(Parrier, true));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACombatHitBreakTest, "DA.Gameplay.Combat.Hit.PostureBreaksOnce", DACombatHitTests::Flags)
bool FDACombatHitBreakTest::RunTest(const FString& Parameters)
{
	using DACombatHitTests::FArena;
	const FArena Arena;
	int32 Breaks = 0;
	Arena.Defender->GetSet<UDAAttributeSet>()->OnPostureBroken.AddLambda([&Breaks, &Arena](AActor*)
	{
		++Breaks;
		Arena.Defender->AddLooseGameplayTag(DAGameplayTags::State_PostureBroken);
	});

	Arena.Defender->ServerDamagePosture(40.f, nullptr);
	TestEqual(TEXT("Posture drops"), FArena::Posture(Arena.Defender), 60.f);
	TestEqual(TEXT("Not broken yet"), Breaks, 0);

	Arena.Defender->SetNumericAttributeBase(UDAAttributeSet::GetPostureAttribute(), 5.f);
	Arena.Defender->AddLooseGameplayTag(DAGameplayTags::State_Blocking);
	TestTrue(TEXT("Broken through the guard"), Arena.Strike(1.f) == EDACombatHitOutcome::PostureBroken);
	TestEqual(TEXT("All posture gone"), FArena::Posture(Arena.Defender), 0.f);
	TestEqual(TEXT("Broken once"), Breaks, 1);

	TestTrue(TEXT("Hits still land on the stunned"), Arena.Strike(1.f) == EDACombatHitOutcome::Hit);
	TestEqual(TEXT("without breaking again"), Breaks, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACombatShieldRulesTest, "DA.Gameplay.Combat.Block.ShieldRules", DACombatHitTests::Flags)
bool FDACombatShieldRulesTest::RunTest(const FString& Parameters)
{
	FDACombatTuningSettings Tuning;
	Tuning.ShieldWearPerHit.Axe = 8.f;
	Tuning.ShieldWearPerHit.Dagger = 0.2f;
	Tuning.ShieldWearPerHit.Bow = 0.f;
	Tuning.ShieldWearPerHit.Other = 3.f;
	Tuning.HeavyShieldWearMultiplier = 2.f;
	TestEqual(TEXT("Wear comes from the attacker's weapon"), FDACombatRules::ComputeShieldWear(EDAWeaponKind::Axe, false, Tuning), 8);
	TestEqual(TEXT("Heavy hits wear more"), FDACombatRules::ComputeShieldWear(EDAWeaponKind::Axe, true, Tuning), 16);
	TestEqual(TEXT("A little wear is at least one point"), FDACombatRules::ComputeShieldWear(EDAWeaponKind::Dagger, false, Tuning), 1);
	TestEqual(TEXT("0 is none"), FDACombatRules::ComputeShieldWear(EDAWeaponKind::Bow, true, Tuning), 0);
	TestEqual(TEXT("Enemies have no weapon class"), FDACombatRules::ComputeShieldWear(TOptional<EDAWeaponKind>(), false, Tuning), 3);
	Tuning.bShieldsWear = false;
	TestEqual(TEXT("Switched off, nothing wears"), FDACombatRules::ComputeShieldWear(EDAWeaponKind::Axe, true, Tuning), 0);

	auto Block = [&Tuning](const FDAShieldState& Shield, float Stamina = 100.f, float Posture = 100.f)
	{
		return FDACombatRules::ResolveDefense(40.f, false, false, true, false, Posture, Stamina, Tuning, false, false, Shield);
	};
	FDAShieldState Shield;
	Shield.bCarried = true;
	Shield.Durability = 10;
	Shield.WearFromHit = 4;

	const FDADefenseResolution Held = Block(Shield);
	TestEqual(TEXT("A shield absorbs its own share"), Held.FinalHealthDamage, 40.f * (1.f - Tuning.ShieldDamageMitigation));
	TestEqual(TEXT("and wears"), Held.ShieldWear, 4);
	TestFalse(TEXT("and holds"), Held.bGuardBroken || Held.bShieldBroken);

	Shield.Durability = 3;
	const FDADefenseResolution Shattered = Block(Shield);
	TestTrue(TEXT("The last durability breaks shield and guard"), Shattered.bShieldBroken && Shattered.bGuardBroken);
	TestEqual(TEXT("Wear stops at zero"), Shattered.ShieldWear, 3);
	TestEqual(TEXT("The breaking hit lands"), Shattered.FinalHealthDamage, 40.f * (1.f - Tuning.GuardBreakDamageMitigation));
	TestFalse(TEXT("Posture is a separate matter"), Shattered.bPostureBroken);

	Shield.Durability = 0;
	const FDADefenseResolution Useless = Block(Shield);
	TestEqual(TEXT("A broken shield is no better than none"), Useless.FinalHealthDamage, Block(FDAShieldState()).FinalHealthDamage);
	TestFalse(TEXT("and doesn't break again"), Useless.bGuardBroken);

	Shield.bIndestructible = true;
	const FDADefenseResolution Eternal = Block(Shield);
	TestEqual(TEXT("An indestructible shield protects"), Eternal.FinalHealthDamage, 40.f * (1.f - Tuning.ShieldDamageMitigation));
	TestEqual(TEXT("without wearing"), Eternal.ShieldWear, 0);

	TestTrue(TEXT("Spending the last stamina breaks the guard"), Block(FDAShieldState(), Tuning.BlockStaminaCostPerHit).bGuardBroken);
	const FDADefenseResolution Both = Block(FDAShieldState(), 1.f, 1.f);
	TestTrue(TEXT("Broken posture takes over from a broken guard"), Both.bPostureBroken && !Both.bGuardBroken);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACombatGuardBreakTest, "DA.Gameplay.Combat.Block.GuardBreak", DACombatHitTests::Flags)
bool FDACombatGuardBreakTest::RunTest(const FString& Parameters)
{
	using DACombatHitTests::FArena;
	{
		const FArena Arena;
		Arena.Defender->SetNumericAttributeBase(UDAAttributeSet::GetStaminaAttribute(), 1.f);
		Arena.Defender->AddLooseGameplayTag(DAGameplayTags::State_Blocking);
		const EDACombatHitOutcome Outcome = Arena.Strike(1.f);
		TestTrue(TEXT("Out of stamina: guard broken"), Outcome == EDACombatHitOutcome::GuardBroken);
		TestTrue(TEXT("It counts as a landed hit"), FDACombatHits::Landed(Outcome));
		TestTrue(TEXT("Posture is left"), FArena::Posture(Arena.Defender) > 0.f);
		TestTrue(TEXT("The defender reels"), Arena.Defender->HasMatchingGameplayTag(DAGameplayTags::State_GuardBroken));
		TestFalse(TEXT("but was not parried"), Arena.Defender->HasMatchingGameplayTag(DAGameplayTags::State_Staggered));

		Arena.Defender->ServerBreakPosture(nullptr);
		TestFalse(TEXT("A posture break takes its place"), Arena.Defender->HasMatchingGameplayTag(DAGameplayTags::State_GuardBroken));
	}
	{
		const FArena Arena;
		FDACombatTuningSettings Rules;
		Rules.bGuardBreakLocksDodge = false;
		Arena.Defender->ServerBreakGuard(Rules);
		TestTrue(TEXT("No attacking"), Arena.Defender->HasMatchingGameplayTag(DAGameplayTags::State_Lockout_Attack));
		TestTrue(TEXT("No guarding"), Arena.Defender->HasMatchingGameplayTag(DAGameplayTags::State_Lockout_Guard));
		TestFalse(TEXT("A lockout switched off is not applied"), Arena.Defender->HasMatchingGameplayTag(DAGameplayTags::State_Lockout_Dodge));

		Arena.Defender->ServerStaggerFromParry(Rules, nullptr);
		TestFalse(TEXT("One stagger at a time"), Arena.Defender->HasMatchingGameplayTag(DAGameplayTags::State_GuardBroken));
		Arena.Defender->ServerClearStagger();
		TestFalse(TEXT("Cleared with its lockouts"), Arena.Defender->HasMatchingGameplayTag(DAGameplayTags::State_Lockout_Guard));

		Rules.GuardBreakStaggerSeconds = 0.f;
		Arena.Defender->ServerBreakGuard(Rules);
		TestFalse(TEXT("0 seconds: the guard only drops"), Arena.Defender->HasMatchingGameplayTag(DAGameplayTags::State_GuardBroken));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACombatGuardDrainTest, "DA.Gameplay.Combat.Block.HoldingDrainsStamina", DACombatHitTests::Flags)
bool FDACombatGuardDrainTest::RunTest(const FString& Parameters)
{
	using DACombatHitTests::FArena;
	const FArena Arena;
	const float Rate = FDACombatTuningSettings::Get().GuardStaminaDrainPerSecond;
	Arena.Defender->StepGuardDrain(1.f);
	TestEqual(TEXT("Guard down: free"), FArena::Stamina(Arena.Defender), 100.f);

	Arena.Defender->AddLooseGameplayTag(DAGameplayTags::State_Blocking);
	Arena.Defender->StepGuardDrain(1.f);
	TestEqual(TEXT("Guard up: a second's worth"), FArena::Stamina(Arena.Defender), 100.f - Rate);
	TestFalse(TEXT("The guard holds"), Arena.Defender->HasMatchingGameplayTag(DAGameplayTags::State_GuardBroken));

	Arena.Defender->StepGuardDrain(1000.f);
	TestEqual(TEXT("Never below zero"), FArena::Stamina(Arena.Defender), 0.f);
	TestEqual(TEXT("Held to exhaustion, it breaks if the settings say so"),
		Arena.Defender->HasMatchingGameplayTag(DAGameplayTags::State_GuardBroken), FDACombatTuningSettings::Get().bHoldingToExhaustionBreaksGuard);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACombatShieldPresetsTest, "DA.Gameplay.Combat.Block.ShieldItems", DACombatHitTests::Flags)
bool FDACombatShieldPresetsTest::RunTest(const FString& Parameters)
{
	UPackage* Outer = CreatePackage(*FString::Printf(TEXT("/Temp/DAShieldTest_%s"), *FGuid::NewGuid().ToString(EGuidFormats::Digits)));
	Outer->SetFlags(RF_Transient);
	const UDAItemDefinition* Wood = DAItemPresets::CreateItem(TEXT("Item_WoodShield"), Outer);
	const UDAItemDefinition* Iron = DAItemPresets::CreateItem(TEXT("Item_IronShield"), Outer);
	if (TestNotNull(TEXT("Wooden shield"), Wood) && TestNotNull(TEXT("Iron shield"), Iron))
	{
		TestTrue(TEXT("Both are tagged as shields"),
			Wood->ItemTags.HasTag(DAItemTags::Item_Gear_Shield) && Iron->ItemTags.HasTag(DAItemTags::Item_Gear_Shield));
		TestTrue(TEXT("Both go in the off hand"),
			Wood->EquipSlot == DAEquipmentTags::Equip_Slot_OffHand && Iron->EquipSlot == DAEquipmentTags::Equip_Slot_OffHand);
		TestTrue(TEXT("Iron lasts longer"), Iron->MaxDurability > Wood->MaxDurability);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACombatHitReviveTest, "DA.Gameplay.Combat.Hit.CanFallAgainAfterRevive", DACombatHitTests::Flags)
bool FDACombatHitReviveTest::RunTest(const FString& Parameters)
{
	using DACombatHitTests::FArena;
	const FArena Arena;
	int32 Falls = 0;
	Arena.Defender->GetSet<UDAAttributeSet>()->OnOutOfHealth.AddLambda([&Falls](AActor*, float) { ++Falls; });

	Arena.Strike(100000.f);
	TestEqual(TEXT("Falls"), Falls, 1);
	Arena.Defender->SetNumericAttributeBase(UDAAttributeSet::GetHealthAttribute(), 35.f); // As ServerRevive does.
	Arena.Strike(100000.f);
	TestEqual(TEXT("One killing blow after a revive is enough"), Falls, 2);

	Arena.Defender->AddLooseGameplayTag(DAGameplayTags::State_Downed);
	TestTrue(TEXT("Hits pass over the downed"), Arena.Strike(10.f) == EDACombatHitOutcome::NoTarget);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACombatExecuteTest, "DA.Gameplay.Combat.Execute", DACombatHitTests::Flags)
bool FDACombatExecuteTest::RunTest(const FString& Parameters)
{
	DACombatHitTests::FArena Arena;
	UDACombatTuningDataAsset* Tuning = NewObject<UDACombatTuningDataAsset>();
	int32 Executions = 0;
	AActor* Executor = nullptr;
	Arena.Defender->OnExecuted.AddLambda([&Executions, &Executor](AActor* By) { ++Executions; Executor = By; });

	FDACombatHit Finisher;
	Finisher.Damage = 10.f;
	Finisher.bHeavy = true;
	Finisher.bCanExecute = true;
	Finisher.Tuning = Tuning;
	Finisher.Origin = FVector(100.0, 0.0, 0.0);
	TestTrue(TEXT("Someone standing just takes the hit"),
		FDACombatHits::ServerApply(*Arena.Attacker, *Arena.Defender, Finisher) != EDACombatHitOutcome::Executed);

	Arena.Defender->AddLooseGameplayTag(DAGameplayTags::State_Downed);
	TestTrue(TEXT("An enemy's heavy attack passes over the downed"),
		Arena.Strike(10.f, true, /*bHeavy*/ true) == EDACombatHitOutcome::NoTarget);

	Tuning->Settings.bHeavyAttackExecutes = false;
	TestTrue(TEXT("Switched off, nobody is executed"),
		FDACombatHits::ServerApply(*Arena.Attacker, *Arena.Defender, Finisher) == EDACombatHitOutcome::NoTarget);
	TestEqual(TEXT("No executions so far"), Executions, 0);

	Tuning->Settings.bHeavyAttackExecutes = true;
	const EDACombatHitOutcome Outcome = FDACombatHits::ServerApply(*Arena.Attacker, *Arena.Defender, Finisher);
	TestTrue(TEXT("A finisher executes the downed"), Outcome == EDACombatHitOutcome::Executed);
	TestEqual(TEXT("once"), Executions, 1);
	TestTrue(TEXT("and the killer is named"), Executor == Arena.Attacker->GetAvatarActor());
	TestFalse(TEXT("It trains no skill"), FDACombatHits::Landed(Outcome));

	Arena.Defender->AddLooseGameplayTag(DAGameplayTags::State_Dead);
	TestTrue(TEXT("The dead can't be executed again"),
		FDACombatHits::ServerApply(*Arena.Attacker, *Arena.Defender, Finisher) == EDACombatHitOutcome::NoTarget);
	return true;
}

namespace DACombatHitTests
{
	/** Whether an ability's protected tag container (ActivationBlockedTags, CancelAbilitiesWithTag) holds Tag, read by reflection. */
	bool AbilityListsTag(const UGameplayAbility* Ability, FName Container, const FGameplayTag& Tag)
	{
		const FStructProperty* Property = FindFProperty<FStructProperty>(UGameplayAbility::StaticClass(), Container);
		const FGameplayTagContainer* Tags = Property ? Property->ContainerPtrToValuePtr<FGameplayTagContainer>(Ability) : nullptr;
		return Tags && Tags->HasTagExact(Tag);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACombatHitCommitTest, "DA.Gameplay.Combat.Hit.StunnedCantAct", DACombatHitTests::Flags)
bool FDACombatHitCommitTest::RunTest(const FString& Parameters)
{
	using DACombatHitTests::AbilityListsTag;
	const FName Blocked(TEXT("ActivationBlockedTags"));
	const FName Cancels(TEXT("CancelAbilitiesWithTag"));
	const UGameplayAbility* All[] = { GetDefault<UDAGA_MeleeAttack>(), GetDefault<UDAGA_HeavyAttack>(), GetDefault<UDAGA_Block>(), GetDefault<UDAGA_Dodge>() };
	for (const UGameplayAbility* Ability : All)
	{
		TestTrue(*(Ability->GetName() + TEXT(" refused while stunned")), AbilityListsTag(Ability, Blocked, DAGameplayTags::State_PostureBroken));
		TestTrue(*(Ability->GetName() + TEXT(" refused while downed")), AbilityListsTag(Ability, Blocked, DAGameplayTags::State_Downed));
	}
	TestTrue(TEXT("The lockouts hold back swings"), AbilityListsTag(GetDefault<UDAGA_MeleeAttack>(), Blocked, DAGameplayTags::State_Lockout_Attack));
	TestTrue(TEXT("and heavy swings"), AbilityListsTag(GetDefault<UDAGA_HeavyAttack>(), Blocked, DAGameplayTags::State_Lockout_Attack));
	TestTrue(TEXT("and the guard"), AbilityListsTag(GetDefault<UDAGA_Block>(), Blocked, DAGameplayTags::State_Lockout_Guard));
	TestTrue(TEXT("and dodges"), AbilityListsTag(GetDefault<UDAGA_Dodge>(), Blocked, DAGameplayTags::State_Lockout_Dodge));
	TestTrue(TEXT("and bandages"), AbilityListsTag(GetDefault<UDAGA_Heal>(), Blocked, DAGameplayTags::State_Lockout_Heal));
	TestTrue(TEXT("No guard mid-swing"), AbilityListsTag(GetDefault<UDAGA_Block>(), Blocked, DAGameplayTags::State_Attacking));
	TestTrue(TEXT("Swinging drops the guard"), AbilityListsTag(GetDefault<UDAGA_MeleeAttack>(), Cancels, DAGameplayTags::Ability_Block));
	TestTrue(TEXT("Dodging drops the guard"), AbilityListsTag(GetDefault<UDAGA_Dodge>(), Cancels, DAGameplayTags::Ability_Block));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS

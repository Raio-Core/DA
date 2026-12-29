// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// What a hit looks, sounds and feels like: which effects, shake, hit stop and number each hit gets, and that
// FDACombatHits::ServerApply reports the damage that really got through.
// Run: Window > Test Automation, filter "DA.Gameplay.Combat.Feedback".

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Combat/DACombatFeedback.h"
#include "Combat/DACombatHit.h"
#include "Combat/DAHitCameraShake.h"
#include "DAAbilitySystemComponent.h"
#include "DAAttributeSet.h"
#include "DAGameplayTags.h"
#include "Engine/DataTable.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

namespace DACombatFeedbackTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	FDAHitFeedback MakeHit(EDAHitFeedbackKind Kind, EDAWeaponKind Weapon = EDAWeaponKind::Sword, bool bHeavy = false)
	{
		FDAHitFeedback Hit;
		Hit.Kind = Kind;
		Hit.bHasWeapon = true;
		Hit.Weapon = Weapon;
		Hit.bHeavy = bHeavy;
		Hit.bMetal = FDACombatFeedbackSettings().GetWeapon(Weapon).bMetal;
		return Hit;
	}

	bool Plays(const FDAHitFeedback& Hit, const FDACombatFeedbackSettings& Settings, std::initializer_list<EDAFeedbackEffect> Expected)
	{
		const FDACombatFeedbackRules::FEffectList Got = FDACombatFeedbackRules::SelectEffects(Hit, Settings);
		if (Got.Num() != static_cast<int32>(Expected.size()))
		{
			return false;
		}
		for (const EDAFeedbackEffect Effect : Expected)
		{
			if (!Got.Contains(Effect))
			{
				return false;
			}
		}
		return true;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACombatFeedbackEffectsTest, "DA.Gameplay.Combat.Feedback.Effects", DACombatFeedbackTests::Flags)
bool FDACombatFeedbackEffectsTest::RunTest(const FString& Parameters)
{
	using namespace DACombatFeedbackTests;
	using E = EDAFeedbackEffect;
	using K = EDAHitFeedbackKind;
	FDACombatFeedbackSettings Settings;
	TestFalse(TEXT("DarkAge Audio plays the blows, so these stay quiet"), Settings.bImpactSounds);
	TestFalse(TEXT("But their sounds are still there to switch on"), Settings.GuardClang.Sound.IsNull());

	FDAHitFeedback Hit = MakeHit(K::Hit);
	TestTrue(TEXT("Flesh bleeds"), Plays(Hit, Settings, { E::Blood }));
	Hit.bMetalArmour = true;
	TestTrue(TEXT("Steel on mail sparks as well"), Plays(Hit, Settings, { E::Blood, E::HitSparks }));
	Hit.Surface = EDABodySurface::Hide;
	TestTrue(TEXT("A bear's thick coat doesn't spark"), Plays(Hit, Settings, { E::Blood }));
	Settings.bBlood = false;
	TestTrue(TEXT("Blood can be switched off"), Plays(Hit, Settings, {}));
	Settings.bBlood = true;

	Hit = MakeHit(K::Hit, EDAWeaponKind::Staff);
	Hit.bMetalArmour = true;
	TestTrue(TEXT("Wood on mail doesn't spark"), Plays(Hit, Settings, { E::Blood }));
	Hit.Surface = EDABodySurface::Bone;
	TestTrue(TEXT("Bones chip"), Plays(Hit, Settings, { E::BoneChips }));
	Hit.Surface = EDABodySurface::Wood;
	TestTrue(TEXT("Roots splinter"), Plays(Hit, Settings, { E::WoodChips }));

	TestTrue(TEXT("Steel rings on a guard, and nobody bleeds"), Plays(MakeHit(K::Blocked), Settings, { E::GuardClang }));
	TestTrue(TEXT("A fist thuds on it"), Plays(MakeHit(K::Blocked, EDAWeaponKind::Unarmed), Settings, { E::GuardThud }));
	TestTrue(TEXT("A parry rings"), Plays(MakeHit(K::Parried), Settings, { E::ParryClang }));
	TestTrue(TEXT("A broken guard rings and bleeds"), Plays(MakeHit(K::GuardBroken), Settings, { E::GuardClang, E::Blood }));
	TestTrue(TEXT("The ground gives dust"), Plays(MakeHit(K::Ground), Settings, { E::GroundDust }));

	const float Light = FDACombatFeedbackRules::EffectScale(E::Blood, MakeHit(K::Hit), Settings);
	TestTrue(TEXT("Heavy attacks look bigger"), FDACombatFeedbackRules::EffectScale(E::Blood, MakeHit(K::Hit, EDAWeaponKind::Sword, true), Settings) > Light);
	Settings.EffectIntensity = 0.f;
	TestEqual(TEXT("No intensity, no effects"), FDACombatFeedbackRules::EffectScale(E::Blood, MakeHit(K::Hit), Settings), 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACombatFeedbackShakeTest, "DA.Gameplay.Combat.Feedback.Shake", DACombatFeedbackTests::Flags)
bool FDACombatFeedbackShakeTest::RunTest(const FString& Parameters)
{
	using namespace DACombatFeedbackTests;
	using Rules = FDACombatFeedbackRules;
	using K = EDAHitFeedbackKind;
	FDACombatFeedbackSettings Settings;

	TestTrue(TEXT("A dagger is light"), Rules::SelectShake(MakeHit(K::Hit, EDAWeaponKind::Dagger), Settings) == EDAShakeTier::Light);
	TestTrue(TEXT("A heavy axe is heavy"), Rules::SelectShake(MakeHit(K::Hit, EDAWeaponKind::Axe, true), Settings) == EDAShakeTier::Heavy);
	Settings.Dagger.LightShake = EDAShakeTier::None;
	TestTrue(TEXT("Each weapon's tier can be set"), Rules::SelectShake(MakeHit(K::Hit, EDAWeaponKind::Dagger), Settings) == EDAShakeTier::None);
	TestTrue(TEXT("but a broken guard still shakes"), Rules::SelectShake(MakeHit(K::GuardBroken, EDAWeaponKind::Dagger), Settings) == Settings.BreakShake);
	FDAHitFeedback Arrow = MakeHit(K::Ground, EDAWeaponKind::Bow, true);
	Arrow.bMelee = false;
	TestTrue(TEXT("An arrow in the dirt shakes nothing"), Rules::SelectShake(Arrow, Settings) == EDAShakeTier::None);
	TestNull(TEXT("No tier, no shake"), Settings.GetShake(EDAShakeTier::None));

	const FDAHitFeedback Hit = MakeHit(K::Hit);
	const float Target = Rules::ShakeScale(Hit, true, false, 0.f, Settings);
	TestTrue(TEXT("The one struck feels it most"), Target > Rules::ShakeScale(Hit, false, true, 0.f, Settings));
	TestTrue(TEXT("A blocked blow is softer"), Target > Rules::ShakeScale(MakeHit(K::Blocked), true, false, 0.f, Settings));
	TestTrue(TEXT("Bystanders feel a little"), Rules::ShakeScale(Hit, false, false, 10.f, Settings) > 0.f);
	TestEqual(TEXT("and nothing from afar"), Rules::ShakeScale(Hit, false, false, Settings.BystanderShakeRadius + 1.f, Settings), 0.f);
	Settings.ShakeIntensity = 0.f;
	TestEqual(TEXT("Shake can be switched off"), Rules::ShakeScale(Hit, true, false, 0.f, Settings), 0.f);

	for (const EDAShakeTier Which : { EDAShakeTier::Light, EDAShakeTier::Medium, EDAShakeTier::Heavy })
	{
		const FDAShakeTierSettings& Tier = *Settings.GetShake(Which);
		for (float Time = 0.f; Time < Tier.Duration; Time += 0.01f)
		{
			if (Rules::ShakeOffset(Time, Tier).GetAbsMax() > 1.0)
			{
				AddError(FString::Printf(TEXT("%s shake leaves its limits at %.2f s"), *UEnum::GetValueAsString(Which), Time));
			}
		}
		TestTrue(TEXT("and ends"), Rules::ShakeOffset(Tier.Duration, Tier).IsZero());
		const TSubclassOf<UCameraShakeBase> Class = UDAHitCameraShake::ClassFor(Which);
		if (TestNotNull(TEXT("Each weight has its shake"), Class.Get()))
		{
			TestTrue(TEXT("which reads that weight's values"), CastChecked<UDAHitCameraShake>(Class->GetDefaultObject())->GetTier() == Which);
		}
	}
	TestNull(TEXT("No weight has none"), UDAHitCameraShake::ClassFor(EDAShakeTier::None).Get());

	FDAShakeTierSettings Curved(0.4f, 1.f, 1.f, 15.f);
	TestTrue(TEXT("Without a curve a shake starts at full strength"), FMath::IsNearlyEqual(Rules::ShakeStrength(0.f, Curved), 1.f));
	Curved.StrengthOverTime.GetRichCurve()->AddKey(0.f, 0.f);
	Curved.StrengthOverTime.GetRichCurve()->AddKey(1.f, 0.5f);
	TestEqual(TEXT("With one it follows the curve"), Rules::ShakeStrength(0.2f, Curved), 0.25f, 0.001f);
	Curved.Duration = 0.f;
	TestTrue(TEXT("A shake of no length is no shake"), Rules::ShakeOffset(0.f, Curved).IsZero());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACombatFeedbackHitStopTest, "DA.Gameplay.Combat.Feedback.HitStop", DACombatFeedbackTests::Flags)
bool FDACombatFeedbackHitStopTest::RunTest(const FString& Parameters)
{
	using namespace DACombatFeedbackTests;
	using Rules = FDACombatFeedbackRules;
	using K = EDAHitFeedbackKind;
	FDACombatFeedbackSettings Settings;

	for (const EDAWeaponKind Kind : { EDAWeaponKind::Unarmed, EDAWeaponKind::Dagger, EDAWeaponKind::Sword, EDAWeaponKind::Axe,
		EDAWeaponKind::Spear, EDAWeaponKind::Bow, EDAWeaponKind::Staff })
	{
		const float Light = Rules::HitStopSeconds(MakeHit(K::Hit, Kind), Settings);
		const float Heavy = Rules::HitStopSeconds(MakeHit(K::Hit, Kind, true), Settings);
		TestTrue(*FString::Printf(TEXT("%s stops for 60 to 120 ms"), *UEnum::GetValueAsString(Kind)),
			Light >= 0.059f && Heavy >= Light && Heavy <= 0.121f);
	}

	FDAHitFeedback Blow = MakeHit(K::Hit, EDAWeaponKind::Axe, true);
	Blow.HealthPercent = 100;
	TestEqual(TEXT("The heaviest blow stops longest"), Rules::HitStopSeconds(Blow, Settings), Settings.HeaviestHitStop, 0.0001f);
	const float Full = Rules::HitStopSeconds(Blow, Settings);
	Blow.HealthPercent = 5;
	TestTrue(TEXT("The same blow doing less damage stops shorter"), Rules::HitStopSeconds(Blow, Settings) < Full);
	Blow.bCritical = true;
	TestEqual(TEXT("A critical stops for its own time"), Rules::HitStopSeconds(Blow, Settings), Settings.CriticalHitStop, 0.0001f);
	Blow.Kind = K::Blocked;
	TestTrue(TEXT("unless it was blocked"), Rules::HitStopSeconds(Blow, Settings) < Settings.CriticalHitStop);
	Settings.Axe.bHitStop = false;
	TestEqual(TEXT("A weapon can be left out"), Rules::HitStopSeconds(Blow, Settings), 0.f);
	FDAHitFeedback Arrow = MakeHit(K::Hit, EDAWeaponKind::Bow);
	Arrow.bMelee = false;
	TestEqual(TEXT("Arrows don't freeze the archer"), Rules::HitStopSeconds(Arrow, Settings), 0.f);
	TestEqual(TEXT("Nor does hitting the ground"), Rules::HitStopSeconds(MakeHit(K::Ground), Settings), 0.f);
	Settings.HitStopScale = 100.f;
	TestEqual(TEXT("It is capped"), Rules::HitStopSeconds(MakeHit(K::Hit), Settings), Settings.MaxHitStop);
	Settings.bHitStop = false;
	TestEqual(TEXT("and can be switched off"), Rules::HitStopSeconds(MakeHit(K::Hit), Settings), 0.f);

	TestEqual(TEXT("A second blow adds to the first"), Rules::ExtendHitStop(10.0, 10.05, 10.04, 0.05f, 0.12f), 10.09, 0.0001);
	TestEqual(TEXT("A shorter one doesn't cut it short"), Rules::ExtendHitStop(10.0, 10.08, 10.01, 0.04f, 0.12f), 10.08, 0.0001);
	TestEqual(TEXT("A crowd can't hold anyone still"), Rules::ExtendHitStop(10.0, 10.11, 10.1, 0.08f, 0.12f), 10.12, 0.0001);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACombatFeedbackNumbersTest, "DA.Gameplay.Combat.Feedback.DamageNumbers", DACombatFeedbackTests::Flags)
bool FDACombatFeedbackNumbersTest::RunTest(const FString& Parameters)
{
	using namespace DACombatFeedbackTests;
	using Rules = FDACombatFeedbackRules;
	FDACombatFeedbackSettings Settings;
	Settings.DamageNumberTable.Reset(); // The built-in styles first, whatever table is on this machine.

	FDAHitFeedback Hit = MakeHit(EDAHitFeedbackKind::Hit);
	Hit.bHasDamageType = true;
	Hit.DamageType = EDADamageType::Arcane;
	TestTrue(TEXT("Each damage type has its colour"), Rules::NumberStyle(Hit, false, Settings).Colour == Settings.ArcaneNumber.Colour);
	TestTrue(TEXT("Damage taken has its own"), Rules::NumberStyle(Hit, true, Settings).Colour == Settings.TakenColour);
	Settings.bRecolourDamageTaken = false;
	TestTrue(TEXT("unless that is off"), Rules::NumberStyle(Hit, true, Settings).Colour == Settings.ArcaneNumber.Colour);
	Hit.bCritical = true;
	TestTrue(TEXT("A critical keeps its type's colour"), Rules::NumberStyle(Hit, false, Settings).Colour == Settings.ArcaneNumber.Colour);
	Settings.bRecolourCriticals = true;
	TestTrue(TEXT("unless criticals have their own"), Rules::NumberStyle(Hit, false, Settings).Colour == Settings.CriticalColour);
	Hit.CriticalMultiplier = 1.5f;
	const float Small = Rules::NumberStyle(Hit, false, Settings).SizeScale;
	TestTrue(TEXT("It is bigger"), Small > Settings.ArcaneNumber.SizeScale);
	Hit.CriticalMultiplier = 2.f;
	TestTrue(TEXT("and grows with the multiplier"), Rules::NumberStyle(Hit, false, Settings).SizeScale > Small);
	TestEqual(TEXT("up to a limit"), Rules::CriticalSize(100.f, Settings), Settings.MaxCriticalSizeScale);
	TestEqual(TEXT("and never below the least"), Rules::CriticalSize(1.f, Settings), Settings.MinCriticalSizeScale);
	Hit.bHasDamageType = false;
	Hit.bCritical = false;
	TestTrue(TEXT("Untyped hits have a style too"), Rules::NumberStyle(Hit, false, Settings).Colour == Settings.OtherNumber.Colour);

	UDataTable* Table = NewObject<UDataTable>();
	Table->RowStruct = FDADamageNumberRow::StaticStruct();
	FDADamageNumberRow Row;
	Row.Colour = FLinearColor::Green;
	Table->AddRow(TEXT("Slash"), Row);
	Settings.DamageNumberTable = Table;
	Hit.bHasDamageType = true;
	Hit.DamageType = EDADamageType::Slash;
	TestTrue(TEXT("The table's row wins"), Rules::NumberStyle(Hit, false, Settings).Colour == FLinearColor::Green);
	Hit.DamageType = EDADamageType::Pierce;
	TestTrue(TEXT("A type without a row keeps its style"), Rules::NumberStyle(Hit, false, Settings).Colour == Settings.PierceNumber.Colour);

	TestTrue(TEXT("Numbers are on by default"), Settings.bDamageNumbers);
	TestTrue(TEXT("The attacker sees it"), Rules::SeesNumber(false, true, Settings));
	TestTrue(TEXT("The one struck sees it"), Rules::SeesNumber(true, false, Settings));
	TestFalse(TEXT("A bystander doesn't"), Rules::SeesNumber(false, false, Settings));
	Settings.NumberAudience = EDADamageNumberAudience::Everyone;
	TestTrue(TEXT("unless everyone may"), Rules::SeesNumber(false, false, Settings));
	Settings.bDamageNumbers = false;
	TestFalse(TEXT("Off means nobody"), Rules::SeesNumber(false, true, Settings));

	TestEqual(TEXT("Rising numbers end at full height"), Rules::NumberOffset(EDADamageNumberMotion::Rise, 1.f, 1.f).Y, 1.0, 0.001);
	TestEqual(TEXT("Arcs reach it on the way"), Rules::NumberOffset(EDADamageNumberMotion::Arc, 0.35f, 1.f).Y, 1.0, 0.001);
	TestEqual(TEXT("and come back down"), Rules::NumberOffset(EDADamageNumberMotion::Arc, 1.f, 1.f).Y, 0.0, 0.001);
	TestTrue(TEXT("to the side asked for"), Rules::NumberOffset(EDADamageNumberMotion::Arc, 1.f, -1.f).X < 0.0);
	TestEqual(TEXT("Numbers fade out"), Rules::NumberOpacity(1.f), 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACombatFeedbackImpactTest, "DA.Gameplay.Combat.Feedback.ImpactPoint", DACombatFeedbackTests::Flags)
bool FDACombatFeedbackImpactTest::RunTest(const FString& Parameters)
{
	using Rules = FDACombatFeedbackRules;
	const FVector Target(1000.0, 0.0, 0.0);
	const FVector Origin(800.0, 0.0, 50.0);
	FHitResult Traced;
	Traced.ImpactPoint = FVector(965.0, 5.0, 20.0);

	TestTrue(TEXT("A traced point is used"), Rules::ImpactPoint(Target, 35.f, Origin, false, &Traced).Equals(FVector(965.0, 5.0, 20.0)));
	const FVector Guess = Rules::ImpactPoint(Target, 35.f, Origin, false, nullptr);
	TestEqual(TEXT("Otherwise the near side of the body"), Guess.X, 965.0, 0.01);
	TestTrue(TEXT("A guard is met in front of it"), Rules::ImpactPoint(Target, 35.f, Origin, true, &Traced).X < Guess.X);
	Traced.bStartPenetrating = true;
	TestTrue(TEXT("A sweep that began inside the body has no point"), Rules::ImpactPoint(Target, 35.f, Origin, false, &Traced).Equals(Guess));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACombatFeedbackServerTest, "DA.Gameplay.Combat.Feedback.ServerReportsHits", DACombatFeedbackTests::Flags)
bool FDACombatFeedbackServerTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	auto MakeFighter = [World]()
	{
		AActor* Actor = World->SpawnActor<AActor>();
		UDAAbilitySystemComponent* ASC = NewObject<UDAAbilitySystemComponent>(Actor);
		ASC->RegisterComponent();
		ASC->InitAbilityActorInfo(Actor, Actor);
		ASC->AddAttributeSetSubobject(NewObject<UDAAttributeSet>(Actor));
		return ASC;
	};
	UDAAbilitySystemComponent* Attacker = MakeFighter();
	UDAAbilitySystemComponent* Defender = MakeFighter();
	const FGameplayAttribute Health = UDAAttributeSet::GetHealthAttribute();

	TArray<FDAHitFeedback> Sent;
	const FDelegateHandle Listener = FDACombatFeedback::OnServerFeedback.AddLambda([World, &Sent](const UWorld* From, const FDAHitFeedback& Hit)
	{
		if (From == World)
		{
			Sent.Add(Hit);
		}
	});

	FDACombatHit Hit;
	Hit.Damage = 20.f;
	Hit.WeaponKind = EDAWeaponKind::Sword;
	Hit.DamageType = EDADamageType::Slash;
	Hit.Origin = FVector(100.0, 0.0, 0.0);

	const float Before = Defender->GetNumericAttribute(Health);
	FDACombatHits::ServerApply(*Attacker, *Defender, Hit);
	if (TestEqual(TEXT("One hit, one report"), Sent.Num(), 1))
	{
		const float Lost = Before - Defender->GetNumericAttribute(Health);
		TestTrue(TEXT("It names both fighters"), Sent[0].Attacker.Get() == Attacker->GetAvatarActor() && Sent[0].Target.Get() == Defender->GetAvatarActor());
		TestTrue(TEXT("and the weapon"), Sent[0].bHasWeapon && Sent[0].Weapon == EDAWeaponKind::Sword && Sent[0].bMetal);
		TestTrue(TEXT("The number is the damage that got through"), Sent[0].Damage > 0 && FMath::Abs(Sent[0].Damage - Lost) <= 1.f);
		TestTrue(TEXT("and its share of full health goes with it"), Sent[0].HealthPercent > 0);
		TestTrue(TEXT("Only a critical has a multiplier"), Sent[0].bCritical ? Sent[0].CriticalMultiplier >= 1.f : Sent[0].CriticalMultiplier == 1.f);
	}

	Sent.Reset();
	Hit.WeaponKind.Reset();
	Attacker->SetBodySurface(EDABodySurface::Hide);
	Defender->AddLooseGameplayTag(DAGameplayTags::State_Parrying);
	FDACombatHits::ServerApply(*Attacker, *Defender, Hit);
	if (TestEqual(TEXT("A parry is reported"), Sent.Num(), 1))
	{
		TestTrue(TEXT("as one"), Sent[0].Kind == EDAHitFeedbackKind::Parried);
		TestEqual(TEXT("with no damage"), Sent[0].Damage, 0);
		TestFalse(TEXT("and teeth don't ring"), Sent[0].bMetal);
	}
	Defender->RemoveLooseGameplayTag(DAGameplayTags::State_Parrying);

	Sent.Reset();
	Defender->AddLooseGameplayTag(DAGameplayTags::State_Invulnerable);
	FDACombatHits::ServerApply(*Attacker, *Defender, Hit);
	TestEqual(TEXT("A dodged blow is silent"), Sent.Num(), 0);

	FDACombatFeedback::OnServerFeedback.Remove(Listener);
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS

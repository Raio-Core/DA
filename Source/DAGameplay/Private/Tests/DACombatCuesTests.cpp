// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// What players nearby are told about a blow, so they can hear it.
// Run: Window > Test Automation, filter "DA.Gameplay.Combat.Cues".

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Combat/DACombatCues.h"
#include "Combat/DACombatHit.h"
#include "DAAbilitySystemComponent.h"
#include "DAAttributeSet.h"
#include "DAGameplayTags.h"
#include "Engine/Engine.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

namespace DACombatCuesTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	/** A throwaway world with two fighters, and an ear for every cue in it. */
	struct FArena
	{
		UWorld* World = nullptr;
		UDAAbilitySystemComponent* Attacker = nullptr;
		UDAAbilitySystemComponent* Defender = nullptr;
		TArray<FDACombatCue> Heard;
		FDelegateHandle Handle;

		FArena()
		{
			World = UWorld::CreateWorld(EWorldType::Game, false);
			GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
			Attacker = MakeFighter();
			Defender = MakeFighter();
			Handle = UDACombatCueComponent::OnCueNative.AddLambda([this](AActor& Actor, const FDACombatCue& Cue)
			{
				if (Actor.GetWorld() == World)
				{
					Heard.Add(Cue);
				}
			});
		}

		~FArena()
		{
			UDACombatCueComponent::OnCueNative.Remove(Handle);
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
		}

		UDAAbilitySystemComponent* MakeFighter() const
		{
			AActor* Actor = World->SpawnActor<AActor>();
			NewObject<UDACombatCueComponent>(Actor)->RegisterComponent();
			UDAAbilitySystemComponent* ASC = NewObject<UDAAbilitySystemComponent>(Actor);
			ASC->RegisterComponent();
			ASC->InitAbilityActorInfo(Actor, Actor);
			ASC->AddAttributeSetSubobject(NewObject<UDAAttributeSet>(Actor));
			return ASC;
		}

		void Strike(bool bHeavy = false)
		{
			FDACombatHit Hit;
			Hit.Damage = 5.f;
			Hit.bHeavy = bHeavy;
			Hit.Origin = FVector(100.0, 0.0, 0.0);
			Heard.Reset();
			FDACombatHits::ServerApply(*Attacker, *Defender, Hit);
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACombatCueRulesTest, "DA.Gameplay.Combat.Cues.Materials", DACombatCuesTests::Flags)

bool FDACombatCueRulesTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("Plate rings"), FDACombatCueRules::ForBody(EDAArmourClass::Plate) == EDAImpactMaterial::Metal);
	TestTrue(TEXT("Mail rings"), FDACombatCueRules::ForBody(EDAArmourClass::Mail) == EDAImpactMaterial::Metal);
	TestTrue(TEXT("Leather doesn't"), FDACombatCueRules::ForBody(EDAArmourClass::Leather) == EDAImpactMaterial::Flesh);
	TestTrue(TEXT("A sword guard is metal"), FDACombatCueRules::ForGuard(EDAArmourClass::None, EDAWeaponKind::Sword) == EDAImpactMaterial::Metal);
	TestTrue(TEXT("A spear shaft is wood"), FDACombatCueRules::ForGuard(EDAArmourClass::None, EDAWeaponKind::Spear) == EDAImpactMaterial::Wood);
	TestTrue(TEXT("A wooden shield comes before the sword"), FDACombatCueRules::ForGuard(EDAArmourClass::Cloth, EDAWeaponKind::Sword) == EDAImpactMaterial::Wood);
	TestTrue(TEXT("An iron shield is metal"), FDACombatCueRules::ForGuard(EDAArmourClass::Mail, EDAWeaponKind::Spear) == EDAImpactMaterial::Metal);
	TestFalse(TEXT("A dodged blow makes no impact"), FDACombatCueRules::IsHeard(EDACombatHitOutcome::Avoided));
	TestFalse(TEXT("Nor does one at nobody"), FDACombatCueRules::IsHeard(EDACombatHitOutcome::NoTarget));
	TestTrue(TEXT("A parry is heard"), FDACombatCueRules::IsHeard(EDACombatHitOutcome::Parried));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACombatCueHitTest, "DA.Gameplay.Combat.Cues.Hits", DACombatCuesTests::Flags)

bool FDACombatCueHitTest::RunTest(const FString& Parameters)
{
	DACombatCuesTests::FArena Arena;

	Arena.Strike(true);
	if (TestEqual(TEXT("One blow, one cue"), Arena.Heard.Num(), 1))
	{
		TestTrue(TEXT("It is a heavy impact on a body"), Arena.Heard[0].Kind == EDACombatCueKind::Impact
			&& Arena.Heard[0].bHeavy && !Arena.Heard[0].bGuarded && Arena.Heard[0].Material == EDAImpactMaterial::Flesh);
	}

	Arena.Defender->GetAvatarActor()->FindComponentByClass<UDACombatCueComponent>()->SetBodyMaterial(EDAImpactMaterial::Wood);
	Arena.Strike();
	TestTrue(TEXT("A body of roots sounds like wood"), Arena.Heard.Num() == 1 && Arena.Heard[0].Material == EDAImpactMaterial::Wood);

	Arena.Defender->AddLooseGameplayTag(DAGameplayTags::State_Parrying);
	Arena.Strike();
	TestTrue(TEXT("A parry is guarded and parried"), Arena.Heard.Num() == 1 && Arena.Heard[0].bParried && Arena.Heard[0].bGuarded);
	Arena.Defender->RemoveLooseGameplayTag(DAGameplayTags::State_Parrying);

	Arena.Defender->AddLooseGameplayTag(DAGameplayTags::State_Invulnerable);
	Arena.Strike();
	TestEqual(TEXT("A dodged blow is silent"), Arena.Heard.Num(), 0);

	Arena.Heard.Reset();
	FHitResult Wall;
	Wall.ImpactPoint = FVector(10.0, 20.0, 30.0);
	Wall.ImpactNormal = FVector(-1.0, 0.0, 0.0);
	UDACombatCueComponent::ServerReportWorldHit(Arena.Attacker->GetAvatarActor(), Wall, false);
	TestTrue(TEXT("A wall answers"), Arena.Heard.Num() == 1 && Arena.Heard[0].Kind == EDACombatCueKind::WorldImpact
		&& Arena.Heard[0].Location.Equals(FVector(10.0, 20.0, 30.0)));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS

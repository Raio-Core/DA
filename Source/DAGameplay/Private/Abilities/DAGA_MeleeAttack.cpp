// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Abilities/DAGA_MeleeAttack.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Animation/AnimMontage.h"
#include "Combat/DACombatTuning.h"
#include "Combat/DAProjectile.h"
#include "DAAbilitySystemComponent.h"
#include "DAAttributeSet.h"
#include "DAGameplay.h"
#include "DAGameplayTags.h"
#include "DAPlayerState.h"
#include "Effects/DAGameplayEffects.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Items/DAEquipmentComponent.h"
#include "Items/DAInventoryComponent.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Items/DAItemDefinition.h"
#include "Skills/DASkillActivities.h"
#include "Skills/DASkillComponent.h"
#include "Skills/DASkillSubsystem.h"

UDAGA_MeleeAttack::UDAGA_MeleeAttack()
{
	InputTag = DAGameplayTags::Input_Melee_Light;
	SetAssetTags(FGameplayTagContainer(DAGameplayTags::Ability_Melee_Light));
	ActivationOwnedTags.AddTag(DAGameplayTags::State_Attacking);
	ActivationBlockedTags.AddTag(DAGameplayTags::State_Attacking);
	ActivationBlockedTags.AddTag(DAGameplayTags::State_Dodging);
	StaminaCost = 10.f;
	DamageEffect = UDAGE_Damage::StaticClass();
	Montage = TSoftObjectPtr<UAnimMontage>(FSoftObjectPath(TEXT("/Game/Variant_Combat/Anims/AM_ComboAttack.AM_ComboAttack")));
}

UDAGA_HeavyAttack::UDAGA_HeavyAttack()
{
	InputTag = DAGameplayTags::Input_Melee_Heavy;
	SetAssetTags(FGameplayTagContainer(DAGameplayTags::Ability_Melee_Heavy));
	bHeavyAttack = true;
}

FDAWeaponStats UDAGA_MeleeAttack::ResolveWeapon() const
{
	// Unarmed: this ability's own defaults (read from the class default, since activation overwrites StaminaCost).
	const UDAGA_MeleeAttack* Defaults = GetClass()->GetDefaultObject<UDAGA_MeleeAttack>();
	FDAWeaponStats Unarmed = FDAWeaponRules::MakePreset(EDAWeaponKind::Unarmed);
	Unarmed.BaseDamage = Defaults->BaseDamage;
	Unarmed.Reach = FMath::Max(50.f, Defaults->Range);
	Unarmed.Radius = Defaults->Radius;
	Unarmed.HitDelay = Defaults->HitDelay;
	Unarmed.SwingDuration = FMath::Max(Defaults->HitDelay, Defaults->SwingDuration);
	Unarmed.StaminaCost = Defaults->GetStaminaCost();

	// The ASC lives on the player state, and so does the gear.
	const ADAPlayerState* PlayerState = Cast<ADAPlayerState>(GetOwningActorFromActorInfo());
	const UDAEquipmentComponent* Equipment = PlayerState ? PlayerState->GetEquipmentComponent() : nullptr;
	const FName WeaponId = Equipment ? Equipment->GetWieldedWeaponItem() : NAME_None;
	if (WeaponId.IsNone())
	{
		return Unarmed;
	}
	const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(GetOwningActorFromActorInfo());
	const UDAItemDefinition* Def = Catalog ? Catalog->FindItemDefinition(WeaponId) : nullptr;
	if (!Def || !Def->bIsWeapon || !FDAWeaponRules::Validate(Def->Weapon).IsEmpty())
	{
		return Unarmed;
	}
	return Def->Weapon;
}

void UDAGA_MeleeAttack::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	// Gear decides the swing. The owning client has its full equipment, so it predicts the same cost the server charges.
	ActiveWeapon = ResolveWeapon();
	if (bHeavyAttack)
	{
		const FDACombatTuningSettings Tuning = CombatTuning ? CombatTuning->Settings : FDACombatTuningSettings();
		ActiveWeapon = FDACombatRules::ComputeHeavyStats(ActiveWeapon, Tuning);
	}
	StaminaCost = ActiveWeapon.StaminaCost;

	// Skill in the wielded weapon makes each swing cheaper. The owning client has its own skill list, so it
	// predicts the same cost the server charges (a level gained mid-swing can differ by a hair; the server wins).
	if (const UDASkillComponent* Skills = UDASkillComponent::FindFor(GetOwningActorFromActorInfo()))
	{
		const FName Activity = DASkillActivities::ForWeapon(ActiveWeapon.Kind);
		StaminaCost *= Skills->GetMultiplier(EDASkillEffect::StaminaCost, MakeArrayView(&Activity, 1));
	}

	// Commit pays the stamina cost; it fails cleanly (nothing spent, no swing) if Stamina is too low.
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	const TSoftObjectPtr<UAnimMontage>& SwingMontageRef = ActiveWeapon.Montage.IsNull() ? Montage : ActiveWeapon.Montage;
	if (UAnimMontage* SwingMontage = SwingMontageRef.LoadSynchronous())
	{
		if (UAbilityTask_PlayMontageAndWait* MontageTask =
			UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, SwingMontage))
		{
			MontageTask->ReadyForActivation();
		}
	}

	if (UAbilityTask_WaitDelay* HitTask = UAbilityTask_WaitDelay::WaitDelay(this, ActiveWeapon.HitDelay))
	{
		HitTask->OnFinish.AddDynamic(this, &UDAGA_MeleeAttack::OnHitFrame);
		HitTask->ReadyForActivation();
	}
	if (UAbilityTask_WaitDelay* EndTask = UAbilityTask_WaitDelay::WaitDelay(this, FMath::Max(ActiveWeapon.HitDelay, ActiveWeapon.SwingDuration)))
	{
		EndTask->OnFinish.AddDynamic(this, &UDAGA_MeleeAttack::OnSwingFinished);
		EndTask->ReadyForActivation();
	}
}

void UDAGA_MeleeAttack::OnHitFrame()
{
	// Hit detection and damage are server-only; clients never decide who was hit.
	if (HasAuthority(&CurrentActivationInfo))
	{
		if (ActiveWeapon.bRanged)
		{
			ServerShootAndApplyDamage();
		}
		else
		{
			ServerSweepAndApplyDamage();
		}
	}
}

void UDAGA_MeleeAttack::OnSwingFinished()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

bool UDAGA_MeleeAttack::ApplyHit(UAbilitySystemComponent& SourceASC, UAbilitySystemComponent& TargetASC, const FHitResult& Hit)
{
	FGameplayEffectContextHandle Context = SourceASC.MakeEffectContext();
	Context.AddHitResult(Hit);
	Context.AddSourceObject(this);
	FGameplayEffectSpecHandle Spec = SourceASC.MakeOutgoingSpec(DamageEffect, GetAbilityLevel(), Context);
	if (!Spec.IsValid())
	{
		return false;
	}

	// Gear sets the role, skill scales it: the weapon's own damage times the wielder's skill in that kind of weapon.
	// Server only (ApplyHit runs on the server), read from the server's own skill list.
	UDASkillComponent* Skills = UDASkillComponent::FindFor(GetOwningActorFromActorInfo());
	const FName Activity = DASkillActivities::ForWeapon(ActiveWeapon.Kind);
	const float SkillDamage = Skills ? Skills->GetMultiplier(EDASkillEffect::Damage, MakeArrayView(&Activity, 1)) : 1.f;
	const float RawDamage = ActiveWeapon.BaseDamage * SkillDamage;

	const UDAAttributeSet* TargetAttrs = TargetASC.GetSet<UDAAttributeSet>();
	const FDACombatTuningSettings Tuning = CombatTuning ? CombatTuning->Settings : FDACombatTuningSettings();
	const FDADefenseResolution Defense = FDACombatRules::ResolveDefense(
		RawDamage,
		TargetASC.HasMatchingGameplayTag(DAGameplayTags::State_Invulnerable),
		TargetASC.HasMatchingGameplayTag(DAGameplayTags::State_Parrying),
		TargetASC.HasMatchingGameplayTag(DAGameplayTags::State_Blocking),
		bHeavyAttack,
		TargetAttrs ? TargetAttrs->GetPosture() : 0.f,
		TargetAttrs ? TargetAttrs->GetStamina() : 0.f,
		Tuning);

	if (Defense.bParried)
	{
		if (UDAAttributeSet* SourceAttrs = const_cast<UDAAttributeSet*>(SourceASC.GetSet<UDAAttributeSet>()))
		{
			const float NewPosture = FMath::Max(0.f, SourceAttrs->GetPosture() - Defense.AttackerPostureDamage);
			SourceAttrs->SetPosture(NewPosture);
			if (NewPosture <= 0.f)
			{
				SourceASC.AddLooseGameplayTag(DAGameplayTags::State_PostureBroken);
				SourceAttrs->OnPostureBroken.Broadcast(TargetASC.GetAvatarActor());
			}
		}
		return false;
	}

	if (Defense.bBlocked)
	{
		if (Defense.DefenderStaminaCost > 0.f)
		{
			if (UDAAbilitySystemComponent* TargetDAASC = Cast<UDAAbilitySystemComponent>(&TargetASC))
			{
				TargetDAASC->SpendStamina(Defense.DefenderStaminaCost);
			}
		}
		if (UDAAttributeSet* MutableTargetAttrs = const_cast<UDAAttributeSet*>(TargetAttrs))
		{
			const float NewPosture = FMath::Max(0.f, MutableTargetAttrs->GetPosture() - Defense.DefenderPostureDamage);
			MutableTargetAttrs->SetPosture(NewPosture);
			if (Defense.bPostureBroken)
			{
				const FGameplayTagContainer BlockAbilityTags(DAGameplayTags::Ability_Block);
				TargetASC.CancelAbilities(&BlockAbilityTags);
				TargetASC.AddLooseGameplayTag(DAGameplayTags::State_PostureBroken);
				MutableTargetAttrs->OnPostureBroken.Broadcast(SourceASC.GetAvatarActor());
			}
		}
	}

	Spec.Data->SetSetByCallerMagnitude(DAGameplayTags::Data_Damage, RawDamage);
	Spec.Data->AddDynamicAssetTag(FDAWeaponRules::DamageTypeTag(ActiveWeapon.DamageType));
	SourceASC.ApplyGameplayEffectSpecToTarget(*Spec.Data.Get(), &TargetASC);

	// Use-based progression: a hit the server's own sweep or trace found trains the weapon's skill. Swinging at air
	// teaches nothing; hard targets teach more, trivial ones nothing; one target over and over teaches less.
	if (Skills)
	{
		const AActor* Target = Hit.GetActor();
		const UDASkillSubsystem* SkillServer = UDASkillSubsystem::GetServer(GetAvatarActorFromActorInfo());
		const float Challenge = SkillServer ? SkillServer->GetTargetChallenge(Target) : -1.f;
		const FName SourceKey = Target ? FName(*FString::Printf(TEXT("Target_%u"), Target->GetUniqueID())) : NAME_None;
		Skills->ServerRecordUse(MakeArrayView(&Activity, 1), Challenge, 1.f, SourceKey);
	}
	return true;
}

void UDAGA_MeleeAttack::ServerSweepAndApplyDamage()
{
	AActor* Avatar = GetAvatarActorFromActorInfo();
	UAbilitySystemComponent* SourceASC = GetAbilitySystemComponentFromActorInfo();
	if (!Avatar || !SourceASC || !DamageEffect)
	{
		return;
	}

	const float SweepRadius = ActiveWeapon.Radius;
	const FVector Forward = Avatar->GetActorForwardVector();
	const FVector Start = Avatar->GetActorLocation() + Forward * FMath::Min(SweepRadius, ActiveWeapon.Reach);
	const FVector End = Avatar->GetActorLocation() + Forward * ActiveWeapon.Reach;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(DAMeleeSweep), false, Avatar);
	TArray<FHitResult> Hits;
	Avatar->GetWorld()->SweepMultiByObjectType(Hits, Start, End, FQuat::Identity,
		FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(SweepRadius), Params);

	TSet<AActor*> AlreadyHit;
	int32 NumDamaged = 0;
	for (const FHitResult& Hit : Hits)
	{
		AActor* Target = Hit.GetActor();
		if (!Target || Target == Avatar || AlreadyHit.Contains(Target))
		{
			continue;
		}
		AlreadyHit.Add(Target);

		UAbilitySystemComponent* TargetASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Target);
		if (!TargetASC || TargetASC->HasMatchingGameplayTag(DAGameplayTags::State_Dead))
		{
			continue;
		}
		if (ApplyHit(*SourceASC, *TargetASC, Hit))
		{
			++NumDamaged;
		}
	}

	UE_LOG(LogDAGameplay, Log, TEXT("%s %s sweep: %d hit(s), %d damaged"), *Avatar->GetName(),
		*UEnum::GetValueAsString(ActiveWeapon.Kind), AlreadyHit.Num(), NumDamaged);
}

void UDAGA_MeleeAttack::ServerShootAndApplyDamage()
{
	AActor* Avatar = GetAvatarActorFromActorInfo();
	UAbilitySystemComponent* SourceASC = GetAbilitySystemComponentFromActorInfo();
	UWorld* World = Avatar ? Avatar->GetWorld() : nullptr;
	if (!Avatar || !SourceASC || !DamageEffect || !World)
	{
		return;
	}

	// Ammo comes out of the shooter's own inventory, on the server. No ammo, no shot (the stamina is already spent).
	if (!ActiveWeapon.AmmoItemId.IsNone())
	{
		ADAPlayerState* PlayerState = Cast<ADAPlayerState>(GetOwningActorFromActorInfo());
		UDAInventoryComponent* Inventory = PlayerState ? PlayerState->GetInventoryComponent() : nullptr;
		if (!Inventory || Inventory->RemoveItem(ActiveWeapon.AmmoItemId, 1) != EDAInventoryResult::Success)
		{
			UE_LOG(LogDAGameplay, Log, TEXT("%s: no %s, shot not fired"), *Avatar->GetName(), *ActiveWeapon.AmmoItemId.ToString());
			return;
		}
	}

	// Aim: the server's view of the controller's rotation. The client only steers; it never says what was hit.
	FVector EyeLocation;
	FRotator EyeRotation;
	Avatar->GetActorEyesViewPoint(EyeLocation, EyeRotation);
	const FVector End = EyeLocation + EyeRotation.Vector() * ActiveWeapon.Reach;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(DARangedShot), false, Avatar);

	// Walls and terrain stop the shot.
	FCollisionObjectQueryParams Blockers(ECC_WorldStatic);
	Blockers.AddObjectTypesToQuery(ECC_WorldDynamic);
	FHitResult Block;
	const float MaxDistance = World->LineTraceSingleByObjectType(Block, EyeLocation, End, Blockers, Params) ? Block.Distance : ActiveWeapon.Reach;

	if (ActiveWeapon.ProjectileSpeed > 0.f)
	{
		const FVector AimPoint = Block.bBlockingHit ? Block.ImpactPoint : End;
		const FVector MuzzleLocation = EyeLocation + Avatar->GetActorForwardVector() * 60.f;
		FActorSpawnParameters SpawnParams;
		SpawnParams.Owner = Avatar;
		SpawnParams.Instigator = Cast<APawn>(Avatar);
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

		if (ADAProjectile* Projectile = World->SpawnActor<ADAProjectile>(ADAProjectile::StaticClass(), MuzzleLocation, EyeRotation, SpawnParams))
		{
			UDASkillComponent* Skills = UDASkillComponent::FindFor(GetOwningActorFromActorInfo());
			const FName Activity = DASkillActivities::ForWeapon(ActiveWeapon.Kind);
			const float SkillDamage = Skills ? Skills->GetMultiplier(EDASkillEffect::Damage, MakeArrayView(&Activity, 1)) : 1.f;
			const FDACombatTuningSettings Tuning = CombatTuning ? CombatTuning->Settings : FDACombatTuningSettings();
			Projectile->InitializeShot(SourceASC, DamageEffect, ActiveWeapon.BaseDamage * SkillDamage,
				ActiveWeapon.DamageType, Tuning, AimPoint, ActiveWeapon.ProjectileSpeed);
			return;
		}
	}

	TArray<FHitResult> Hits;
	World->SweepMultiByObjectType(Hits, EyeLocation, End, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn),
		FCollisionShape::MakeSphere(ActiveWeapon.Radius), Params);
	Hits.Sort([](const FHitResult& A, const FHitResult& B) { return A.Distance < B.Distance; });

	for (const FHitResult& Hit : Hits)
	{
		if (Hit.Distance > MaxDistance)
		{
			break;
		}
		AActor* Target = Hit.GetActor();
		UAbilitySystemComponent* TargetASC = Target && Target != Avatar ? UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Target) : nullptr;
		if (!TargetASC || TargetASC->HasMatchingGameplayTag(DAGameplayTags::State_Dead))
		{
			continue;
		}
		// One arrow, one target.
		ApplyHit(*SourceASC, *TargetASC, Hit);
		UE_LOG(LogDAGameplay, Log, TEXT("%s shot hit %s at %.0f cm"), *Avatar->GetName(), *Target->GetName(), Hit.Distance);
		return;
	}
	UE_LOG(LogDAGameplay, Log, TEXT("%s shot missed"), *Avatar->GetName());
}

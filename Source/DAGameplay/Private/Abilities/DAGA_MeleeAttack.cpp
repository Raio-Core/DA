// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Abilities/DAGA_MeleeAttack.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Animation/AnimMontage.h"
#include "Combat/DACombatFeedback.h"
#include "Combat/DACombatCues.h"
#include "Combat/DACombatHit.h"
#include "Combat/DACombatTuning.h"
#include "Combat/DAProjectile.h"
#include "Crafting/DAQualityEffects.h"
#include "Combat/DASiegeTarget.h"
#include "DAAbilitySystemComponent.h"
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
#include "Weather/DAEnvironmentSenses.h"

UDAGA_MeleeAttack::UDAGA_MeleeAttack()
{
	InputTag = DAGameplayTags::Input_Melee_Light;
	SetAssetTags(FGameplayTagContainer(DAGameplayTags::Ability_Melee_Light));
	ActivationOwnedTags.AddTag(DAGameplayTags::State_Attacking);
	ActivationBlockedTags.AddTag(DAGameplayTags::State_Attacking);
	ActivationBlockedTags.AddTag(DAGameplayTags::State_Dodging);
	ActivationBlockedTags.AddTag(DAGameplayTags::State_Lockout_Attack);
	CancelAbilitiesWithTag.AddTag(DAGameplayTags::Ability_Block); // Swinging drops the guard.
	StaminaCost = 10.f;
	DamageEffect = UDAGE_Damage::StaticClass();
	Montage = TSoftObjectPtr<UAnimMontage>(FSoftObjectPath(TEXT("/Game/Variant_Combat/Anims/AM_ComboAttack.AM_ComboAttack")));
}

UDAGA_HeavyAttack::UDAGA_HeavyAttack()
{
	InputTag = DAGameplayTags::Input_Melee_Heavy;
	SetAssetTags(FGameplayTagContainer(DAGameplayTags::Ability_Melee_Heavy));
	BlockAbilitiesWithTag.AddTag(DAGameplayTags::Ability_Dodge); // A heavy swing can't be dodged out of; a light one can.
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
	const int32 WeaponSlot = Equipment ? Equipment->GetWieldedWeaponSlot() : INDEX_NONE;
	const FName WeaponId = Equipment ? Equipment->GetEquipment().GetItem(WeaponSlot) : NAME_None;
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
	FDAWeaponStats Weapon = Def->Weapon;
	const FDAQualityEffects& Quality = FDAQualityEffects::Get();
	Weapon.BaseDamage *= Quality.Multiplier(Quality.WeaponDamage, Equipment->GetEquipment().GetProvenance(WeaponSlot));
	return Weapon;
}

void UDAGA_MeleeAttack::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	// Gear decides the swing. The owning client has its full equipment, so it predicts the same cost the server charges.
	ActiveWeapon = ResolveWeapon();
	if (bHeavyAttack)
	{
		ActiveWeapon = FDACombatRules::ComputeHeavyStats(ActiveWeapon, FDACombatTuningSettings::Get(CombatTuning));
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
	if (UDAAbilitySystemComponent* ASC = IsLocallyControlled() ? Cast<UDAAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo()) : nullptr)
	{
		ASC->RetryRefusedInput(DAGameplayTags::Input_Block);
	}
}

float UDAGA_MeleeAttack::GetSkilledDamage() const
{
	// Gear sets the role, skill scales it: the weapon's own damage times the wielder's skill in that kind of weapon.
	const UDASkillComponent* Skills = UDASkillComponent::FindFor(GetOwningActorFromActorInfo());
	const FName Activity = DASkillActivities::ForWeapon(ActiveWeapon.Kind);
	return ActiveWeapon.BaseDamage * (Skills ? Skills->GetMultiplier(EDASkillEffect::Damage, MakeArrayView(&Activity, 1)) : 1.f);
}

void UDAGA_MeleeAttack::ApplyToWall(AActor* Wall) const
{
	if (IDASiegeTarget* Target = Cast<IDASiegeTarget>(Wall))
	{
		FDACombatHit Blow;
		Blow.Damage = GetSkilledDamage();
		Blow.DamageType = ActiveWeapon.DamageType;
		Blow.bHeavy = bHeavyAttack;
		Blow.bMelee = !ActiveWeapon.bRanged;
		Target->ServerTakeSiegeHit(GetAvatarActorFromActorInfo(), Blow);
	}
}

bool UDAGA_MeleeAttack::ApplyHit(UAbilitySystemComponent& SourceASC, UAbilitySystemComponent& TargetASC, const FHitResult& Hit)
{
	const AActor* Avatar = GetAvatarActorFromActorInfo();
	FDACombatHit Blow;
	Blow.Damage = GetSkilledDamage();
	Blow.DamageType = ActiveWeapon.DamageType;
	Blow.WeaponKind = ActiveWeapon.Kind;
	Blow.bHeavy = bHeavyAttack;
	Blow.bMelee = !ActiveWeapon.bRanged;
	Blow.bCanExecute = bHeavyAttack && Blow.bMelee;
	Blow.Origin = Avatar ? Avatar->GetActorLocation() : FVector::ZeroVector;
	Blow.HitResult = Hit;
	Blow.SourceObject = this;
	Blow.Level = GetAbilityLevel();
	Blow.MinorDamageType = ActiveWeapon.MinorDamageType;
	Blow.MinorDamageShare = ActiveWeapon.MinorDamageShare;
	Blow.DamageEffect = DamageEffect;
	Blow.Tuning = CombatTuning;

	if (!FDACombatHits::Landed(FDACombatHits::ServerApply(SourceASC, TargetASC, Blow)))
	{
		return false;
	}
	// Swinging at air, or being parried, teaches nothing.
	FDACombatHits::ServerTrainWeaponSkill(GetOwningActorFromActorInfo(), Hit.GetActor(), DASkillActivities::ForWeapon(ActiveWeapon.Kind));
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
	if (bHeavyAttack && AlreadyHit.IsEmpty() && FDACombatFeedbackSettings::Get().bHeavyMissesHitGround)
	{
		FDACombatFeedback::ServerSendGroundBelow(Avatar, End, ActiveWeapon.Kind, /*bHeavy*/ true, /*bMelee*/ true);
	}

	if (AlreadyHit.IsEmpty())
	{
		// Nobody there: a wall or a tree in reach still answers. Sound only.
		FHitResult Wall;
		if (Avatar->GetWorld()->LineTraceSingleByObjectType(Wall, Avatar->GetActorLocation(), End, FCollisionObjectQueryParams(ECC_WorldStatic), Params))
		{
			UDACombatCueComponent::ServerReportWorldHit(Avatar, Wall, bHeavyAttack);
		}
	}

	// Nobody in the way: the swing meets what stands in front, which matters if it is a Keep under siege.
	if (AlreadyHit.IsEmpty())
	{
		FHitResult Wall;
		const FVector Chest = Avatar->GetActorLocation();
		if (Avatar->GetWorld()->LineTraceSingleByObjectType(Wall, Chest, Chest + Forward * (ActiveWeapon.Reach + SweepRadius),
			FCollisionObjectQueryParams(ECC_WorldStatic), Params))
		{
			ApplyToWall(Wall.GetActor());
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
		FVector AimPoint = Block.bBlockingHit ? Block.ImpactPoint : End;
		const FVector MuzzleLocation = EyeLocation + Avatar->GetActorForwardVector() * 60.f;

		// Rain and wind slow the missile and push it off the aim. Rolled here on the server, like everything about a hit.
		const FDAEnvironmentSenses Senses = UDAEnvironmentSensesSubsystem::GetSenses(Avatar, MuzzleLocation);
		const float SpreadDegrees = Senses.GetAimSpread(ActiveWeapon.ProjectileSpeed);
		if (SpreadDegrees > 0.f)
		{
			const FVector ToAim = AimPoint - MuzzleLocation;
			AimPoint = MuzzleLocation + FMath::VRandCone(ToAim, FMath::DegreesToRadians(SpreadDegrees)) * ToAim.Size();
		}
		FActorSpawnParameters SpawnParams;
		SpawnParams.Owner = Avatar;
		SpawnParams.Instigator = Cast<APawn>(Avatar);
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

		if (ADAProjectile* Projectile = World->SpawnActor<ADAProjectile>(ADAProjectile::StaticClass(), MuzzleLocation, EyeRotation, SpawnParams))
		{
			FDACombatHit Shot;
			Shot.Damage = GetSkilledDamage();
			Shot.DamageType = ActiveWeapon.DamageType;
			Shot.WeaponKind = ActiveWeapon.Kind;
			Shot.bHeavy = bHeavyAttack;
			Shot.bMelee = false;
			Shot.Level = GetAbilityLevel();
			Shot.MinorDamageType = ActiveWeapon.MinorDamageType;
			Shot.MinorDamageShare = ActiveWeapon.MinorDamageShare;
			Shot.DamageEffect = DamageEffect;
			Shot.Tuning = CombatTuning;
			Projectile->InitializeShot(SourceASC, Shot, DASkillActivities::ForWeapon(ActiveWeapon.Kind), AimPoint, ActiveWeapon.ProjectileSpeed * Senses.ProjectileSpeed);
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
	if (Block.bBlockingHit)
	{
		ApplyToWall(Block.GetActor());
	}
	UE_LOG(LogDAGameplay, Log, TEXT("%s shot missed"), *Avatar->GetName());
}

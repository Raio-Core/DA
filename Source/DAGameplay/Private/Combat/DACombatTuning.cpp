// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Combat/DACombatTuning.h"
#include "Combat/DACombatSettings.h"

const FDACombatTuningSettings& FDACombatTuningSettings::Get(const UDACombatTuningDataAsset* Override)
{
	return Override ? Override->Settings : GetDefault<UDACombatSettings>()->Tuning;
}

const FDACombatHudSettings& FDACombatHudSettings::Get()
{
	return GetDefault<UDACombatSettings>()->Hud;
}

float FDAShieldWear::Get(const TOptional<EDAWeaponKind>& Kind) const
{
	if (!Kind.IsSet())
	{
		return Other;
	}
	switch (Kind.GetValue())
	{
	case EDAWeaponKind::Unarmed: return Unarmed;
	case EDAWeaponKind::Dagger: return Dagger;
	case EDAWeaponKind::Sword: return Sword;
	case EDAWeaponKind::Axe: return Axe;
	case EDAWeaponKind::Spear: return Spear;
	case EDAWeaponKind::Bow: return Bow;
	case EDAWeaponKind::Staff: return Staff;
	}
	return Other;
}

int32 FDACombatRules::ComputeShieldWear(
	const TOptional<EDAWeaponKind>& AttackerWeapon,
	bool bHeavyAttack,
	const FDACombatTuningSettings& Tuning)
{
	if (!Tuning.bShieldsWear)
	{
		return 0;
	}
	const float Wear = Tuning.ShieldWearPerHit.Get(AttackerWeapon) * (bHeavyAttack ? Tuning.HeavyShieldWearMultiplier : 1.f);
	// Durability is whole points: anything above nothing costs at least one.
	return Wear > 0.f ? FMath::Max(1, FMath::RoundToInt32(Wear)) : 0;
}

FDADefenseResolution FDACombatRules::ResolveDefense(
	float IncomingDamage,
	bool bDefenderInvulnerable,
	bool bDefenderParrying,
	bool bDefenderBlocking,
	bool bHeavyAttack,
	float DefenderCurrentPosture,
	float DefenderCurrentStamina,
	const FDACombatTuningSettings& Tuning,
	bool bDefenderPostureBroken,
	bool bRiposte,
	const FDAShieldState& Shield)
{
	FDADefenseResolution Out;
	const float CleanDamage = FMath::Max(0.f, IncomingDamage);
	if (CleanDamage <= 0.f || bDefenderInvulnerable)
	{
		return Out;
	}

	const float RiposteMultiplier = bRiposte ? FMath::Max(1.f, Tuning.RiposteDamageMultiplier) : 1.f;
	if (bDefenderPostureBroken)
	{
		Out.FinalHealthDamage = CleanDamage * FMath::Max(RiposteMultiplier, Tuning.PostureBrokenDamageMultiplier);
		return Out;
	}

	if (bDefenderParrying)
	{
		Out.bParried = true;
		Out.FinalHealthDamage = 0.f;
		Out.AttackerPostureDamage = FMath::Max(0.f, Tuning.ParryAttackerPostureDamage);
		return Out;
	}

	const float BasePostureDmg = bHeavyAttack ? Tuning.PostureDamageFromHeavy : Tuning.PostureDamageFromLight;

	if (bDefenderBlocking)
	{
		Out.bBlocked = true;
		const bool bShielded = Shield.IsUsable();
		const float Mitigation = FMath::Clamp(bShielded ? Tuning.ShieldDamageMitigation : Tuning.BlockDamageMitigation, 0.f, 1.f);
		Out.DefenderPostureDamage = FMath::Max(0.f, BasePostureDmg);
		const float StaminaCost = FMath::Max(0.f, Tuning.BlockStaminaCostPerHit);
		Out.DefenderStaminaCost = FMath::Min(FMath::Max(0.f, DefenderCurrentStamina), StaminaCost);
		if (bShielded && !Shield.bIndestructible)
		{
			Out.ShieldWear = FMath::Clamp(Shield.WearFromHit, 0, Shield.Durability);
			Out.bShieldBroken = Out.ShieldWear >= Shield.Durability;
		}
		const bool bExhausted = StaminaCost > 0.f && DefenderCurrentStamina <= StaminaCost;

		const float RemainingPosture = DefenderCurrentPosture - Out.DefenderPostureDamage;
		if (RemainingPosture <= 0.f)
		{
			Out.bPostureBroken = true;
			// Guard-break hit leaks full unmitigated damage when posture collapses.
			Out.FinalHealthDamage = CleanDamage;
		}
		else if (bExhausted || Out.bShieldBroken)
		{
			Out.bGuardBroken = true;
			Out.FinalHealthDamage = CleanDamage * (1.f - FMath::Clamp(Tuning.GuardBreakDamageMitigation, 0.f, 1.f));
		}
		else
		{
			Out.FinalHealthDamage = CleanDamage * (1.f - Mitigation);
		}
		return Out;
	}

	Out.FinalHealthDamage = CleanDamage * RiposteMultiplier;
	// No posture to lose (an enemy that can't be staggered) means nothing to break.
	if (DefenderCurrentPosture > 0.f)
	{
		Out.DefenderPostureDamage = FMath::Max(0.f, BasePostureDmg * Tuning.UnguardedPostureFraction);
		Out.bPostureBroken = Out.DefenderPostureDamage >= DefenderCurrentPosture;
	}
	return Out;
}

bool FDACombatRules::IsInGuardArc(
	const FVector& DefenderLocation,
	const FVector& DefenderForward,
	const FVector& AttackOrigin,
	float ArcDegrees)
{
	const FVector ToAttack = (AttackOrigin - DefenderLocation).GetSafeNormal2D();
	const FVector Forward = DefenderForward.GetSafeNormal2D();
	if (ArcDegrees >= 360.f || ToAttack.IsNearlyZero() || Forward.IsNearlyZero())
	{
		return true; // Standing on top of each other: there is no side to be hit from.
	}
	const double HalfArc = FMath::DegreesToRadians(FMath::Max(0.f, ArcDegrees) * 0.5);
	return FVector::DotProduct(Forward, ToAttack) >= FMath::Cos(HalfArc) - UE_KINDA_SMALL_NUMBER;
}

bool FDACombatRules::CanOpenParryWindow(
	double Now,
	double LastParryWindowTime,
	const FDACombatTuningSettings& Tuning)
{
	return Now - LastParryWindowTime >= FMath::Max(0.f, Tuning.ParryRetrySeconds);
}

FDAWeaponStats FDACombatRules::ComputeHeavyStats(
	const FDAWeaponStats& LightStats,
	const FDACombatTuningSettings& Tuning)
{
	FDAWeaponStats Heavy = LightStats;
	Heavy.BaseDamage *= FMath::Max(1.f, Tuning.HeavyAttackDamageMultiplier);
	Heavy.StaminaCost *= FMath::Max(1.f, Tuning.HeavyAttackStaminaMultiplier);
	const float DurMult = FMath::Max(1.f, Tuning.HeavyAttackDurationMultiplier);
	Heavy.HitDelay *= DurMult;
	Heavy.SwingDuration *= DurMult;
	return Heavy;
}

float FDACombatRules::ComputePostureRegen(
	float CurrentPosture,
	float MaxPosture,
	float RegenPerSecond,
	float RegenDelaySeconds,
	float SecondsSinceDamage,
	float DeltaSeconds)
{
	if (MaxPosture <= 0.f || CurrentPosture >= MaxPosture || RegenPerSecond <= 0.f || DeltaSeconds <= 0.f)
	{
		return CurrentPosture;
	}
	if (SecondsSinceDamage < FMath::Max(0.f, RegenDelaySeconds))
	{
		return CurrentPosture;
	}
	return FMath::Min(MaxPosture, CurrentPosture + RegenPerSecond * DeltaSeconds);
}

float FDACombatRules::ComputeReviveHealth(
	float MaxHealth,
	const FDACombatTuningSettings& Tuning)
{
	if (MaxHealth <= 0.f)
	{
		return 0.f;
	}
	const float Fraction = FMath::Clamp(Tuning.ReviveHealthFraction, 0.05f, 1.f);
	return FMath::Clamp(MaxHealth * Fraction, 1.f, MaxHealth);
}

bool FDACombatRules::CanBandageHeal(
	float CurrentHealth,
	float MaxHealth,
	float SecondsSinceCombat,
	bool bBusyInCombat,
	const FDACombatTuningSettings& Tuning)
{
	if (bBusyInCombat || MaxHealth <= 0.f || CurrentHealth <= 0.f || CurrentHealth >= MaxHealth)
	{
		return false;
	}
	return SecondsSinceCombat >= FMath::Max(0.f, Tuning.BandageOutOfCombatDelaySeconds);
}

float FDACombatRules::ComputeBandageTickHeal(
	float CurrentHealth,
	float MaxHealth,
	float TotalHeal,
	float DurationSeconds,
	float TickIntervalSeconds)
{
	if (MaxHealth <= 0.f || CurrentHealth >= MaxHealth || TotalHeal <= 0.f || DurationSeconds <= 0.f || TickIntervalSeconds <= 0.f)
	{
		return 0.f;
	}
	const float RawTick = TotalHeal * (TickIntervalSeconds / DurationSeconds);
	return FMath::Clamp(RawTick, 0.f, MaxHealth - CurrentHealth);
}

float FDACombatRules::ScoreLockOnCandidate(
	float Distance,
	float ForwardDot,
	float MaxRange,
	float MinCosHalfAngle)
{
	if (MaxRange <= 0.f || Distance <= 0.f || Distance > MaxRange || ForwardDot < MinCosHalfAngle)
	{
		return -1.f;
	}
	const float DistFactor = 1.f - (Distance / MaxRange);
	const float AngleFactor = FMath::Clamp((ForwardDot - MinCosHalfAngle) / FMath::Max(0.001f, 1.f - MinCosHalfAngle), 0.f, 1.f);
	return DistFactor * 0.45f + AngleFactor * 0.55f;
}

float FDACombatRules::GetArmourMoveSpeedMultiplier(EDAArmourClass Armour)
{
	switch (Armour)
	{
	case EDAArmourClass::None:
	case EDAArmourClass::Cloth:
		return 1.0f;
	case EDAArmourClass::Leather:
		return 0.96f;
	case EDAArmourClass::Mail:
		return 0.88f;
	case EDAArmourClass::Plate:
		return 0.82f;
	default:
		return 1.0f;
	}
}

const FDADodgeScale& FDADodgeArmourScales::Get(EDAArmourClass Armour) const
{
	switch (Armour)
	{
	case EDAArmourClass::Cloth:
		return Cloth;
	case EDAArmourClass::Leather:
		return Leather;
	case EDAArmourClass::Mail:
		return Mail;
	case EDAArmourClass::Plate:
		return Plate;
	default:
		return Unarmoured;
	}
}

FDADodgePlan FDACombatRules::ComputeDodge(EDAArmourClass Armour, const FDACombatTuningSettings& Tuning)
{
	const FDADodgeScale& Scale = Tuning.DodgeArmourScales.Get(Armour);
	FDADodgePlan Plan;
	Plan.Distance = FMath::Max(0.f, Tuning.DodgeDistance * Scale.Distance);
	Plan.DurationSeconds = FMath::Max(0.05f, Tuning.DodgeDurationSeconds);
	Plan.InvulnerabilityStart = FMath::Clamp(Tuning.DodgeInvulnerabilityStartSeconds, 0.f, Plan.DurationSeconds);
	Plan.InvulnerabilityEnd = FMath::Clamp(
		Plan.InvulnerabilityStart + FMath::Max(0.f, Tuning.DodgeInvulnerabilitySeconds * Scale.InvulnerabilitySeconds),
		Plan.InvulnerabilityStart, Plan.DurationSeconds);
	Plan.StaminaCost = FMath::Max(0.f, Tuning.DodgeStaminaCost * Scale.StaminaCost);
	Plan.CooldownSeconds = FMath::Max(0.f, Tuning.DodgeCooldownSeconds * Scale.CooldownSeconds)
		+ (Tuning.bDodgeCooldownStartsAfterRoll ? Plan.DurationSeconds : 0.f);
	return Plan;
}

float FDACombatRules::ComputeCooldownRemaining(double Now, double StartTime, float CooldownSeconds)
{
	const double Elapsed = Now - StartTime;
	// A start in the future means the clock began again (a new map): nothing to wait for.
	return Elapsed < 0.0 ? 0.f : static_cast<float>(FMath::Max(0.0, CooldownSeconds - Elapsed));
}

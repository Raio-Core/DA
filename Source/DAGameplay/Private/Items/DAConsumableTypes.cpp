// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Items/DAConsumableTypes.h"
#include "Items/DAItemDefinition.h"

FDAConsumableStats FDAConsumableStats::MakePreset(EDAConsumableKind Kind)
{
	FDAConsumableStats Stats;
	Stats.Kind = Kind;
	switch (Kind)
	{
	case EDAConsumableKind::Food:
		Stats.RestoreHealth = 15.f;
		Stats.RestoreStamina = 25.f;
		Stats.BonusMaxHealth = 25.f;
		Stats.BonusMaxStamina = 20.f;
		Stats.BonusStaminaRegenRate = 4.f;
		Stats.BuffDurationSeconds = 1800.f;
		Stats.CooldownSeconds = 2.f;
		break;
	case EDAConsumableKind::Potion:
		Stats.RestoreHealth = 45.f;
		Stats.CooldownSeconds = 15.f;
		break;
	case EDAConsumableKind::Bandage:
		Stats.RestoreHealth = 35.f;
		Stats.CooldownSeconds = 10.f;
		break;
	default:
		break;
	}
	return Stats;
}

EDAConsumeResult FDAConsumableRules::CanConsume(const UDAItemDefinition* Def, bool bInCombat, double NowSeconds, double CooldownEndSeconds)
{
	if (!Def || !Def->bIsConsumable || Def->Consumable.Kind == EDAConsumableKind::None)
	{
		return EDAConsumeResult::NotConsumable;
	}
	if (Def->Consumable.Kind == EDAConsumableKind::Bandage && bInCombat)
	{
		return EDAConsumeResult::BlockedInCombat;
	}
	if (NowSeconds < CooldownEndSeconds)
	{
		return EDAConsumeResult::OnCooldown;
	}
	return EDAConsumeResult::Success;
}

double FDAConsumableRules::ComputeNextCooldownEnd(double NowSeconds, float CooldownSeconds)
{
	return NowSeconds + static_cast<double>(FMath::Max(0.f, CooldownSeconds));
}

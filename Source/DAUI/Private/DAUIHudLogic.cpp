// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUIHudLogic.h"

namespace DAUIHudLogic
{
	float Fraction(float Current, float Max)
	{
		if (!(Max > 0.f) || FMath::IsNaN(Current))
		{
			return 0.f;
		}
		return FMath::Clamp(Current / Max, 0.f, 1.f);
	}

	EDodgeState ResolveDodgeState(bool bInvulnerable, bool bDodging)
	{
		if (bInvulnerable)
		{
			return EDodgeState::Invulnerable;
		}
		return bDodging ? EDodgeState::Dodging : EDodgeState::Ready;
	}

	ECombatStatus ResolveCombatStatus(
		bool bDead,
		bool bDowned,
		bool bPostureBroken,
		bool bParrying,
		bool bBlocking,
		bool bHealing,
		bool bInvulnerable)
	{
		if (bDead) { return ECombatStatus::Dead; }
		if (bDowned) { return ECombatStatus::Downed; }
		if (bPostureBroken) { return ECombatStatus::PostureBroken; }
		if (bParrying) { return ECombatStatus::Parrying; }
		if (bBlocking) { return ECombatStatus::Blocking; }
		if (bHealing) { return ECombatStatus::Healing; }
		if (bInvulnerable) { return ECombatStatus::Invulnerable; }
		return ECombatStatus::Ready;
	}

	FText CombatStatusText(ECombatStatus Status)
	{
		switch (Status)
		{
		case ECombatStatus::Dead: return NSLOCTEXT("DAUIHud", "StatusDead", "DEAD - awaiting shrine");
		case ECombatStatus::Downed: return NSLOCTEXT("DAUIHud", "StatusDowned", "DOWNED - bleedout");
		case ECombatStatus::PostureBroken: return NSLOCTEXT("DAUIHud", "StatusStaggered", "POSTURE BROKEN");
		case ECombatStatus::Parrying: return NSLOCTEXT("DAUIHud", "StatusParry", "PARRY WINDOW");
		case ECombatStatus::Blocking: return NSLOCTEXT("DAUIHud", "StatusBlock", "GUARDING");
		case ECombatStatus::Healing: return NSLOCTEXT("DAUIHud", "StatusHeal", "BANDAGING");
		case ECombatStatus::Invulnerable: return NSLOCTEXT("DAUIHud", "StatusIFrames", "DODGE - untouchable");
		default: return NSLOCTEXT("DAUIHud", "StatusReady", "Combat ready");
		}
	}

	FLinearColor CombatStatusColor(ECombatStatus Status)
	{
		switch (Status)
		{
		case ECombatStatus::Dead:
		case ECombatStatus::PostureBroken:
			return FLinearColor(0.9f, 0.25f, 0.2f);
		case ECombatStatus::Downed:
			return FLinearColor(0.95f, 0.55f, 0.15f);
		case ECombatStatus::Parrying:
			return FLinearColor(0.95f, 0.82f, 0.25f);
		case ECombatStatus::Blocking:
			return FLinearColor(0.45f, 0.72f, 0.95f);
		case ECombatStatus::Healing:
			return FLinearColor(0.35f, 0.85f, 0.45f);
		case ECombatStatus::Invulnerable:
			return FLinearColor(0.95f, 0.8f, 0.35f);
		default:
			return FLinearColor(0.65f, 0.62f, 0.55f);
		}
	}
}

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

	bool IsShieldLow(int32 Durability, int32 MaxDurability, float LowFraction)
	{
		return MaxDurability > 0 && Fraction(static_cast<float>(Durability), static_cast<float>(MaxDurability)) <= LowFraction;
	}

	bool ShowShieldDurability(EDAShieldHudVisibility Visibility, int32 MaxDurability, bool bGuarding, bool bLow)
	{
		if (MaxDurability <= 0)
		{
			return false;
		}
		switch (Visibility)
		{
		case EDAShieldHudVisibility::WhileCarried: return true;
		case EDAShieldHudVisibility::WhileGuarding: return bGuarding;
		case EDAShieldHudVisibility::WhileGuardingOrLow: return bGuarding || bLow;
		default: return false;
		}
	}

	EDodgeState ResolveDodgeState(bool bInvulnerable, bool bDodging, float CooldownRemaining)
>>>>>>> feature/makers-marks
	{
		if (bInvulnerable)
		{
			return EDodgeState::Invulnerable;
		}
		if (bDodging)
		{
			return EDodgeState::Dodging;
		}
		return CooldownRemaining > 0.f ? EDodgeState::Cooldown : EDodgeState::Ready;
	}

	ECombatStatus ResolveCombatStatus(
		bool bDead,
		bool bDowned,
		bool bPostureBroken,
		bool bParrying,
		bool bBlocking,
		bool bHealing,
		bool bInvulnerable,
		bool bStaggered,
		bool bGuardBroken)
	{
		if (bDead) { return ECombatStatus::Dead; }
		if (bDowned) { return ECombatStatus::Downed; }
		if (bPostureBroken) { return ECombatStatus::PostureBroken; }
		if (bStaggered) { return ECombatStatus::Staggered; }
		if (bGuardBroken) { return ECombatStatus::GuardBroken; }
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
		case ECombatStatus::Staggered: return NSLOCTEXT("DAUIHud", "StatusParried", "PARRIED - staggered");
		case ECombatStatus::GuardBroken: return NSLOCTEXT("DAUIHud", "StatusGuardBroken", "GUARD BROKEN - staggered");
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
		case ECombatStatus::Staggered:
		case ECombatStatus::GuardBroken:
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

	FText FormatWorldClock(
		int32 DayNumber,
		EDASeason Season,
		float Hour,
		EDADayPhase Phase,
		EDAWeatherState Weather)
	{
		const TCHAR* SeasonStr = TEXT("Spring");
		switch (Season)
		{
		case EDASeason::Summer: SeasonStr = TEXT("Summer"); break;
		case EDASeason::Autumn: SeasonStr = TEXT("Autumn"); break;
		case EDASeason::Winter: SeasonStr = TEXT("Winter"); break;
		default: break;
		}

		const TCHAR* PhaseStr = TEXT("Day");
		switch (Phase)
		{
		case EDADayPhase::Night: PhaseStr = TEXT("Night"); break;
		case EDADayPhase::Dawn: PhaseStr = TEXT("Dawn"); break;
		case EDADayPhase::Dusk: PhaseStr = TEXT("Dusk"); break;
		default: break;
		}

		const TCHAR* WeatherStr = TEXT("Clear");
		switch (Weather)
		{
		case EDAWeatherState::Overcast: WeatherStr = TEXT("Overcast"); break;
		case EDAWeatherState::Rain: WeatherStr = TEXT("Rain"); break;
		case EDAWeatherState::Storm: WeatherStr = TEXT("Storm"); break;
		case EDAWeatherState::Fog: WeatherStr = TEXT("Fog"); break;
		case EDAWeatherState::Snow: WeatherStr = TEXT("Snow"); break;
		default: break;
		}

		const float ClampedHour = FMath::Fmod(FMath::Max(0.f, Hour), 24.f);
		const int32 HH = FMath::FloorToInt(ClampedHour);
		const int32 MM = FMath::Clamp(FMath::FloorToInt((ClampedHour - HH) * 60.f), 0, 59);
		return FText::FromString(FString::Printf(
			TEXT("Day %d  \u2022  %s  \u2022  %s %02d:%02d  \u2022  %s"),
			FMath::Max(1, DayNumber), SeasonStr, PhaseStr, HH, MM, WeatherStr));
	}
}

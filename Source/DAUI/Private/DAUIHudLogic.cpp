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

	float StepTrailingBar(
		FDATrailingBarState& State,
		float TargetFraction,
		float DeltaSeconds,
		float HoldSeconds,
		float DrainPerSecond)
	{
		const float Target = FMath::IsNaN(TargetFraction) ? 0.f : FMath::Clamp(TargetFraction, 0.f, 1.f);
		if (Target >= State.Trail)
		{
			State.Trail = Target;
			State.LastTarget = Target;
			State.HoldRemaining = 0.f;
			return State.Trail;
		}
		if (Target < State.LastTarget - 0.001f)
		{
			State.HoldRemaining = FMath::Max(State.HoldRemaining, FMath::Max(0.f, HoldSeconds));
		}
		State.LastTarget = Target;

		const float SafeDt = FMath::Max(0.f, DeltaSeconds);
		const float SafeDrain = FMath::Max(0.01f, DrainPerSecond);
		if (SafeDt > 0.f)
		{
			const float UsedHold = FMath::Min(State.HoldRemaining, SafeDt);
			State.HoldRemaining -= UsedHold;
			const float DrainDt = SafeDt - UsedHold;
			if (DrainDt > 0.f)
			{
				State.Trail = FMath::Max(Target, State.Trail - SafeDrain * DrainDt);
			}
		}
		return State.Trail;
	}

	float ComputeLowHealthPulse(float HealthFraction, float TimeSeconds, float Threshold)
	{
		if (FMath::IsNaN(HealthFraction) || HealthFraction <= 0.f || Threshold <= 0.f || HealthFraction >= Threshold)
		{
			return 0.f;
		}
		const float Severity = FMath::Clamp(1.f - (HealthFraction / Threshold), 0.f, 1.f);
		// Dual-peak cardiac rhythm (~1.35 Hz)
		const float Phase = FMath::Fmod(FMath::Max(0.f, TimeSeconds) * 1.35f, 1.f);
		const float Beat1 = FMath::Exp(-FMath::Square((Phase - 0.14f) / 0.08f));
		const float Beat2 = 0.65f * FMath::Exp(-FMath::Square((Phase - 0.32f) / 0.10f));
		const float Wave = FMath::Clamp(0.25f + 0.75f * FMath::Max(Beat1, Beat2), 0.f, 1.f);
		return FMath::Clamp(Severity * Wave, 0.f, 1.f);
	}

	float ComputeCooldownSweep(float RemainingSeconds, float& InOutPeakSeconds)
	{
		if (FMath::IsNaN(RemainingSeconds) || RemainingSeconds <= 0.f)
		{
			InOutPeakSeconds = 0.f;
			return 0.f;
		}
		InOutPeakSeconds = FMath::Max(InOutPeakSeconds, RemainingSeconds);
		return InOutPeakSeconds > KINDA_SMALL_NUMBER
			? FMath::Clamp(RemainingSeconds / InOutPeakSeconds, 0.f, 1.f)
			: 0.f;
	}

	FString CleanTargetDisplayName(const FString& RawName)
	{
		FString Work = RawName.TrimStartAndEnd();
		if (Work.IsEmpty())
		{
			return Work;
		}

		const TCHAR* Prefixes[] = {
			TEXT("DAEnemyCharacter_"),
			TEXT("ADASimulationNpc_"),
			TEXT("DASimulationNpc_"),
			TEXT("Enemy_"),
			TEXT("NPC_"),
			TEXT("BP_"),
		};
		for (const TCHAR* Prefix : Prefixes)
		{
			if (Work.StartsWith(Prefix, ESearchCase::CaseSensitive))
			{
				Work.RightChopInline(FCString::Strlen(Prefix));
			}
		}

		// Strip trailing Unreal instance suffix like "_C_12", "_C", or "_0"
		int32 ClassSuffixIdx = INDEX_NONE;
		if (Work.FindLastChar(TEXT('_'), ClassSuffixIdx) && ClassSuffixIdx > 0)
		{
			const FString Tail = Work.Mid(ClassSuffixIdx + 1);
			if (Tail.IsNumeric())
			{
				Work.LeftInline(ClassSuffixIdx);
			}
		}
		if (Work.EndsWith(TEXT("_C"), ESearchCase::CaseSensitive) && Work.Len() > 2)
		{
			Work.LeftChopInline(2);
		}

		Work.ReplaceInline(TEXT("_"), TEXT(" "));

		// Split PascalCase words ("BanditRaider" -> "Bandit Raider") when there are no spaces yet
		FString Out;
		Out.Reserve(Work.Len() + 6);
		for (int32 i = 0; i < Work.Len(); ++i)
		{
			const TCHAR Ch = Work[i];
			if (i > 0 && FChar::IsUpper(Ch) && Work[i - 1] != TEXT(' ') && FChar::IsLower(Work[i - 1]))
			{
				Out.AppendChar(TEXT(' '));
			}
			Out.AppendChar(Ch);
		}
		return Out.TrimStartAndEnd();
	}

	EDodgeState ResolveDodgeState(bool bInvulnerable, bool bDodging, float CooldownRemaining)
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

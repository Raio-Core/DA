// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Combat/DACombatHudSettings.h"
#include "World/DAWeather.h"
#include "World/DAWorldTime.h"

/** Pure helpers for the combat HUD, testable without a world. */
namespace DAUIHudLogic
{
	/** Current / Max clamped to 0..1. A zero, negative or NaN max gives 0 so a bar never shows garbage. */
	DAUI_API float Fraction(float Current, float Max);

	/** The shield is at or below the warning mark. Never for an indestructible one (Max 0). */
	DAUI_API bool IsShieldLow(int32 Durability, int32 MaxDurability, float LowFraction);

	/** Whether the shield durability bar is on screen. No shield, or one that never wears (MaxDurability 0), shows nothing. */
	DAUI_API bool ShowShieldDurability(EDAShieldHudVisibility Visibility, int32 MaxDurability, bool bGuarding, bool bLow);

	enum class EDodgeState : uint8
	{
		/** Not dodging, and free to. */
		Ready,
		/** Mid-dodge but the invulnerability window is not open (start-up or recovery). */
		Dodging,
		/** The invulnerability window is open: hits do nothing. */
		Invulnerable,
		/** The roll is over but the next one has to wait. */
		Cooldown,
	};

	/** Invulnerable wins over Dodging, which wins over Cooldown, which wins over Ready. */
	DAUI_API EDodgeState ResolveDodgeState(bool bInvulnerable, bool bDodging, float CooldownRemaining = 0.f);

	enum class ECombatStatus : uint8
	{
		Ready,
		Dead,
		Downed,
		PostureBroken,
		/** Own attack was just parried. */
		Staggered,
		/** Own guard just gave way: out of stamina, or the shield broke. */
		GuardBroken,
		Parrying,
		Blocking,
		Healing,
		Invulnerable,
	};

	/** Priority: Dead > Downed > PostureBroken > Staggered > GuardBroken > Parrying > Blocking > Healing > Invulnerable > Ready. */
	DAUI_API ECombatStatus ResolveCombatStatus(
		bool bDead,
		bool bDowned,
		bool bPostureBroken,
		bool bParrying,
		bool bBlocking,
		bool bHealing,
		bool bInvulnerable,
		bool bStaggered = false,
		bool bGuardBroken = false);

	DAUI_API FText CombatStatusText(ECombatStatus Status);
	DAUI_API FLinearColor CombatStatusColor(ECombatStatus Status);

	/** Formats the HUD world clock & weather banner (e.g. "Day 3 • Autumn • Dusk 17:30 • Rain"). */
	DAUI_API FText FormatWorldClock(
		int32 DayNumber,
		EDASeason Season,
		float Hour,
		EDADayPhase Phase,
		EDAWeatherState Weather);
}

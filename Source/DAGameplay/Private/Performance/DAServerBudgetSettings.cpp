// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Performance/DAServerBudgetSettings.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

UDAServerBudgetSettings::UDAServerBudgetSettings()
{
	SectionName = TEXT("DarkAge Server Budgets");
}

float UDAServerBudgetSettings::GetNpcSimStepBudgetMs(int32 NpcCount) const
{
	return FMath::Max(0, NpcCount) / 1000.f * FMath::Max(0.01f, NpcSimStepMsPer1000Npcs);
}

float UDAServerBudgetSettings::GetPlayerStateNetRate(double SecondsSinceActivity) const
{
	const float Active = FMath::Max(1.f, PlayerStateActiveRate);
	if (!bAdaptPlayerStateRate || SecondsSinceActivity < PlayerStateIdleAfterSeconds)
	{
		return Active;
	}
	// Idle never goes above active, whatever the settings say.
	return FMath::Clamp(PlayerStateIdleRate, 1.f, Active);
}

bool UDAServerBudgetSettings::ShouldRunPerfTests() const
{
	return bRunPerfTests && !FParse::Param(FCommandLine::Get(), TEXT("DANoPerfTests"));
}

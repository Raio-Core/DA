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

bool UDAServerBudgetSettings::ShouldRunPerfTests() const
{
	return bRunPerfTests && !FParse::Param(FCommandLine::Get(), TEXT("DANoPerfTests"));
}

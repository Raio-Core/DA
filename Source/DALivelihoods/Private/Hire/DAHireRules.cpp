// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Hire/DAHireRules.h"

namespace
{
	FDAHireRoleTerms MakeTerms(const TCHAR* Role, int64 Wage, bool bGuard)
	{
		FDAHireRoleTerms Terms;
		Terms.Role = Role;
		Terms.DailyWage = Wage;
		Terms.bCanLabour = true;
		Terms.bCanGuard = bGuard;
		Terms.LabourYieldPerDay = {FDAItemAmount(TEXT("Item_Log"), 5), FDAItemAmount(TEXT("Item_Stone"), 5)};
		return Terms;
	}

	bool IsHarm(EDAFactKind Kind)
	{
		return Kind == EDAFactKind::Killed || Kind == EDAFactKind::Assaulted || Kind == EDAFactKind::Robbed;
	}
}

const FDAHireRoleTerms* FDAHireRules::FindRole(FName Role) const
{
	return Roles.FindByPredicate([Role](const FDAHireRoleTerms& Terms) { return Terms.Role == Role; });
}

FDAHireRules FDAHireRules::MakeDefault()
{
	FDAHireRules Rules;
	Rules.Roles = {
		MakeTerms(TEXT("Labourer"), 8, false),
		MakeTerms(TEXT("Cook"), 12, false),
		MakeTerms(TEXT("Tanner"), 14, false),
		MakeTerms(TEXT("Carpenter"), 14, false),
		MakeTerms(TEXT("Smith"), 20, false),
		MakeTerms(TEXT("Soldier"), 18, true),
	};
	return Rules;
}

int32 FDAHireContract::CountOwed() const
{
	int32 Total = 0;
	for (const FDAItemAmount& Amount : Owed)
	{
		Total += Amount.Count;
	}
	return Total;
}

bool FDAHireLogic::HoldsGrudge(const FDANpcRecord& Npc, const FDAPersonRef& Employer, float MinConfidence)
{
	if (!Employer.IsValid())
	{
		return false;
	}
	for (const FDANpcMemory& Memory : Npc.Memories)
	{
		if (Memory.bKnowsActor && Memory.Fact.Actor == Employer && IsHarm(Memory.Fact.Kind) && Memory.Confidence >= MinConfidence)
		{
			return true;
		}
	}
	return false;
}

bool FDAHireLogic::WasHelpedBy(const FDANpcRecord& Npc, const FDAPersonRef& Employer)
{
	if (!Employer.IsValid())
	{
		return false;
	}
	for (const FDANpcMemory& Memory : Npc.Memories)
	{
		if (Memory.bKnowsActor && Memory.Fact.Actor == Employer && Memory.Fact.Kind == EDAFactKind::Helped)
		{
			return true;
		}
	}
	return false;
}

int64 FDAHireLogic::AskingDailyWage(const FDAHireRules& Rules, const FDAHireRoleTerms& Terms, int64 NpcCoins, bool bHelpedByEmployer)
{
	const double Premium = FMath::Min<double>(Rules.MaxWealthPremium, Rules.WealthPremiumPer100Coins * (FMath::Max<int64>(0, NpcCoins) / 100.0));
	double Wage = static_cast<double>(Terms.DailyWage) * (1.0 + Premium);
	if (bHelpedByEmployer)
	{
		Wage *= 1.0 - FMath::Clamp<double>(Rules.HelpedDiscount, 0.0, 0.9);
	}
	return FMath::Max<int64>(1, FMath::RoundToInt64(Wage));
}

EDAHireResult FDAHireLogic::Judge(const FDAHireRules& Rules, const FDANpcRecord& Npc, FName Role, EDAHireTask Task, const FDAPersonRef& Employer)
{
	if (!Npc.IsAlive())
	{
		return EDAHireResult::NotAlive;
	}
	const FDAHireRoleTerms* Terms = Rules.FindRole(Role);
	if (!Terms || (Task == EDAHireTask::Labour && !Terms->bCanLabour) || (Task == EDAHireTask::Guard && !Terms->bCanGuard))
	{
		return EDAHireResult::NotForHire;
	}
	if (HoldsGrudge(Npc, Employer, Rules.GrudgeMinConfidence))
	{
		return EDAHireResult::Refused;
	}
	return EDAHireResult::Ok;
}

int32 FDAHireLogic::AccrueLabour(FDAHireContract& Contract, const FDAHireRoleTerms& Terms, double NowSimTime, int32 MaxStoredLabourDays)
{
	if (Contract.Task != EDAHireTask::Labour)
	{
		return 0;
	}
	const double Until = FMath::Min(NowSimTime, Contract.EndSimTime);
	const int32 WholeDays = FMath::FloorToInt32((Until - Contract.LabourAccountedSimTime) / SimSecondsPerDay);
	if (WholeDays <= 0)
	{
		return 0;
	}
	// The clock moves on even when the pile is full: a full pile means the hand stood idle.
	Contract.LabourAccountedSimTime += WholeDays * SimSecondsPerDay;

	int32 Added = 0;
	for (int32 Day = 0; Day < WholeDays; ++Day)
	{
		bool bFull = false;
		for (const FDAItemAmount& Yield : Terms.LabourYieldPerDay)
		{
			FDAItemAmount* Existing = Contract.Owed.FindByPredicate([&Yield](const FDAItemAmount& A) { return A.Item == Yield.Item; });
			const int32 Have = Existing ? Existing->Count : 0;
			if (Have + Yield.Count > Yield.Count * FMath::Max(1, MaxStoredLabourDays))
			{
				bFull = true;
				break;
			}
		}
		if (bFull)
		{
			break;
		}
		for (const FDAItemAmount& Yield : Terms.LabourYieldPerDay)
		{
			if (FDAItemAmount* Existing = Contract.Owed.FindByPredicate([&Yield](const FDAItemAmount& A) { return A.Item == Yield.Item; }))
			{
				Existing->Count += Yield.Count;
			}
			else
			{
				Contract.Owed.Add(Yield);
			}
		}
		++Added;
	}
	return Added;
}

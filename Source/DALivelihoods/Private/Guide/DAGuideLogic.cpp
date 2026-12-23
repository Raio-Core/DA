// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Guide/DAGuideLogic.h"

uint8 FDAGuideLogic::WithDone(uint8 Progress, EDAGuideStep Step)
{
	if (Step >= EDAGuideStep::Count)
	{
		return Progress;
	}
	Progress |= Bit(Step);
	if (Step > EDAGuideStep::SetOut)
	{
		Progress |= Bit(EDAGuideStep::SetOut);
	}
	return Progress;
}

uint8 FDAGuideLogic::Sanitize(uint8 Progress)
{
	return Progress & static_cast<uint8>(Bit(EDAGuideStep::Count) - 1);
}

bool FDAGuideLogic::IsAsked(EDAGuideStep Step, bool bAskForHomeland)
{
	return Step < EDAGuideStep::Count && (Step != EDAGuideStep::Homeland || bAskForHomeland);
}

EDAGuideStep FDAGuideLogic::CurrentStep(uint8 Progress, bool bAskForHomeland)
{
	for (uint8 Index = 0; Index < static_cast<uint8>(EDAGuideStep::Count); ++Index)
	{
		const EDAGuideStep Step = static_cast<EDAGuideStep>(Index);
		if (IsAsked(Step, bAskForHomeland) && !IsDone(Progress, Step))
		{
			return Step;
		}
	}
	return EDAGuideStep::Count;
}

void FDAGuideLogic::CountSteps(uint8 Progress, bool bAskForHomeland, int32& OutDone, int32& OutTotal)
{
	OutDone = 0;
	OutTotal = 0;
	for (uint8 Index = 0; Index < static_cast<uint8>(EDAGuideStep::Count); ++Index)
	{
		const EDAGuideStep Step = static_cast<EDAGuideStep>(Index);
		if (IsAsked(Step, bAskForHomeland))
		{
			++OutTotal;
			OutDone += IsDone(Progress, Step) ? 1 : 0;
		}
	}
}

bool FDAGuideLogic::HasSetOut(const FVector& Start, const FVector& Now, float MinDistance, bool bWokeInTown, bool bAnyTown, bool bInTownNow)
{
	if (FVector::DistSquared2D(Start, Now) < FMath::Square(static_cast<double>(MinDistance)))
	{
		return false;
	}
	return bWokeInTown || !bAnyTown || bInTownNow;
}

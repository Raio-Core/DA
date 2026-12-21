// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Dice/DADndWorldInteractions.h"

FDALockpickResult FDADndWorldLogic::TryPickLock(int32 SkillModifier, int32 LockDC,
	EDADiceRollMode Mode, FRandomStream* OptionalStream)
{
	FDALockpickResult Out;
	Out.Roll = UDADiceSubsystem::RollD20(SkillModifier, LockDC, Mode, TEXT("Lockpick"), OptionalStream);
	Out.bOpened = Out.Roll.bSuccess;

	if (Out.Roll.bCriticalSuccess)
	{
		Out.bConsumedPick = false;
	}
	else if (Out.Roll.bCriticalFailure)
	{
		Out.bBrokenPick = true;
		Out.bConsumedPick = true;
	}
	else if (Out.bOpened)
	{
		Out.bConsumedPick = true;
	}
	return Out;
}

FDAHaggleResult FDADndWorldLogic::TryHagglePrice(int64 BasePrice, int64 BoundPrice, bool bBuyingFromMerchant,
	int32 SkillModifier, int32 HaggleDC, EDADiceRollMode Mode, FRandomStream* OptionalStream)
{
	FDAHaggleResult Out;
	Out.AdjustedPrice = FMath::Max<int64>(1, BasePrice);
	Out.Roll = UDADiceSubsystem::RollD20(SkillModifier, HaggleDC, Mode, TEXT("Haggle"), OptionalStream);
	Out.bSucceeded = Out.Roll.bSuccess;

	if (Out.Roll.bCriticalFailure)
	{
		Out.bLockedOut = true;
		return Out;
	}

	if (!Out.bSucceeded)
	{
		return Out;
	}

	if (bBuyingFromMerchant)
	{
		const double Discount = Out.Roll.bCriticalSuccess ? 0.15 : 0.08;
		const int64 Discounted = FMath::Max<int64>(1, FMath::RoundToInt64(static_cast<double>(Out.AdjustedPrice) * (1.0 - Discount)));
		const int64 Floor = FMath::Max<int64>(1, BoundPrice);
		Out.AdjustedPrice = FMath::Max(Floor, Discounted);
	}
	else
	{
		const double Bonus = Out.Roll.bCriticalSuccess ? 0.12 : 0.06;
		const int64 Boosted = FMath::Max<int64>(1, FMath::RoundToInt64(static_cast<double>(Out.AdjustedPrice) * (1.0 + Bonus)));
		const int64 Ceiling = FMath::Max<int64>(Out.AdjustedPrice, BoundPrice);
		Out.AdjustedPrice = FMath::Min(Ceiling, Boosted);
	}
	return Out;
}

FDAFieldTreatResult FDADndWorldLogic::TryFieldTreat(float BaseHeal, int32 SkillModifier, int32 TreatDC,
	EDADiceRollMode Mode, FRandomStream* OptionalStream)
{
	FDAFieldTreatResult Out;
	const float ClampedBase = FMath::Max(0.f, BaseHeal);
	Out.Roll = UDADiceSubsystem::RollD20(SkillModifier, TreatDC, Mode, TEXT("Medicine"), OptionalStream);
	Out.bSucceeded = Out.Roll.bSuccess;

	if (Out.Roll.bCriticalSuccess)
	{
		Out.HealAmount = ClampedBase * 1.5f;
		Out.CleansedStacks = 2;
	}
	else if (Out.bSucceeded)
	{
		Out.HealAmount = ClampedBase;
		Out.CleansedStacks = 1;
	}
	else if (!Out.Roll.bCriticalFailure)
	{
		Out.HealAmount = ClampedBase * 0.5f;
		Out.CleansedStacks = 0;
	}
	else
	{
		Out.HealAmount = 0.f;
		Out.CleansedStacks = 0;
	}
	return Out;
}

FDATavernDiceResult FDADndWorldLogic::PlayTavernDiceRound(FDACoinPurse& PlayerPurse, FDACoinPurse& OpponentPurse,
	int64 Wager, int64 MaxWager, FRandomStream* OptionalStream)
{
	FDATavernDiceResult Out;
	if (Wager <= 0 || Wager > MaxWager)
	{
		return Out;
	}
	if (!PlayerPurse.CanAfford(Wager) || !OpponentPurse.CanAfford(Wager))
	{
		return Out;
	}

	Out.bValid = true;
	Out.Wager = Wager;
	Out.PlayerRoll = UDADiceSubsystem::RollDice(2, 6, 0, OptionalStream);
	Out.OpponentRoll = UDADiceSubsystem::RollDice(2, 6, 0, OptionalStream);

	if (Out.PlayerRoll == Out.OpponentRoll)
	{
		Out.bTie = true;
		return Out;
	}

	if (Out.PlayerRoll > Out.OpponentRoll)
	{
		if (OpponentPurse.Remove(Wager))
		{
			if (!PlayerPurse.Add(Wager))
			{
				OpponentPurse.Add(Wager);
				Out.bValid = false;
				return Out;
			}
			Out.bPlayerWon = true;
		}
	}
	else
	{
		if (PlayerPurse.Remove(Wager))
		{
			if (!OpponentPurse.Add(Wager))
			{
				PlayerPurse.Add(Wager);
				Out.bValid = false;
				return Out;
			}
			Out.bPlayerWon = false;
		}
	}
	return Out;
}

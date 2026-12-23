// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Dice/DADndWorldInteractions.h"

#include "DAPlayerState.h"
#include "Dice/DAWorldDiceSettings.h"
#include "Skills/DASkillComponent.h"

const FDAWorldDiceRules& FDAWorldDiceRules::Get()
{
	return GetDefault<UDAWorldDiceSettings>()->Rules;
}

int32 FDAWorldDiceRules::ModifierForLevel(int32 Level) const
{
	return FMath::Clamp(FMath::FloorToInt32(FMath::Max(0, Level) / FMath::Max(1.f, SkillLevelsPerPoint)), 0, FMath::Max(0, MaxSkillBonus));
}

float FDAWorldDiceRules::ChallengeForDC(int32 DifficultyClass) const
{
	return FMath::Max(1.f, (DifficultyClass - 11) * FMath::Max(1.f, SkillLevelsPerPoint));
}

int32 FDAWorldDiceRules::HagglePercent(bool bBuyingFromMerchant, bool bCritical) const
{
	const int32 Percent = bBuyingFromMerchant ? (bCritical ? HaggleBuyCriticalPercent : HaggleBuyPercent)
		: (bCritical ? HaggleSellCriticalPercent : HaggleSellPercent);
	return FMath::Clamp(Percent, 0, 50);
}

int32 FDASkillChecks::ModifierFor(const ADAPlayerState& Player, FName SkillId)
{
	const UDASkillComponent* Skills = Player.GetSkillComponent();
	return Skills && !SkillId.IsNone() ? FDAWorldDiceRules::Get().ModifierForLevel(Skills->GetSkillLevel(SkillId)) : 0;
}

void FDASkillChecks::RecordTry(ADAPlayerState& Player, FName Activity, int32 DifficultyClass, bool bSuccess, FName SourceKey)
{
	UDASkillComponent* Skills = Player.GetSkillComponent();
	const FDAWorldDiceRules& Rules = FDAWorldDiceRules::Get();
	const float Weight = bSuccess ? 1.f : Rules.FailedTryTeaches;
	if (Skills && !Activity.IsNone() && Weight > 0.f)
	{
		Skills->ServerRecordUse(MakeArrayView(&Activity, 1), Rules.ChallengeForDC(DifficultyClass), Weight, SourceKey);
	}
}

FText FDASkillChecks::DescribeRoll(const FText& What, const FDADiceRollResult& Roll)
{
	// Total minus the modifier is the die that counted, whichever of the two it was with advantage.
	return FText::Format(NSLOCTEXT("DarkAge", "SkillCheckRoll", "{0}: {1} + {2} = {3} against {4}"), What,
		FText::AsNumber(Roll.Total - Roll.Modifier), FText::AsNumber(Roll.Modifier), FText::AsNumber(Roll.Total), FText::AsNumber(Roll.DifficultyClass));
}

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

int64 FDADndWorldLogic::HagglePrice(int64 Price, int64 BoundPrice, bool bBuyingFromMerchant, int32 Percent)
{
	const int64 Base = FMath::Max<int64>(1, Price);
	const int64 Pct = FMath::Clamp(Percent, 0, 100);
	// Split so that even a price near the purse cap can't overflow.
	const int64 Whole = Base / 100 * Pct;
	const int64 Change = Whole + (Base % 100 * Pct + 99) / 100;
	if (bBuyingFromMerchant)
	{
		return FMath::Min(Base, FMath::Max3<int64>(1, BoundPrice, Base - Change));
	}
	return FMath::Max(Base, FMath::Min(BoundPrice, Base + Change));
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

	Out.AdjustedPrice = HagglePrice(Out.AdjustedPrice, BoundPrice, bBuyingFromMerchant,
		FDAWorldDiceRules::Get().HagglePercent(bBuyingFromMerchant, Out.Roll.bCriticalSuccess));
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

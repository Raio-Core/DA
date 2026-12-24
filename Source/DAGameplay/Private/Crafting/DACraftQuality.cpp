// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Crafting/DACraftQuality.h"
#include "Dice/DADiceSubsystem.h"
#include "Math/RandomStream.h"

int32 FDACraftQuality::DifficultyFor(const FDACraftQualityRules& Rules, int32 RequiredLevel, float CraftSeconds, int32 Override)
{
	const int32 Lowest = FMath::Max(1, Rules.MinDifficulty);
	const int32 Highest = FMath::Max(Lowest, Rules.MaxDifficulty);
	const float Formula = Rules.BaseDifficulty
		+ Rules.DifficultyPerRequiredLevel * static_cast<float>(FMath::Max(0, RequiredLevel))
		+ Rules.DifficultyPerCraftSecond * FMath::Max(0.f, CraftSeconds);
	return FMath::Clamp(Override > 0 ? Override : FMath::RoundToInt32(Formula), Lowest, Highest);
}

int32 FDACraftQuality::ModifierFor(const FDACraftQualityRules& Rules, float EffectiveSkillLevel, int32 StationBonus)
{
	// The nudge keeps level 70 x 0.1 at 7 when the level arrives as 69.99999.
	return FMath::FloorToInt32(Rules.BaseBonus + Rules.BonusPerSkillLevel * EffectiveSkillLevel + 0.001f) + StationBonus;
}

EDACraftQualityTier FDACraftQuality::TierFor(const FDACraftQualityRules& Rules, int32 NaturalRoll, const FDACraftQualityCheck& Check)
{
	if (Rules.bNaturalOneIsCrude && NaturalRoll <= 1)
	{
		return EDACraftQualityTier::Crude;
	}
	const int32 Margin = NaturalRoll + Check.Modifier - Check.Difficulty;
	if ((Rules.bNaturalTwentyIsMasterwork && NaturalRoll >= 20) || (Margin >= 0 && Margin >= Rules.MasterworkMargin))
	{
		return EDACraftQualityTier::Masterwork;
	}
	if (Margin < 0)
	{
		return EDACraftQualityTier::Crude;
	}
	return Margin >= Rules.FineMargin ? EDACraftQualityTier::Fine : EDACraftQualityTier::Standard;
}

FDACraftQualityOdds FDACraftQuality::OddsFor(const FDACraftQualityRules& Rules, const FDACraftQualityCheck& Check)
{
	constexpr float PerFace = 1.f / 20.f;
	int32 Faces[4] = {0, 0, 0, 0};
	for (int32 Face = 1; Face <= 20; ++Face)
	{
		++Faces[static_cast<int32>(TierFor(Rules, Face, Check))];
	}
	FDACraftQualityOdds Odds;
	Odds.Crude = Faces[static_cast<int32>(EDACraftQualityTier::Crude)] * PerFace;
	Odds.Standard = Faces[static_cast<int32>(EDACraftQualityTier::Standard)] * PerFace;
	Odds.Fine = Faces[static_cast<int32>(EDACraftQualityTier::Fine)] * PerFace;
	Odds.Masterwork = Faces[static_cast<int32>(EDACraftQualityTier::Masterwork)] * PerFace;
	return Odds;
}

FDACraftQualityRoll FDACraftQuality::Roll(const FDACraftQualityRules& Rules, const FDACraftQualityCheck& Check, FRandomStream* Stream)
{
	FDACraftQualityRoll Out;
	Out.Check = Check;
	Out.NaturalRoll = UDADiceSubsystem::RollD20(Check.Modifier, Check.Difficulty, EDADiceRollMode::Normal, TEXT("CraftQuality"), Stream).RawD20;
	Out.Tier = TierFor(Rules, Out.NaturalRoll, Check);
	return Out;
}

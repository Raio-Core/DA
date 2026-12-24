// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DANpcJustice.h"

EDAFactKind FDANpcJustice::FactKindFor(EDACrimeKind Kind)
{
	switch (Kind)
	{
	case EDACrimeKind::Murder:  return EDAFactKind::Killed;
	case EDACrimeKind::Assault: return EDAFactKind::Assaulted;
	case EDACrimeKind::Theft:   return EDAFactKind::Robbed;
	default:                    return EDAFactKind::None;
	}
}

EDAFactKind FDANpcJustice::FactKindForSentence(EDASentenceKind Kind)
{
	switch (Kind)
	{
	case EDASentenceKind::Jail:   return EDAFactKind::Jailed;
	case EDASentenceKind::Prison: return EDAFactKind::Imprisoned;
	default:                      return EDAFactKind::None;
	}
}

FDAPickpocketOutcome FDANpcJustice::Pickpocket(int64 NpcCoins, float NoticeRoll, const FDAPickpocketRules& Rules)
{
	FDAPickpocketOutcome Outcome;
	if (!Rules.bEnabled || NpcCoins <= 0)
	{
		return Outcome;
	}
	if (!FMath::IsFinite(NoticeRoll) || NoticeRoll < FMath::Clamp(Rules.NoticeChance, 0.f, 1.f))
	{
		Outcome.bNoticed = true;
		return Outcome;
	}
	const double Share = static_cast<double>(NpcCoins) * FMath::Clamp(static_cast<double>(Rules.ShareOfPurse), 0.0, 1.0);
	const int64 Wanted = FMath::Max<int64>(1, static_cast<int64>(FMath::FloorToDouble(Share)));
	Outcome.Taken = FMath::Min<int64>(FMath::Min<int64>(Wanted, NpcCoins), FMath::Max<int64>(1, Rules.MaxCoins));
	return Outcome;
}

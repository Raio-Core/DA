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

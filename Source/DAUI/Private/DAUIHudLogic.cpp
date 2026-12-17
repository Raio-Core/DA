// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUIHudLogic.h"

namespace DAUIHudLogic
{
	float Fraction(float Current, float Max)
	{
		if (!(Max > 0.f) || FMath::IsNaN(Current))
		{
			return 0.f;
		}
		return FMath::Clamp(Current / Max, 0.f, 1.f);
	}

	EDodgeState ResolveDodgeState(bool bInvulnerable, bool bDodging)
	{
		if (bInvulnerable)
		{
			return EDodgeState::Invulnerable;
		}
		return bDodging ? EDodgeState::Dodging : EDodgeState::Ready;
	}
}

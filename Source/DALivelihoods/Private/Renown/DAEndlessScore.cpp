// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Renown/DAEndlessScore.h"

float FDAEndlessScoreCurve::Apply(float Score, float Delta) const
{
	if (!FMath::IsFinite(Score) || !FMath::IsFinite(Delta) || Delta == 0.f)
	{
		return Score;
	}
	// Work on the side Delta pushes towards, so that is always "up".
	const double Sign = Delta > 0.f ? 1.0 : -1.0;
	const double Start = Score * Sign;
	const double Full = FMath::Max(0.0, static_cast<double>(FullGainUpTo));
	const double Half = FMath::Max(1.0, static_cast<double>(HalfGainAfter));
	const double Straight = Start + FMath::Abs(static_cast<double>(Delta));
	if (Straight <= Full)
	{
		return static_cast<float>(Straight * Sign);
	}

	// A point is worth Half / (Half + Past) at Past beyond Full, so reaching Past costs Past + Past^2 / (2 Half) points.
	// Add what is left of Delta to the points already spent, and turn that back into a distance.
	const double Past = FMath::Max(0.0, Start - Full);
	const double Spent = Past + Past * Past / (2.0 * Half) + (Straight - FMath::Max(Start, Full));
	const double NewPast = FMath::Sqrt(Half * Half + 2.0 * Half * Spent) - Half;
	return static_cast<float>((Full + NewPast) * Sign);
}

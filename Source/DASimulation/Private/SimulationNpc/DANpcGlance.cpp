// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "SimulationNpc/DANpcGlance.h"

namespace DANpcGlancePrivate
{
	const FDANpcGlanceCandidate* FindKey(TConstArrayView<FDANpcGlanceCandidate> Candidates, int32 Key)
	{
		if (Key == INDEX_NONE)
		{
			return nullptr;
		}
		for (const FDANpcGlanceCandidate& Candidate : Candidates)
		{
			if (Candidate.Key == Key)
			{
				return &Candidate;
			}
		}
		return nullptr;
	}

	/** Still worth looking at: close enough (a little slack so walking off the edge doesn't snap) and within reach. */
	bool CanKeepLooking(const FDANpcGlanceCandidate* Candidate, const FDANpcGlanceSettings& Settings, float YawScale)
	{
		return Candidate && Candidate->Distance <= Settings.NoticeRange * 1.25f && FDALookAtMath::CanReach(Candidate->Angles, Settings.Look, YawScale);
	}
}

float FDANpcGlance::RandomRange(FDANpcGlanceState& State, float Min, float Max)
{
	State.Roll = State.Roll * 1664525u + 1013904223u;
	const float Unit = static_cast<float>((State.Roll >> 8) & 0xFFFF) / 65535.f;
	return Min + (FMath::Max(Min, Max) - Min) * Unit;
}

void FDANpcGlance::Force(FDANpcGlanceState& State, int32 Key, double Now, float Seconds)
{
	if (Key == INDEX_NONE || Seconds <= 0.f)
	{
		return;
	}
	State.ForcedKey = Key;
	State.ForcedUntil = Now + Seconds;
}

int32 FDANpcGlance::Update(FDANpcGlanceState& State, TConstArrayView<FDANpcGlanceCandidate> Candidates, double Now, const FDANpcGlanceSettings& Settings, float YawScale)
{
	using namespace DANpcGlancePrivate;
	if (!Settings.bEnabled)
	{
		State.TargetKey = INDEX_NONE;
		State.ForcedKey = INDEX_NONE;
		return INDEX_NONE;
	}

	// A greeting holds the gaze while it lasts.
	if (State.ForcedKey != INDEX_NONE)
	{
		if (Now < State.ForcedUntil && CanKeepLooking(FindKey(Candidates, State.ForcedKey), Settings, YawScale))
		{
			State.TargetKey = State.ForcedKey;
			State.LookUntil = State.ForcedUntil;
			return State.ForcedKey;
		}
		State.ForcedKey = INDEX_NONE;
		if (State.TargetKey != INDEX_NONE)
		{
			// The greeting's look counts as the glance: look away and rest before the next one.
			State.TargetKey = INDEX_NONE;
			State.CooldownUntil = Now + RandomRange(State, Settings.MinCooldownSeconds, Settings.MaxCooldownSeconds);
			return INDEX_NONE;
		}
	}

	if (State.TargetKey != INDEX_NONE)
	{
		if (Now < State.LookUntil && CanKeepLooking(FindKey(Candidates, State.TargetKey), Settings, YawScale))
		{
			return State.TargetKey;
		}
		State.TargetKey = INDEX_NONE;
		State.CooldownUntil = Now + RandomRange(State, Settings.MinCooldownSeconds, Settings.MaxCooldownSeconds);
		return INDEX_NONE;
	}

	if (Now < State.CooldownUntil)
	{
		return INDEX_NONE;
	}

	const FDANpcGlanceCandidate* Best = nullptr;
	for (const FDANpcGlanceCandidate& Candidate : Candidates)
	{
		if (Candidate.Key == INDEX_NONE || Candidate.Distance > Settings.NoticeRange
			|| FMath::Abs(Candidate.Angles.Yaw) > Settings.NoticeHalfAngle || !FDALookAtMath::CanReach(Candidate.Angles, Settings.Look, YawScale))
		{
			continue;
		}
		if (!Best || Candidate.Distance < Best->Distance || (Candidate.Distance == Best->Distance && Candidate.Key < Best->Key))
		{
			Best = &Candidate;
		}
	}
	if (!Best)
	{
		return INDEX_NONE;
	}
	State.TargetKey = Best->Key;
	State.LookUntil = Now + RandomRange(State, Settings.MinGlanceSeconds, Settings.MaxGlanceSeconds);
	return State.TargetKey;
}

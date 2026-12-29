// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "SimulationNpc/DANpcGreeting.h"

namespace DANpcGreetingPrivate
{
	constexpr double SimSecondsPerHour = 3600.0;

	bool IsKin(const FDANpcFamily& Family, FDANpcId Other)
	{
		if (!Other.IsValid())
		{
			return false;
		}
		return Family.Parents.Contains(Other) || Family.Spouse == Other || Family.FormerSpouses.Contains(Other)
			|| Family.Children.Contains(Other) || Family.Siblings.Contains(Other);
	}

	float WeightOf(EDAFactKind Kind, const FDANpcGreetingTuning& Tuning)
	{
		switch (Kind)
		{
		case EDAFactKind::Killed:    return Tuning.KilledWeight;
		case EDAFactKind::Assaulted: return Tuning.AssaultedWeight;
		case EDAFactKind::Robbed:    return Tuning.RobbedWeight;
		case EDAFactKind::Helped:    return Tuning.HelpedWeight;
		case EDAFactKind::Traded:    return Tuning.TradedWeight;
		case EDAFactKind::Jailed:    return Tuning.JailedWeight;
		case EDAFactKind::Imprisoned: return Tuning.ImprisonedWeight;
		case EDAFactKind::Abandoned: return Tuning.AbandonedWeight;
		case EDAFactKind::Profiteered: return Tuning.ProfiteeredWeight;
		default:                     return 0.f;
		}
	}

	bool IsHarm(EDAFactKind Kind)
	{
		return Kind == EDAFactKind::Killed || Kind == EDAFactKind::Assaulted || Kind == EDAFactKind::Robbed;
	}

	uint32 Mix(uint64 X)
	{
		// SplitMix64 finaliser: small changes in the input spread over every bit.
		X += 0x9E3779B97F4A7C15ull;
		X = (X ^ (X >> 30)) * 0xBF58476D1CE4E5B9ull;
		X = (X ^ (X >> 27)) * 0x94D049BB133111EBull;
		X ^= X >> 31;
		return static_cast<uint32>(X ^ (X >> 32));
	}
}

bool FDANpcGreetCooldowns::CanGreet(int64 PlayerKey, double Now) const
{
	if (Now < NextAnyTime)
	{
		return false;
	}
	for (const TPair<int64, double>& Entry : Recent)
	{
		if (Entry.Key == PlayerKey && Now < Entry.Value)
		{
			return false;
		}
	}
	return true;
}

void FDANpcGreetCooldowns::Note(int64 PlayerKey, double Now, bool bGreeted, const FDANpcGreetingTuning& Tuning)
{
	if (bGreeted)
	{
		NextAnyTime = Now + Tuning.NpcCooldownSeconds;
	}
	const double Until = Now + Tuning.PerPlayerCooldownSeconds;
	Recent.RemoveAll([PlayerKey, Now](const TPair<int64, double>& Entry) { return Entry.Key == PlayerKey || Entry.Value <= Now; });
	Recent.Add(TPair<int64, double>(PlayerKey, Until));
	// Keep the newest few: the oldest entry is always first, since every entry gets the same cooldown.
	const int32 Cap = FMath::Max(1, Tuning.RememberedPlayers);
	while (Recent.Num() > Cap)
	{
		Recent.RemoveAt(0);
	}
}

FDANpcPlayerOpinion FDANpcGreetingRules::OpinionOf(const FDANpcRecord& Npc, const FDAPersonRef& Player, const FDANpcGreetingTuning& Tuning)
{
	using namespace DANpcGreetingPrivate;
	FDANpcPlayerOpinion Opinion;
	if (!Player.IsPlayer())
	{
		return Opinion;
	}
	const FDAPersonRef Self = FDAPersonRef::FromNpc(Npc.Id);
	for (const FDANpcMemory& Memory : Npc.Memories)
	{
		if (!Memory.BelievesActor(Player))
		{
			continue;
		}
		Opinion.bKnown = true;
		if (Memory.Confidence < Tuning.MinConfidence)
		{
			continue;
		}
		float Multiplier = 1.f;
		bool bCloseToHome = false;
		if (Memory.bKnowsTarget && Memory.Fact.Target.IsValid())
		{
			if (Memory.Fact.Target == Self)
			{
				Multiplier = Tuning.SelfMultiplier;
				bCloseToHome = true;
			}
			else if (IsKin(Npc.Family, Memory.Fact.Target.AsNpc()))
			{
				Multiplier = Tuning.KinMultiplier;
				bCloseToHome = true;
			}
		}
		Opinion.Score += WeightOf(Memory.Fact.Kind, Tuning) * Memory.Confidence * Memory.Salience * Multiplier;
		Opinion.bHarmedSelfOrKin |= bCloseToHome && IsHarm(Memory.Fact.Kind);
		Opinion.bBelievesKiller |= Memory.Fact.Kind == EDAFactKind::Killed && Memory.Fact.Target.IsValid();
		Opinion.bBelievesViolent |= Memory.Fact.Kind == EDAFactKind::Assaulted;
		Opinion.bBelievesThief |= Memory.Fact.Kind == EDAFactKind::Robbed;
		Opinion.bBelievesServedTime |= Memory.Fact.Kind == EDAFactKind::Jailed || Memory.Fact.Kind == EDAFactKind::Imprisoned;
	}
	return Opinion;
}

bool FDANpcGreetingRules::IsGrieving(const FDANpcRecord& Npc, double NowSimSeconds, const FDANpcGreetingTuning& Tuning)
{
	using namespace DANpcGreetingPrivate;
	const double Window = static_cast<double>(Tuning.GriefSimHours) * SimSecondsPerHour;
	for (const FDANpcMemory& Memory : Npc.Memories)
	{
		const bool bDeath = Memory.Fact.Kind == EDAFactKind::Died || Memory.Fact.Kind == EDAFactKind::Killed;
		if (!bDeath || Memory.Salience < Tuning.GriefMinSalience || NowSimSeconds - Memory.LearnedSimTime > Window || NowSimSeconds < Memory.LearnedSimTime)
		{
			continue;
		}
		// A Family memory is a relative's death by definition; otherwise check who died.
		const bool bRelative = Memory.Source == EDAMemorySource::Family
			|| (Memory.bKnowsTarget && IsKin(Npc.Family, Memory.Fact.Target.AsNpc()));
		if (bRelative)
		{
			return true;
		}
	}
	return false;
}

EDANpcGreeting FDANpcGreetingRules::ChooseKind(const FDANpcGreetingContext& Context, const FDANpcGreetingTuning& Tuning, float NodRoll)
{
	const float Score = Context.Opinion.Score;
	const bool bUnsafe = Context.Needs.Safety < Tuning.FearfulSafetyBelow;
	if (Score <= Tuning.HostileBelow || (Context.Opinion.bHarmedSelfOrKin && Score <= Tuning.WaryBelow))
	{
		return bUnsafe ? EDANpcGreeting::Fearful : EDANpcGreeting::Hostile;
	}
	if (RefusesToTalk(Context.Opinion, Tuning))
	{
		return bUnsafe ? EDANpcGreeting::Fearful : EDANpcGreeting::Shunning;
	}
	if (Context.Infamy >= Tuning.FearfulFromTier || (Context.Opinion.bBelievesKiller && Score < Tuning.WarmAbove))
	{
		return EDANpcGreeting::Fearful;
	}
	if (Score <= Tuning.WaryBelow || Context.Infamy >= Tuning.WaryFromTier || Context.Opinion.bBelievesViolent)
	{
		// A known thief who isn't feared is watched rather than warned off.
		return Context.Opinion.bBelievesThief && !Context.Opinion.bBelievesViolent && Context.Infamy < Tuning.WaryFromTier
			? EDANpcGreeting::Watchful : EDANpcGreeting::Wary;
	}
	if (Context.Opinion.bBelievesThief)
	{
		return EDANpcGreeting::Watchful;
	}
	if (Context.Opinion.bBelievesServedTime && Score < Tuning.WarmAbove)
	{
		return EDANpcGreeting::Released;
	}
	if (Context.bGrieving)
	{
		return EDANpcGreeting::Grieving;
	}
	if (Score >= Tuning.GratefulAbove)
	{
		return EDANpcGreeting::Grateful;
	}
	if (Context.Needs.Hunger < Tuning.HungryBelow)
	{
		return EDANpcGreeting::Hungry;
	}
	if (Context.Needs.Rest < Tuning.WearyBelow || Context.Action == EDANpcAction::Resting)
	{
		return EDANpcGreeting::Weary;
	}
	if (Score >= Tuning.WarmAbove)
	{
		return EDANpcGreeting::Warm;
	}
	return NodRoll < Tuning.NodOnlyChance ? EDANpcGreeting::Nod : EDANpcGreeting::Friendly;
}

FDANpcGreetingChoice FDANpcGreetingRules::Choose(const FDANpcGreetingContext& Context, const FDANpcGreetingTuning& Tuning, uint32 Seed)
{
	using namespace DANpcGreetingPrivate;
	const uint32 NodBits = Mix(static_cast<uint64>(Seed) * 2u + 1u);
	const float NodRoll = static_cast<float>(NodBits & 0xFFFF) / 65536.f;
	FDANpcGreetingChoice Choice;
	Choice.Kind = ChooseKind(Context, Tuning, NodRoll);
	const int32 Lines = NumLines(Choice.Kind);
	Choice.Line = Lines > 0 ? static_cast<uint8>(Mix(static_cast<uint64>(Seed) * 2u) % static_cast<uint32>(Lines)) : 0;
	return Choice;
}

int32 FDANpcGreetingRules::NumLines(EDANpcGreeting Kind)
{
	switch (Kind)
	{
	case EDANpcGreeting::Friendly:
	case EDANpcGreeting::Warm:
	case EDANpcGreeting::Grateful:
	case EDANpcGreeting::Weary:
	case EDANpcGreeting::Hungry:
	case EDANpcGreeting::Grieving:
	case EDANpcGreeting::Wary:
	case EDANpcGreeting::Fearful:
	case EDANpcGreeting::Hostile:
	case EDANpcGreeting::Watchful:
	case EDANpcGreeting::Released:
	case EDANpcGreeting::Shunning:
		return 3;
	default:
		return 0;
	}
}

bool FDANpcGreetingRules::RefusesToTalk(const FDANpcPlayerOpinion& Opinion, const FDANpcGreetingTuning& Tuning)
{
	return Tuning.bShunKillers && Opinion.bBelievesKiller && Opinion.Score < Tuning.WarmAbove;
}

uint32 FDANpcGreetingRules::MakeSeed(int64 A, int64 B, int64 C)
{
	using namespace DANpcGreetingPrivate;
	uint32 Seed = Mix(static_cast<uint64>(A));
	Seed = Mix(static_cast<uint64>(Seed) ^ static_cast<uint64>(B) * 0x100000001B3ull);
	return Mix(static_cast<uint64>(Seed) ^ static_cast<uint64>(C) * 0xC2B2AE3D27D4EB4Full);
}

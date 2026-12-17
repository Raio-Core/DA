// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Battles/DABattleTypes.h"

bool FDABattleRules::AreAtWar(FName A, FName B) const
{
	if (A.IsNone() || B.IsNone() || A == B)
	{
		return false;
	}
	return Wars.ContainsByPredicate([A, B](const FDAFactionWar& War) { return (War.A == A && War.B == B) || (War.A == B && War.B == A); });
}

FDABattleRules FDABattleRules::MakeDefault()
{
	FDABattleRules Rules;
	Rules.Wars = {
		FDAFactionWar(TEXT("Faction_EmberCrown"), TEXT("Faction_SteppeHosts")),
		FDAFactionWar(TEXT("Faction_EmberCrown"), TEXT("Faction_Wyrdkin")),
		FDAFactionWar(TEXT("Faction_GreyCloister"), TEXT("Faction_Wyrdkin")),
	};
	return Rules;
}

// ---- Ledger ----

float FDAFactionLedger::GetStanding(int64 PlayerId, FName FactionId) const
{
	const TMap<FName, float>* Map = Standing.Find(PlayerId);
	const float* Value = Map ? Map->Find(FactionId) : nullptr;
	return Value ? *Value : 0.f;
}

void FDAFactionLedger::AddStanding(int64 PlayerId, FName FactionId, float Delta)
{
	if (FactionId.IsNone())
	{
		return;
	}
	float& Value = Standing.FindOrAdd(PlayerId).FindOrAdd(FactionId);
	Value = FMath::Clamp(Value + Delta, -100.f, 100.f);
}

float FDAFactionLedger::GetInfluence(FName Region, FName FactionId) const
{
	const TMap<FName, float>* Map = Influence.Find(Region);
	const float* Value = Map ? Map->Find(FactionId) : nullptr;
	return Value ? *Value : 0.f;
}

void FDAFactionLedger::AddInfluence(FName Region, FName FactionId, float Delta)
{
	if (Region.IsNone() || FactionId.IsNone())
	{
		return;
	}
	float& Value = Influence.FindOrAdd(Region).FindOrAdd(FactionId);
	Value = FMath::Clamp(Value + Delta, 0.f, 100.f);
}

float FDAFactionLedger::GetPressure(FName Region, FName FactionId, const FDABattleRules& Rules) const
{
	float Pressure = 0.f;
	if (const TMap<FName, float>* Map = Influence.Find(Region))
	{
		for (const TPair<FName, float>& Pair : *Map)
		{
			if (Rules.AreAtWar(Pair.Key, FactionId))
			{
				Pressure += Pair.Value;
			}
		}
	}
	return Pressure;
}

FName FDAFactionLedger::GetDominantFaction(FName Region) const
{
	FName Best;
	float BestValue = 0.f;
	if (const TMap<FName, float>* Map = Influence.Find(Region))
	{
		for (const TPair<FName, float>& Pair : *Map)
		{
			// Ties go to the lexically first name so the answer never depends on map order.
			if (Pair.Value > BestValue || (Pair.Value == BestValue && BestValue > 0.f && Pair.Key.LexicalLess(Best)))
			{
				Best = Pair.Key;
				BestValue = Pair.Value;
			}
		}
	}
	return Best;
}

// ---- Battle ----

float FDABattleLogic::Strength(const FDABattleSide& Side, const FDABattleRules& Rules)
{
	return Side.Fighters.Num() * Rules.SoldierStrength + Side.PlayersPresent * Rules.PlayerStrength;
}

int32 FDABattleLogic::SideOfPlayer(const FDABattle& Battle, int64 PlayerId)
{
	for (int32 Index = 0; Index < Battle.Sides.Num(); ++Index)
	{
		if (Battle.Sides[Index].Players.Contains(PlayerId))
		{
			return Index;
		}
	}
	return -1;
}

EDABattleJoinResult FDABattleLogic::CanJoin(const FDABattle& Battle, int32 Side, int64 PlayerId, float StandingWithSide, const FDABattleRules& Rules)
{
	if (!Battle.IsValidBattle() || !Battle.Sides.IsValidIndex(Side))
	{
		return EDABattleJoinResult::UnknownBattle;
	}
	if (Battle.Phase == EDABattlePhase::Over)
	{
		return EDABattleJoinResult::BattleOver;
	}
	const int32 Current = SideOfPlayer(Battle, PlayerId);
	if (Current >= 0 && Current != Side)
	{
		return EDABattleJoinResult::OtherSide;
	}
	if (StandingWithSide < Rules.MinStandingToJoin)
	{
		return EDABattleJoinResult::Distrusted;
	}
	return EDABattleJoinResult::Ok;
}

void FDABattleLogic::BeginFighting(FDABattle& Battle, const FDABattleRules& Rules)
{
	Battle.Phase = EDABattlePhase::Fighting;
	Battle.Round = 0;
	for (FDABattleSide& Side : Battle.Sides)
	{
		Side.StartFighters = Side.Fighters.Num();
	}
}

namespace
{
	int32 RollCasualties(float Inflicted, FRandomStream& Random)
	{
		const int32 Whole = FMath::FloorToInt32(Inflicted);
		return Whole + (Random.FRand() < Inflicted - Whole ? 1 : 0);
	}

	void KillSome(FDABattleSide& Side, int32 Count, FRandomStream& Random, const TSet<FDANpcId>& Protected, TArray<FDANpcId>& OutDead)
	{
		for (int32 N = 0; N < Count && Side.Fighters.Num() > 0; ++N)
		{
			TArray<int32> Pool;
			for (int32 Index = 0; Index < Side.Fighters.Num(); ++Index)
			{
				if (!Protected.Contains(Side.Fighters[Index]))
				{
					Pool.Add(Index);
				}
			}
			if (Pool.IsEmpty())
			{
				for (int32 Index = 0; Index < Side.Fighters.Num(); ++Index)
				{
					Pool.Add(Index);
				}
			}
			const int32 Pick = Pool[Random.RandHelper(Pool.Num())];
			OutDead.Add(Side.Fighters[Pick]);
			Side.Fighters.RemoveAt(Pick);
			++Side.Losses;
		}
	}
}

void FDABattleLogic::ResolveRound(FDABattle& Battle, const FDABattleRules& Rules, FRandomStream& Random, const TSet<FDANpcId>& Protected, TArray<FDANpcId>& OutDead)
{
	if (!Battle.IsValidBattle() || Battle.Phase != EDABattlePhase::Fighting)
	{
		return;
	}
	++Battle.Round;
	// Both volleys are rolled from strength before either side's losses land: blows fall at once.
	const int32 OnAttackers = RollCasualties(Strength(Battle.Sides[1], Rules) * Rules.LethalityPerRound, Random);
	const int32 OnDefenders = RollCasualties(Strength(Battle.Sides[0], Rules) * Rules.LethalityPerRound, Random);
	KillSome(Battle.Sides[0], OnAttackers, Random, Protected, OutDead);
	KillSome(Battle.Sides[1], OnDefenders, Random, Protected, OutDead);
}

int32 FDABattleLogic::CheckWinner(const FDABattle& Battle, const FDABattleRules& Rules)
{
	if (!Battle.IsValidBattle() || Battle.Phase != EDABattlePhase::Fighting)
	{
		return Battle.Winner;
	}
	float Share[2];
	for (int32 Index = 0; Index < 2; ++Index)
	{
		const FDABattleSide& Side = Battle.Sides[Index];
		Share[Index] = Side.StartFighters > 0 ? static_cast<float>(Side.Fighters.Num()) / Side.StartFighters : 0.f;
	}
	const bool bBroken0 = Share[0] < Rules.BreakBelowShare;
	const bool bBroken1 = Share[1] < Rules.BreakBelowShare;
	if (bBroken0 != bBroken1)
	{
		return bBroken0 ? 1 : 0;
	}
	if (bBroken0 || Battle.Round >= Rules.MaxRounds)
	{
		// Both broke in the same round, or time ran out: whoever kept more of their soldiers holds. Ties favour the holder.
		return Share[0] > Share[1] ? 0 : 1;
	}
	return -1;
}

void FDABattleLogic::ApplyOutcome(const FDABattle& Battle, const FDABattleRules& Rules, FDAFactionLedger& Ledger)
{
	if (!Battle.IsValidBattle() || (Battle.Winner != 0 && Battle.Winner != 1))
	{
		return;
	}
	for (int32 Index = 0; Index < 2; ++Index)
	{
		const FDABattleSide& Side = Battle.Sides[Index];
		const FName Enemy = Battle.Sides[1 - Index].FactionId;
		const bool bWon = Index == Battle.Winner;
		for (const int64 PlayerId : Side.Players)
		{
			Ledger.AddStanding(PlayerId, Side.FactionId, bWon ? Rules.StandingForWin : Rules.StandingForLoss);
			Ledger.AddStanding(PlayerId, Enemy, -Rules.StandingLostWithEnemy);
		}
		Ledger.AddInfluence(Battle.Region, Side.FactionId, bWon ? Rules.InfluenceForWin : -Rules.InfluenceLostByLoser);
	}
}

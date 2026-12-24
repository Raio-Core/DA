// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Territory/DATerritoryMap.h"

namespace DATerritoryMapPrivate
{
	constexpr int64 SecondsPerDay = 24 * 3600;
	/** Most upkeep intervals one Advance catches up on, so a long server outage can't loop for ages. */
	constexpr int32 MaxUpkeepCatchUp = 64;
	constexpr float ProgressSnap = 1.e-4f;

	int64 FloorDiv(int64 A, int64 B)
	{
		const int64 Q = A / B;
		return (A % B != 0 && ((A < 0) != (B < 0))) ? Q - 1 : Q;
	}
}

// ---- Rules ----

bool FDATerritoryRules::Validate(FString& OutError) const
{
	if (MinMembersToClaim < 1 || MinMembersToDeclare < 1 || MaxTerritoriesPerGuild < 1 || MaxSiegesPerAttacker < 1 || MaxMissedUpkeep < 1)
	{
		OutError = TEXT("Member, territory, siege and upkeep limits must be at least 1");
		return false;
	}
	if (UpkeepIntervalSeconds < 60 || WindowDurationSeconds < 600)
	{
		OutError = TEXT("Upkeep interval must be at least a minute and the window at least ten minutes");
		return false;
	}
	if (WindowDurationSeconds >= (WindowCycle == EDASiegeWindowCycle::Daily ? DATerritoryMapPrivate::SecondsPerDay : FDATerritoryMap::SecondsPerWeek))
	{
		OutError = TEXT("A siege window must be shorter than the time between two windows");
		return false;
	}
	if (MinNoticeSeconds < 0 || RedeclareCooldownSeconds < 0 || WindowChangeCooldownSeconds < 0 || ClaimProtectionSeconds < 0
		|| CaptureProtectionSeconds < 0 || DefenceProtectionSeconds < 0)
	{
		OutError = TEXT("Times can't be negative");
		return false;
	}
	if (!(CaptureSeconds >= 1.f) || !(DefenderRecaptureMultiplier >= 0.f) || !(HoldAllSecondsToWin >= 0.f) || !(MaxObjectiveStepSeconds > 0.f))
	{
		OutError = TEXT("Capture timings are out of range");
		return false;
	}
	if (HoldAllSecondsToWin >= float(WindowDurationSeconds))
	{
		OutError = TEXT("Attackers could never hold every objective long enough inside one window");
		return false;
	}
	return true;
}

// ---- Time ----

int32 FDATerritoryMap::HourOfWeek(int64 UnixSeconds)
{
	using namespace DATerritoryMapPrivate;
	const int64 Days = FloorDiv(UnixSeconds, SecondsPerDay);
	const int64 Weekday = ((Days + 3) % 7 + 7) % 7; // 1970-01-01 was a Thursday (Monday = 0).
	const int64 SecondOfDay = UnixSeconds - Days * SecondsPerDay;
	return int32(Weekday * 24 + SecondOfDay / SecondsPerHour);
}

int64 FDATerritoryMap::NextWindowStart(int64 UnixSeconds, int32 WindowHourOfWeek, EDASiegeWindowCycle Cycle)
{
	using namespace DATerritoryMapPrivate;
	const int32 Hour = FMath::Clamp(WindowHourOfWeek, 0, 167);
	const int64 Days = FloorDiv(UnixSeconds, SecondsPerDay);
	if (Cycle == EDASiegeWindowCycle::Daily)
	{
		const int64 Today = Days * SecondsPerDay + int64(Hour % 24) * SecondsPerHour;
		return Today < UnixSeconds ? Today + SecondsPerDay : Today;
	}
	const int64 Weekday = ((Days + 3) % 7 + 7) % 7;
	const int64 WeekStart = (Days - Weekday) * SecondsPerDay;
	int64 Start = WeekStart + int64(Hour) * SecondsPerHour;
	if (Start < UnixSeconds)
	{
		Start += SecondsPerWeek;
	}
	return Start;
}

// ---- Setup ----

bool FDATerritoryMap::RegisterTerritory(const FDATerritoryDefinitionData& Definition)
{
	if (Definition.TerritoryId.IsNone())
	{
		return false;
	}
	if (FDATerritoryState* Existing = Territories.Find(Definition.TerritoryId))
	{
		Existing->Definition = Definition;
		return true;
	}
	FDATerritoryState State;
	State.Definition = Definition;
	State.WindowHourOfWeek = FMath::Clamp(Definition.DefaultWindowHourOfWeek, 0, 167);
	Territories.Add(Definition.TerritoryId, State);
	return true;
}

// ---- Queries ----

FDAGuildId FDATerritoryMap::GetOwner(FName TerritoryId) const
{
	const FDATerritoryState* Territory = Territories.Find(TerritoryId);
	return Territory ? Territory->Owner : FDAGuildId();
}

int32 FDATerritoryMap::CountTerritoriesOf(const FDAGuildId& Guild) const
{
	int32 Count = 0;
	for (const auto& Pair : Territories)
	{
		Count += (Guild.IsValid() && Pair.Value.Owner == Guild) ? 1 : 0;
	}
	return Count;
}

int32 FDATerritoryMap::CountOpenSiegesAttackedBy(const FDAGuildId& Guild) const
{
	int32 Count = 0;
	for (const auto& Pair : Sieges)
	{
		Count += (Pair.Value.IsOpen() && Guild.IsValid() && Pair.Value.Attacker == Guild) ? 1 : 0;
	}
	return Count;
}

bool FDATerritoryMap::IsSiegeLocked(const FDAGuildId& Guild) const
{
	for (const auto& Pair : Sieges)
	{
		if (Pair.Value.IsOpen() && Pair.Value.Involves(Guild))
		{
			return true;
		}
	}
	return false;
}

const FDASiege* FDATerritoryMap::FindActiveSiegeAt(FName TerritoryId) const
{
	const FDATerritoryState* Territory = Territories.Find(TerritoryId);
	const FDASiege* Siege = (Territory && Territory->SiegeId != 0) ? Sieges.Find(Territory->SiegeId) : nullptr;
	return (Siege && Siege->Phase == EDASiegePhase::Active) ? Siege : nullptr;
}

EDASiegeSide FDATerritoryMap::GetSiegeSide(const FDASiege& Siege, const FDAPlayerKey& Player, const FDAGuildRoster& Roster) const
{
	const FDAGuildId Guild = Roster.GetGuildOf(Player);
	if (!Guild.IsValid() || !Siege.Involves(Guild))
	{
		return EDASiegeSide::None;
	}
	const FDAGuild* GuildData = Roster.FindGuild(Guild);
	const FDAGuildMember* Member = GuildData ? GuildData->FindMember(Player) : nullptr;
	// Joining after the declaration doesn't make you a fighter: no recruiting mercenaries into a siege mid-week.
	if (!Member || Member->JoinedAt > Siege.DeclaredAt)
	{
		return EDASiegeSide::None;
	}
	return Guild == Siege.Attacker ? EDASiegeSide::Attacker : EDASiegeSide::Defender;
}

bool FDATerritoryMap::IsSanctionedKill(const FDAPlayerKey& Killer, const FDAPlayerKey& Victim, FName TerritoryId, const FDAGuildRoster& Roster) const
{
	if (!Killer.IsValid() || !Victim.IsValid() || Killer == Victim)
	{
		return false;
	}
	const FDASiege* Siege = FindActiveSiegeAt(TerritoryId);
	if (!Siege)
	{
		return false;
	}
	const EDASiegeSide KillerSide = GetSiegeSide(*Siege, Killer, Roster);
	const EDASiegeSide VictimSide = GetSiegeSide(*Siege, Victim, Roster);
	return KillerSide != EDASiegeSide::None && VictimSide != EDASiegeSide::None && KillerSide != VictimSide;
}

// ---- Owner actions ----

EDATerritoryResult FDATerritoryMap::Claim(const FDAPlayerKey& Player, FName TerritoryId, int64 Now, FDAGuildRoster& Roster,
	const FDAGuildRules& GuildRules, const FDATerritoryRules& Rules, TArray<FDATerritoryEvent>* OutEvents)
{
	FDATerritoryState* Territory = Territories.Find(TerritoryId);
	if (!Territory)
	{
		return EDATerritoryResult::UnknownTerritory;
	}
	if (Territory->Definition.ZoneTier == EDAZoneRiskTier::Safe && !Rules.bAllowSafeZoneClaims)
	{
		return EDATerritoryResult::SafeZone;
	}
	if (Territory->IsOwned())
	{
		return EDATerritoryResult::AlreadyOwned;
	}
	const FDAGuildId GuildId = Roster.GetGuildOf(Player);
	const FDAGuild* Guild = GuildId.IsValid() ? Roster.FindGuild(GuildId) : nullptr;
	if (!Guild)
	{
		return EDATerritoryResult::NotInGuild;
	}
	if (!Roster.HasRank(Player, GuildId, GuildRules.ClaimTerritoryRank))
	{
		return EDATerritoryResult::RankTooLow;
	}
	if (Guild->NumMembers() < Rules.MinMembersToClaim)
	{
		return EDATerritoryResult::NotEnoughMembers;
	}
	if (CountTerritoriesOf(GuildId) >= Rules.MaxTerritoriesPerGuild)
	{
		return EDATerritoryResult::TooManyTerritories;
	}
	const int64 Cost = FMath::Max<int64>(0, Territory->Definition.ClaimCost);
	if (Roster.TakeFromTreasury(GuildId, Cost) != EDAGuildResult::Ok)
	{
		return EDATerritoryResult::NotEnoughTreasury;
	}

	Territory->Owner = GuildId;
	Territory->HeldSince = Now;
	Territory->ProtectedUntil = Now + Rules.ClaimProtectionSeconds;
	Territory->NextUpkeepAt = Now + Rules.UpkeepIntervalSeconds;
	Territory->MissedUpkeep = 0;
	Territory->WindowHourOfWeek = FMath::Clamp(Territory->Definition.DefaultWindowHourOfWeek, 0, 167);
	Territory->WindowChangedAt = 0;
	Emit(OutEvents, EDATerritoryEventType::Claimed, TerritoryId, GuildId, FDAGuildId(), 0, Cost);
	return EDATerritoryResult::Ok;
}

EDATerritoryResult FDATerritoryMap::Release(const FDAPlayerKey& Player, FName TerritoryId, int64 Now, const FDAGuildRoster& Roster,
	const FDAGuildRules& GuildRules, TArray<FDATerritoryEvent>* OutEvents)
{
	FDATerritoryState* Territory = Territories.Find(TerritoryId);
	if (!Territory)
	{
		return EDATerritoryResult::UnknownTerritory;
	}
	const FDAGuildId GuildId = Roster.GetGuildOf(Player);
	if (!GuildId.IsValid())
	{
		return EDATerritoryResult::NotInGuild;
	}
	if (Territory->Owner != GuildId)
	{
		return EDATerritoryResult::NotOwner;
	}
	if (!Roster.HasRank(Player, GuildId, GuildRules.ReleaseTerritoryRank))
	{
		return EDATerritoryResult::RankTooLow;
	}
	const FDASiege* Siege = Territory->SiegeId != 0 ? Sieges.Find(Territory->SiegeId) : nullptr;
	if (Siege && Siege->IsOpen())
	{
		return EDATerritoryResult::SiegePending;
	}
	ReleaseTerritory(*Territory, EDATerritoryEventType::Released, OutEvents);
	return EDATerritoryResult::Ok;
}

EDATerritoryResult FDATerritoryMap::SetSiegeWindow(const FDAPlayerKey& Player, FName TerritoryId, int32 WindowHourOfWeek, int64 Now,
	const FDAGuildRoster& Roster, const FDAGuildRules& GuildRules, const FDATerritoryRules& Rules, TArray<FDATerritoryEvent>* OutEvents)
{
	FDATerritoryState* Territory = Territories.Find(TerritoryId);
	if (!Territory)
	{
		return EDATerritoryResult::UnknownTerritory;
	}
	const FDAGuildId GuildId = Roster.GetGuildOf(Player);
	if (!GuildId.IsValid())
	{
		return EDATerritoryResult::NotInGuild;
	}
	if (Territory->Owner != GuildId)
	{
		return EDATerritoryResult::NotOwner;
	}
	if (!Roster.HasRank(Player, GuildId, GuildRules.SetSiegeWindowRank))
	{
		return EDATerritoryResult::RankTooLow;
	}
	if (WindowHourOfWeek < 0 || WindowHourOfWeek > 167)
	{
		return EDATerritoryResult::InvalidWindow;
	}
	if (Territory->WindowChangedAt != 0 && Now < Territory->WindowChangedAt + Rules.WindowChangeCooldownSeconds)
	{
		return EDATerritoryResult::WindowCooldown;
	}
	Territory->WindowHourOfWeek = WindowHourOfWeek;
	Territory->WindowChangedAt = Now;
	Emit(OutEvents, EDATerritoryEventType::WindowChanged, TerritoryId, GuildId);
	return EDATerritoryResult::Ok;
}

// ---- Sieges ----

EDATerritoryResult FDATerritoryMap::CanDeclareSiege(const FDAPlayerKey& Player, FName TerritoryId, int64 Now, const FDAGuildRoster& Roster,
	const FDAGuildRules& GuildRules, const FDATerritoryRules& Rules) const
{
	const FDATerritoryState* Territory = Territories.Find(TerritoryId);
	if (!Territory)
	{
		return EDATerritoryResult::UnknownTerritory;
	}
	if (!Territory->IsOwned())
	{
		return EDATerritoryResult::Unowned;
	}
	const FDAGuildId Attacker = Roster.GetGuildOf(Player);
	const FDAGuild* AttackerGuild = Attacker.IsValid() ? Roster.FindGuild(Attacker) : nullptr;
	if (!AttackerGuild)
	{
		return EDATerritoryResult::NotInGuild;
	}
	if (Territory->Owner == Attacker)
	{
		return EDATerritoryResult::OwnGuild;
	}
	if (!Roster.HasRank(Player, Attacker, GuildRules.DeclareSiegeRank))
	{
		return EDATerritoryResult::RankTooLow;
	}
	const FDASiege* Existing = Territory->SiegeId != 0 ? Sieges.Find(Territory->SiegeId) : nullptr;
	if (Existing && Existing->IsOpen())
	{
		return EDATerritoryResult::SiegePending;
	}
	if (Now < Territory->ProtectedUntil)
	{
		return EDATerritoryResult::Protected;
	}
	if (CountOpenSiegesAttackedBy(Attacker) >= Rules.MaxSiegesPerAttacker)
	{
		return EDATerritoryResult::TooManySieges;
	}
	if (AttackerGuild->NumMembers() < Rules.MinMembersToDeclare)
	{
		return EDATerritoryResult::NotEnoughMembers;
	}
	// A guild that couldn't hold the territory if it won may not attack it.
	if (CountTerritoriesOf(Attacker) >= Rules.MaxTerritoriesPerGuild)
	{
		return EDATerritoryResult::TooManyTerritories;
	}
	for (const FFailedSiege& Failed : FailedSieges)
	{
		if (Failed.Attacker == Attacker && Failed.TerritoryId == TerritoryId && Now < Failed.EndedAt + Rules.RedeclareCooldownSeconds)
		{
			return EDATerritoryResult::RedeclareCooldown;
		}
	}
	if (AttackerGuild->Treasury < FMath::Max<int64>(0, Territory->Definition.DeclarationCost))
	{
		return EDATerritoryResult::NotEnoughTreasury;
	}
	return EDATerritoryResult::Ok;
}

EDATerritoryResult FDATerritoryMap::DeclareSiege(const FDAPlayerKey& Player, FName TerritoryId, int64 Now, FDAGuildRoster& Roster,
	const FDAGuildRules& GuildRules, const FDATerritoryRules& Rules, int64* OutSiegeId, TArray<FDATerritoryEvent>* OutEvents)
{
	const EDATerritoryResult Check = CanDeclareSiege(Player, TerritoryId, Now, Roster, GuildRules, Rules);
	if (Check != EDATerritoryResult::Ok)
	{
		return Check;
	}
	FDATerritoryState& Territory = *Territories.Find(TerritoryId);
	const FDAGuildId Attacker = Roster.GetGuildOf(Player);
	const int64 Cost = FMath::Max<int64>(0, Territory.Definition.DeclarationCost);
	if (Roster.TakeFromTreasury(Attacker, Cost) != EDAGuildResult::Ok)
	{
		return EDATerritoryResult::NotEnoughTreasury;
	}

	FDASiege Siege;
	Siege.Id = NextSiegeId++;
	Siege.TerritoryId = TerritoryId;
	Siege.Attacker = Attacker;
	Siege.Defender = Territory.Owner;
	Siege.DeclaredBy = Player;
	Siege.DeclaredAt = Now;
	Siege.StartsAt = NextWindowStart(Now + Rules.MinNoticeSeconds, Territory.WindowHourOfWeek, Rules.WindowCycle);
	Siege.EndsAt = Siege.StartsAt + Rules.WindowDurationSeconds;
	Siege.Phase = EDASiegePhase::Scheduled;
	Siege.EscrowedCost = Cost;
	Siege.Objectives.SetNum(FMath::Clamp(Territory.Definition.NumObjectives, 1, 8));

	Territory.SiegeId = Siege.Id;
	if (OutSiegeId)
	{
		*OutSiegeId = Siege.Id;
	}
	Emit(OutEvents, EDATerritoryEventType::SiegeDeclared, TerritoryId, Attacker, Siege.Defender, Siege.Id, Cost);
	Sieges.Add(Siege.Id, Siege);
	return EDATerritoryResult::Ok;
}

EDATerritoryResult FDATerritoryMap::StepSiege(int64 SiegeId, const TArray<FDASiegePresence>& Presence, float DeltaSeconds, int64 Now,
	FDAGuildRoster& Roster, const FDATerritoryRules& Rules, TArray<FDATerritoryEvent>* OutEvents, bool bHoldingWins)
{
	using namespace DATerritoryMapPrivate;

	FDASiege* Siege = Sieges.Find(SiegeId);
	if (!Siege)
	{
		return EDATerritoryResult::NoSuchSiege;
	}
	if (Siege->Phase != EDASiegePhase::Active)
	{
		return EDATerritoryResult::SiegeNotActive;
	}
	if (Now >= Siege->EndsAt)
	{
		// The window closed before this step: time is up and the defenders held.
		ResolveSiege(*Siege, EDASiegePhase::DefendersWon, Now, Roster, Rules, OutEvents);
		return EDATerritoryResult::SiegeNotActive;
	}
	if (Presence.Num() != Siege->Objectives.Num())
	{
		return EDATerritoryResult::BadObjectiveData;
	}
	for (const FDASiegePresence& P : Presence)
	{
		if (P.Attackers < 0 || P.Defenders < 0)
		{
			return EDATerritoryResult::BadObjectiveData;
		}
	}

	const float Step = FMath::IsFinite(DeltaSeconds) ? FMath::Clamp(DeltaSeconds, 0.f, Rules.MaxObjectiveStepSeconds) : 0.f;
	const float Rate = Step / FMath::Max(1.f, Rules.CaptureSeconds);

	bool bAllHeld = true;
	for (int32 Index = 0; Index < Siege->Objectives.Num(); ++Index)
	{
		FDASiegeObjectiveState& Objective = Siege->Objectives[Index];
		const FDASiegePresence& P = Presence[Index];
		if (P.Attackers > 0 && P.Defenders == 0)
		{
			Objective.Progress += Rate;
		}
		else if (P.Defenders > 0 && P.Attackers == 0)
		{
			Objective.Progress -= Rate * FMath::Max(0.f, Rules.DefenderRecaptureMultiplier);
		}
		// Contested or empty: progress holds where it is.

		if (Objective.Progress >= 1.f - ProgressSnap)
		{
			Objective.Progress = 1.f;
		}
		else if (Objective.Progress <= ProgressSnap)
		{
			Objective.Progress = 0.f;
		}

		if (Objective.Holder != EDASiegeSide::Attacker && Objective.Progress >= 1.f)
		{
			Objective.Holder = EDASiegeSide::Attacker;
			Emit(OutEvents, EDATerritoryEventType::ObjectiveTaken, Siege->TerritoryId, Siege->Attacker, Siege->Defender, SiegeId, 0, Index);
		}
		else if (Objective.Holder == EDASiegeSide::Attacker && Objective.Progress <= 0.f)
		{
			Objective.Holder = EDASiegeSide::Defender;
			Emit(OutEvents, EDATerritoryEventType::ObjectiveRetaken, Siege->TerritoryId, Siege->Defender, Siege->Attacker, SiegeId, 0, Index);
		}
		// The win clock runs only while the attackers hold every objective and no defender stands on any of them,
		// so defenders can always stop it by contesting one point, without first having to retake it.
		bAllHeld &= Objective.Holder == EDASiegeSide::Attacker && P.Defenders == 0;
	}

	Siege->AllHeldSeconds = bAllHeld ? Siege->AllHeldSeconds + Step : 0.f;
	if (bHoldingWins && bAllHeld && Siege->AllHeldSeconds >= Rules.HoldAllSecondsToWin)
	{
		ResolveSiege(*Siege, EDASiegePhase::AttackersWon, Now, Roster, Rules, OutEvents);
	}
	return EDATerritoryResult::Ok;
}

EDATerritoryResult FDATerritoryMap::BreakKeep(FName TerritoryId, int64 Now, FDAGuildRoster& Roster, const FDATerritoryRules& Rules,
	TArray<FDATerritoryEvent>* OutEvents)
{
	const FDATerritoryState* Territory = Territories.Find(TerritoryId);
	if (!Territory)
	{
		return EDATerritoryResult::UnknownTerritory;
	}
	FDASiege* Siege = Territory->SiegeId != 0 ? Sieges.Find(Territory->SiegeId) : nullptr;
	if (!Siege || Siege->Phase != EDASiegePhase::Active || Now < Siege->StartsAt || Now >= Siege->EndsAt)
	{
		return EDATerritoryResult::SiegeNotActive;
	}
	Emit(OutEvents, EDATerritoryEventType::KeepBroken, TerritoryId, Siege->Attacker, Siege->Defender, Siege->Id);
	ResolveSiege(*Siege, EDASiegePhase::AttackersWon, Now, Roster, Rules, OutEvents);
	return EDATerritoryResult::Ok;
}

void FDATerritoryMap::Advance(int64 Now, FDAGuildRoster& Roster, const FDATerritoryRules& Rules, TArray<FDATerritoryEvent>* OutEvents)
{
	using namespace DATerritoryMapPrivate;

	// 1. Closed sieges were readable for one pass; drop them now.
	TArray<int64> Closed;
	for (const auto& Pair : Sieges)
	{
		if (!Pair.Value.IsOpen())
		{
			Closed.Add(Pair.Key);
		}
	}
	for (int64 Id : Closed)
	{
		Sieges.Remove(Id);
	}

	// 2. Sieges: guilds that went away, windows that opened or closed.
	for (auto& Pair : Sieges)
	{
		FDASiege& Siege = Pair.Value;
		if (!Siege.IsOpen())
		{
			continue;
		}
		if (!Roster.FindGuild(Siege.Attacker))
		{
			CancelSiege(Siege, false, Roster, OutEvents);
			continue;
		}
		if (!Roster.FindGuild(Siege.Defender))
		{
			// The defenders are gone, so there is nobody to fight. Refund; the attackers can just claim it.
			CancelSiege(Siege, true, Roster, OutEvents);
			continue;
		}
		if (Siege.Phase == EDASiegePhase::Scheduled && Now >= Siege.StartsAt)
		{
			Siege.Phase = EDASiegePhase::Active;
			Emit(OutEvents, EDATerritoryEventType::SiegeStarted, Siege.TerritoryId, Siege.Attacker, Siege.Defender, Siege.Id);
		}
		if (Siege.Phase == EDASiegePhase::Active && Now >= Siege.EndsAt)
		{
			ResolveSiege(Siege, EDASiegePhase::DefendersWon, Now, Roster, Rules, OutEvents);
		}
	}

	// 3. Territories: owners that went away, upkeep.
	for (auto& Pair : Territories)
	{
		FDATerritoryState& Territory = Pair.Value;
		if (!Territory.IsOwned())
		{
			continue;
		}
		if (!Roster.FindGuild(Territory.Owner))
		{
			ReleaseTerritory(Territory, EDATerritoryEventType::Released, OutEvents);
			continue;
		}

		int32 Steps = 0;
		while (Now >= Territory.NextUpkeepAt && Steps++ < MaxUpkeepCatchUp)
		{
			const int64 Cost = FMath::Max<int64>(0, Territory.Definition.UpkeepCost);
			if (Roster.TakeFromTreasury(Territory.Owner, Cost) == EDAGuildResult::Ok)
			{
				Territory.MissedUpkeep = 0;
				Emit(OutEvents, EDATerritoryEventType::UpkeepPaid, Pair.Key, Territory.Owner, FDAGuildId(), 0, Cost);
			}
			else
			{
				++Territory.MissedUpkeep;
				Emit(OutEvents, EDATerritoryEventType::UpkeepMissed, Pair.Key, Territory.Owner);
			}
			Territory.NextUpkeepAt += Rules.UpkeepIntervalSeconds;
		}
		if (Now >= Territory.NextUpkeepAt)
		{
			// Still behind after the catch-up limit: skip ahead rather than charge for the whole outage.
			Territory.NextUpkeepAt = Now + Rules.UpkeepIntervalSeconds;
		}

		const FDASiege* Siege = Territory.SiegeId != 0 ? Sieges.Find(Territory.SiegeId) : nullptr;
		const bool bSiegeOpen = Siege && Siege->IsOpen();
		// A siege decides who holds the land; an unpaid bill waits until it is over.
		if (Territory.MissedUpkeep >= Rules.MaxMissedUpkeep && !bSiegeOpen)
		{
			ReleaseTerritory(Territory, EDATerritoryEventType::LostToUpkeep, OutEvents);
		}
	}

	// 4. Forget failed sieges past their cooldown.
	FailedSieges.RemoveAll([Now, &Rules](const FFailedSiege& F) { return Now >= F.EndedAt + Rules.RedeclareCooldownSeconds; });
}

// ---- Private ----

void FDATerritoryMap::ResolveSiege(FDASiege& Siege, EDASiegePhase Outcome, int64 Now, FDAGuildRoster& Roster, const FDATerritoryRules& Rules,
	TArray<FDATerritoryEvent>* OutEvents)
{
	Siege.Phase = Outcome;
	Siege.EscrowedCost = 0; // Fought, so the declaration cost is spent (a coin sink).
	FDATerritoryState* Territory = Territories.Find(Siege.TerritoryId);
	if (!Territory)
	{
		return;
	}
	if (Territory->SiegeId == Siege.Id)
	{
		Territory->SiegeId = 0;
	}

	if (Outcome == EDASiegePhase::AttackersWon)
	{
		Emit(OutEvents, EDATerritoryEventType::SiegeWonByAttackers, Siege.TerritoryId, Siege.Attacker, Siege.Defender, Siege.Id);
		const bool bAttackerCanHold = Roster.FindGuild(Siege.Attacker) && CountTerritoriesOf(Siege.Attacker) < Rules.MaxTerritoriesPerGuild;
		if (bAttackerCanHold)
		{
			Territory->Owner = Siege.Attacker;
			Territory->HeldSince = Now;
			Territory->ProtectedUntil = Now + Rules.CaptureProtectionSeconds;
			Territory->NextUpkeepAt = Now + Rules.UpkeepIntervalSeconds;
			Territory->MissedUpkeep = 0;
			Territory->WindowChangedAt = 0;
		}
		else
		{
			// The winners took on other land since declaring and can't hold more: the old owners still lose it.
			ReleaseTerritory(*Territory, EDATerritoryEventType::Released, OutEvents);
		}
	}
	else if (Outcome == EDASiegePhase::DefendersWon)
	{
		Emit(OutEvents, EDATerritoryEventType::SiegeWonByDefenders, Siege.TerritoryId, Siege.Defender, Siege.Attacker, Siege.Id);
		Territory->ProtectedUntil = FMath::Max(Territory->ProtectedUntil, Now + Rules.DefenceProtectionSeconds);
		FFailedSiege& Failed = FailedSieges.AddDefaulted_GetRef();
		Failed.Attacker = Siege.Attacker;
		Failed.TerritoryId = Siege.TerritoryId;
		Failed.EndedAt = Now;
	}
}

void FDATerritoryMap::CancelSiege(FDASiege& Siege, bool bRefund, FDAGuildRoster& Roster, TArray<FDATerritoryEvent>* OutEvents)
{
	Siege.Phase = EDASiegePhase::Cancelled;
	int64 Refunded = 0;
	if (bRefund && Siege.EscrowedCost > 0 && Roster.AddToTreasury(Siege.Attacker, Siege.EscrowedCost) == EDAGuildResult::Ok)
	{
		Refunded = Siege.EscrowedCost;
	}
	Siege.EscrowedCost = 0;
	if (FDATerritoryState* Territory = Territories.Find(Siege.TerritoryId))
	{
		if (Territory->SiegeId == Siege.Id)
		{
			Territory->SiegeId = 0;
		}
	}
	Emit(OutEvents, EDATerritoryEventType::SiegeCancelled, Siege.TerritoryId, Siege.Attacker, Siege.Defender, Siege.Id, Refunded);
}

void FDATerritoryMap::ReleaseTerritory(FDATerritoryState& Territory, EDATerritoryEventType Why, TArray<FDATerritoryEvent>* OutEvents)
{
	const FDAGuildId OldOwner = Territory.Owner;
	Territory.Owner = FDAGuildId();
	Territory.HeldSince = 0;
	Territory.ProtectedUntil = 0;
	Territory.NextUpkeepAt = 0;
	Territory.MissedUpkeep = 0;
	Territory.WindowHourOfWeek = FMath::Clamp(Territory.Definition.DefaultWindowHourOfWeek, 0, 167);
	Territory.WindowChangedAt = 0;
	Emit(OutEvents, Why, Territory.Definition.TerritoryId, OldOwner);
}

void FDATerritoryMap::Emit(TArray<FDATerritoryEvent>* OutEvents, EDATerritoryEventType Type, FName TerritoryId, const FDAGuildId& Guild,
	const FDAGuildId& OtherGuild, int64 SiegeId, int64 Coins, int32 ObjectiveIndex)
{
	if (!OutEvents)
	{
		return;
	}
	FDATerritoryEvent& Event = OutEvents->AddDefaulted_GetRef();
	Event.Type = Type;
	Event.TerritoryId = TerritoryId;
	Event.Guild = Guild;
	Event.OtherGuild = OtherGuild;
	Event.SiegeId = SiegeId;
	Event.Coins = Coins;
	Event.ObjectiveIndex = ObjectiveIndex;
}

// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Infamy/DAInfamyLedger.h"

namespace DAInfamyLedgerPrivate
{
	float SafeNonNegative(float Value)
	{
		return FMath::IsFinite(Value) ? FMath::Max(0.f, Value) : 0.f;
	}

	double AggressionExpiry(const FDAInfamyRules& Rules)
	{
		return SafeNonNegative(Rules.AggressionExpirySeconds);
	}
}

// ---- Pure rules ----

float FDAInfamyLedger::GetRelativeGap(const FDAInfamyRules& Rules, const FDAKillReport& Report)
{
	if (!Report.bHasPowerGap || !FMath::IsFinite(Report.KillerPower) || !FMath::IsFinite(Report.VictimPower))
	{
		return 0.f;
	}
	const float Floor = FMath::Max(0.01f, Rules.MinVictimPowerForRatio);
	const float Gap = Report.KillerPower - Report.VictimPower;
	const float Relative = Gap / FMath::Max(Report.VictimPower, Floor);
	return FMath::IsFinite(Relative) ? Relative : 0.f;
}

float FDAInfamyLedger::ComputeKillInfamy(const FDAInfamyRules& Rules, const FDAPvPSeasonModifiers& Season, const FDAKillReport& Report,
	EDAInfamyTier VictimTier, bool bAssociated)
{
	using namespace DAInfamyLedgerPrivate;

	if (!Report.Killer.IsValid() || !Report.Victim.IsValid() || Report.Killer == Report.Victim)
	{
		return 0.f;
	}
	if (bAssociated || VictimTier >= EDAInfamyTier::Wanted)
	{
		return 0.f;
	}

	const FDAInfamyZoneRules& Zone = Rules.GetZoneRules(Report.ZoneTier);

	float GapPart = 0.f;
	if (Report.bHasPowerGap && FMath::IsFinite(Report.KillerPower) && FMath::IsFinite(Report.VictimPower))
	{
		const float AbsoluteGap = Report.KillerPower - Report.VictimPower;
		const float RelativeGap = GetRelativeGap(Rules, Report);
		if (AbsoluteGap >= Rules.MinAbsoluteGap && AbsoluteGap > 0.f && RelativeGap >= Rules.MinRelativeGap)
		{
			const float Span = Rules.FullRelativeGap - Rules.MinRelativeGap;
			const float Alpha = Span > UE_KINDA_SMALL_NUMBER ? FMath::Clamp((RelativeGap - Rules.MinRelativeGap) / Span, 0.f, 1.f) : 1.f;
			const float GapMultiplier = FMath::Lerp(1.f, FMath::Max(1.f, Rules.MaxGapMultiplier), Alpha);
			GapPart = SafeNonNegative(Rules.BaseInfamyPerKill) * GapMultiplier
				* SafeNonNegative(Zone.GapGainMultiplier) * SafeNonNegative(Season.GetZoneGapMultiplier(Report.ZoneTier));
		}
	}

	const float FlatPart = SafeNonNegative(Zone.FlatInfamyPerKill) + SafeNonNegative(Season.GetZoneFlatBonus(Report.ZoneTier));
	return SafeNonNegative((GapPart + FlatPart) * SafeNonNegative(Season.InfamyGainMultiplier));
}

int64 FDAInfamyLedger::ComputeSystemBountyReward(const FDAInfamyRules& Rules, const FDAPvPSeasonModifiers& Season, EDAInfamyTier Tier,
	int32 DistinctVictims)
{
	const int64 Base = Rules.GetSystemBountyReward(Tier);
	if (Base <= 0)
	{
		return 0;
	}
	double Scale = DAInfamyLedgerPrivate::SafeNonNegative(Season.BountyRewardMultiplier);
	if (Rules.DistinctVictimsForFullReward > 1)
	{
		Scale *= FMath::Clamp(static_cast<double>(DistinctVictims) / Rules.DistinctVictimsForFullReward, 0.0, 1.0);
	}
	return FMath::Max<int64>(0, static_cast<int64>(FMath::RoundToDouble(static_cast<double>(Base) * Scale)));
}

// ---- Queries ----

float FDAInfamyLedger::GetInfamy(const FDAPlayerKey& Player) const
{
	const FDAInfamyRecord* Record = Records.Find(Player);
	return Record ? Record->Infamy : 0.f;
}

EDAInfamyTier FDAInfamyLedger::GetTier(const FDAPlayerKey& Player, const FDAInfamyRules& Rules) const
{
	return Rules.GetTierFor(GetInfamy(Player));
}

bool FDAInfamyLedger::AreAssociated(const FDAPlayerAssociationQuery& Association, const FDAPlayerKey& A, const FDAPlayerKey& B)
{
	return Association && A.IsValid() && B.IsValid() && A != B && Association(A, B);
}

int32 FDAInfamyLedger::CountRecentKills(const FDAPlayerKey& Killer, const FDAPlayerKey& Victim, double Now, const FDAInfamyRules& Rules) const
{
	int32 Count = 0;
	for (const FKillEntry& Entry : RecentKills)
	{
		if (Entry.Killer == Killer && Entry.Victim == Victim && Now - Entry.Time < Rules.RepeatKillWindowSeconds)
		{
			++Count;
		}
	}
	return Count;
}

EDABountyClaimBlock FDAInfamyLedger::CheckClaim(const FDABounty& Bounty, const FDAPlayerKey& Hunter, double Now, const FDAInfamyRules& Rules,
	const FDAPlayerAssociationQuery& Association) const
{
	if (!Hunter.IsValid())
	{
		return EDABountyClaimBlock::NoHunter;
	}
	if (Hunter == Bounty.Target)
	{
		return EDABountyClaimBlock::HunterIsTarget;
	}
	if (Bounty.Funder.IsValid() && Hunter == Bounty.Funder)
	{
		return EDABountyClaimBlock::HunterIsFunder;
	}
	if (AreAssociated(Association, Hunter, Bounty.Target) || AreAssociated(Association, Hunter, Bounty.Funder))
	{
		return EDABountyClaimBlock::Associated;
	}
	if (Rules.RepeatKillLimit > 0 && CountRecentKills(Hunter, Bounty.Target, Now, Rules) >= Rules.RepeatKillLimit)
	{
		return EDABountyClaimBlock::RepeatKills;
	}
	for (const FClaimEntry& Entry : RecentClaims)
	{
		if (Entry.Hunter == Hunter && Entry.Target == Bounty.Target && Now - Entry.Time < Rules.ClaimCooldownSeconds)
		{
			return EDABountyClaimBlock::ClaimCooldown;
		}
	}
	return EDABountyClaimBlock::None;
}

// ---- Changes ----

void FDAInfamyLedger::RecordKill(const FDAPlayerKey& Killer, const FDAPlayerKey& Victim, double Now)
{
	FKillEntry& Entry = RecentKills.AddDefaulted_GetRef();
	Entry.Killer = Killer;
	Entry.Victim = Victim;
	Entry.Time = Now;
}

FDAKillResolution FDAInfamyLedger::ResolveKill(const FDAKillReport& Report, const FDAInfamyRules& Rules, const FDAPvPSeasonModifiers& Season,
	const FDAPlayerAssociationQuery& Association)
{
	FDAKillResolution Result;
	Result.VictimTierBefore = GetTier(Report.Victim, Rules);
	Result.VictimTierAfter = Result.VictimTierBefore;
	Result.KillerTierBefore = GetTier(Report.Killer, Rules);
	Result.KillerTierAfter = Result.KillerTierBefore;

	if (!Report.Killer.IsValid() || !Report.Victim.IsValid() || Report.Killer == Report.Victim)
	{
		return Result;
	}

	// 1. Bounties on the victim. Checked before this kill is recorded, so it doesn't count against itself.
	bool bClaimedSystemBounty = false;
	for (const FDABounty& Bounty : Board.GetBountiesOn(Report.Victim))
	{
		const EDABountyClaimBlock Block = CheckClaim(Bounty, Report.Killer, Report.Time, Rules, Association);
		if (Block != EDABountyClaimBlock::None)
		{
			FDABlockedClaim& Blocked = Result.Blocked.AddDefaulted_GetRef();
			Blocked.BountyId = Bounty.BountyId;
			Blocked.Reason = Block;
			continue;
		}
		FDABountyClaim& Claim = Result.Claims.AddDefaulted_GetRef();
		Board.Remove(Bounty.BountyId, &Claim.Bounty);
		Claim.Hunter = Report.Killer;
		bClaimedSystemBounty |= Bounty.Source == EDABountySource::System;
	}

	if (Result.Claims.Num() > 0)
	{
		FClaimEntry& Entry = RecentClaims.AddDefaulted_GetRef();
		Entry.Hunter = Report.Killer;
		Entry.Target = Report.Victim;
		Entry.Time = Report.Time;

		if (FDAInfamyRecord* VictimRecord = Records.Find(Report.Victim))
		{
			const float Keep = 1.f - FMath::Clamp(Rules.ClaimInfamyReductionShare, 0.f, 1.f);
			VictimRecord->Infamy = DAInfamyLedgerPrivate::SafeNonNegative(VictimRecord->Infamy * Keep);
			// A new automatic bounty needs a new climb past the tier they are left at.
			VictimRecord->BountyTier = Board.FindSystemBounty(Report.Victim) ? VictimRecord->BountyTier : Rules.GetTierFor(VictimRecord->Infamy);
		}
		Result.VictimTierAfter = GetTier(Report.Victim, Rules);
	}
	if (bClaimedSystemBounty)
	{
		Result.TargetForfeitBasisPoints = FMath::Clamp(Rules.TargetForfeitBasisPoints, 0, 10000);
	}

	RecordKill(Report.Killer, Report.Victim, Report.Time);

	// 2. Infamy for the killer. Judged on the victim's tier before this death's claims. Killing someone who started
	//    the fight is self-defence. The death ends the fight either way, so an old first hit can't cover a later hunt.
	Result.bSelfDefence = WasAggressor(Report.Victim, Report.Killer, Report.Time, Rules);
	Aggressions.RemoveAll([&Report](const FAggressionEntry& Entry) { return Entry.IsBetween(Report.Killer, Report.Victim); });

	//    A kill inside a sanctioned war (a siege) is no crime either.
	Result.bSanctionedWar = Report.bSanctionedWar;
	const bool bAssociated = AreAssociated(Association, Report.Killer, Report.Victim);
	const bool bNoInfamy = Result.bSelfDefence || Result.bSanctionedWar;
	const float Gain = bNoInfamy ? 0.f : ComputeKillInfamy(Rules, Season, Report, Result.VictimTierBefore, bAssociated);
	if (Gain > 0.f)
	{
		FDAInfamyRecord& KillerRecord = Records.FindOrAdd(Report.Killer);
		const float Before = KillerRecord.Infamy;
		KillerRecord.Infamy = FMath::Min(FMath::Max(1.f, Rules.MaxInfamy), Before + Gain);
		KillerRecord.SecondsUntilDecay = FMath::Max(0.f, Rules.DecayDelaySeconds);
		KillerRecord.NoteVictim(Report.Victim);
		Result.InfamyGained = KillerRecord.Infamy - Before;
		Result.KillerTierAfter = Rules.GetTierFor(KillerRecord.Infamy);

		// 3. Automatic bounty when the killer climbed past the tier their last one was posted for.
		if (Result.KillerTierAfter >= EDAInfamyTier::Wanted && Result.KillerTierAfter > KillerRecord.BountyTier)
		{
			const int64 Reward = ComputeSystemBountyReward(Rules, Season, Result.KillerTierAfter, KillerRecord.RecentVictims.Num());
			Result.PostedOrRaisedBountyId = Board.PostOrRaiseSystemBounty(Report.Killer, Result.KillerTierAfter, Reward, Report.Time);
			KillerRecord.BountyTier = Result.KillerTierAfter;
		}
	}
	return Result;
}

bool FDAInfamyLedger::AdvanceTime(const FDAPlayerKey& Player, float DecayingSeconds, const FDAInfamyRules& Rules, const FDAPvPSeasonModifiers& Season)
{
	FDAInfamyRecord* Record = Records.Find(Player);
	if (!Record || !FMath::IsFinite(DecayingSeconds) || DecayingSeconds <= 0.f)
	{
		return false;
	}

	const EDAInfamyTier TierBefore = Rules.GetTierFor(Record->Infamy);
	const bool bHadSystemBounty = Board.FindSystemBounty(Player) != nullptr;

	float Remaining = DecayingSeconds;
	if (Record->SecondsUntilDecay > 0.f)
	{
		const float Used = FMath::Min(Record->SecondsUntilDecay, Remaining);
		Record->SecondsUntilDecay -= Used;
		Remaining -= Used;
	}
	if (Remaining > 0.f)
	{
		const float PerSecond = DAInfamyLedgerPrivate::SafeNonNegative(Rules.DecayPerHour)
			* DAInfamyLedgerPrivate::SafeNonNegative(Season.DecayMultiplier) / 3600.f;
		Record->Infamy = FMath::Max(0.f, Record->Infamy - PerSecond * Remaining);
	}

	if (bHadSystemBounty && Record->Infamy < Rules.BountyClearInfamy)
	{
		Board.WithdrawSystemBounty(Player);
	}
	const EDAInfamyTier TierAfter = Rules.GetTierFor(Record->Infamy);
	if (!Board.FindSystemBounty(Player) && TierAfter < Record->BountyTier)
	{
		// No bounty stands for that tier any more, so climbing back past it posts a new one.
		Record->BountyTier = TierAfter;
	}
	if (Record->Infamy <= 0.f)
	{
		Record->RecentVictims.Reset();
		if (Record->BountyTier == EDAInfamyTier::Clean)
		{
			Records.Remove(Player);
		}
	}

	const bool bHasSystemBounty = Board.FindSystemBounty(Player) != nullptr;
	return TierAfter != TierBefore || bHasSystemBounty != bHadSystemBounty;
}

EDAPostBountyResult FDAInfamyLedger::CanPostPlayerBounty(const FDAPlayerKey& Funder, const FDAPlayerKey& Target, int64 Coins, const FDAInfamyRules& Rules) const
{
	if (!Funder.IsValid() || !Target.IsValid())
	{
		return EDAPostBountyResult::InvalidPlayer;
	}
	if (Funder == Target)
	{
		return EDAPostBountyResult::FunderIsTarget;
	}
	if (Coins < FMath::Max<int64>(1, Rules.MinPlayerBounty))
	{
		return EDAPostBountyResult::BelowMinimum;
	}
	if (Board.CountActiveFundedBy(Funder) >= FMath::Max(1, Rules.MaxActiveBountiesPerFunder))
	{
		return EDAPostBountyResult::TooManyActiveBounties;
	}
	return EDAPostBountyResult::Success;
}

int64 FDAInfamyLedger::AddPlayerBounty(const FDAPlayerKey& Funder, const FDAPlayerKey& Target, int64 EscrowedCoins, double Now, const FDAInfamyRules& Rules)
{
	if (CanPostPlayerBounty(Funder, Target, EscrowedCoins, Rules) != EDAPostBountyResult::Success)
	{
		return 0;
	}
	const double ExpiresAt = Rules.PlayerBountyDurationSeconds > 0.f ? Now + Rules.PlayerBountyDurationSeconds : 0.0;
	return Board.AddPlayerBounty(Funder, Target, EscrowedCoins, Now, ExpiresAt);
}

void FDAInfamyLedger::Expire(double Now, const FDAInfamyRules& Rules, TArray<FDABounty>& OutExpired)
{
	Board.RemoveExpired(Now, OutExpired);

	const double KillHorizon = FMath::Max(0.f, Rules.RepeatKillWindowSeconds);
	RecentKills.RemoveAll([Now, KillHorizon](const FKillEntry& Entry) { return Now - Entry.Time >= KillHorizon; });

	const double ClaimHorizon = FMath::Max(0.f, Rules.ClaimCooldownSeconds);
	RecentClaims.RemoveAll([Now, ClaimHorizon](const FClaimEntry& Entry) { return Now - Entry.Time >= ClaimHorizon; });

	const double FightHorizon = DAInfamyLedgerPrivate::AggressionExpiry(Rules);
	Aggressions.RemoveAll([Now, FightHorizon](const FAggressionEntry& Entry) { return Now - Entry.LastHitAt >= FightHorizon; });
}

// ---- Self-defence ----

const FDAInfamyLedger::FAggressionEntry* FDAInfamyLedger::FindLiveFight(const FDAPlayerKey& A, const FDAPlayerKey& B, double Now,
	const FDAInfamyRules& Rules) const
{
	const double Expiry = DAInfamyLedgerPrivate::AggressionExpiry(Rules);
	if (Expiry <= 0.0)
	{
		return nullptr;
	}
	const FAggressionEntry* Entry = Aggressions.FindByPredicate([&A, &B](const FAggressionEntry& E) { return E.IsBetween(A, B); });
	return Entry && Now - Entry->LastHitAt < Expiry ? Entry : nullptr;
}

bool FDAInfamyLedger::WasAggressor(const FDAPlayerKey& Aggressor, const FDAPlayerKey& Against, double Now, const FDAInfamyRules& Rules) const
{
	const FAggressionEntry* Fight = FindLiveFight(Aggressor, Against, Now, Rules);
	return Fight && Fight->Aggressor == Aggressor;
}

bool FDAInfamyLedger::NoteHostileHit(const FDAPlayerKey& Attacker, const FDAPlayerKey& Defender, double Now, const FDAInfamyRules& Rules)
{
	if (!Attacker.IsValid() || !Defender.IsValid() || Attacker == Defender || !FMath::IsFinite(Now)
		|| DAInfamyLedgerPrivate::AggressionExpiry(Rules) <= 0.0)
	{
		return false;
	}

	FAggressionEntry* Entry = Aggressions.FindByPredicate([&Attacker, &Defender](const FAggressionEntry& E) { return E.IsBetween(Attacker, Defender); });
	if (Entry && FindLiveFight(Attacker, Defender, Now, Rules))
	{
		// Same fight: whoever started it stays the aggressor.
		Entry->LastHitAt = FMath::Max(Entry->LastHitAt, Now);
		return false;
	}

	if (!Entry)
	{
		Entry = &Aggressions.AddDefaulted_GetRef();
	}
	Entry->Aggressor = Attacker;
	Entry->Defender = Defender;
	Entry->StartedAt = Now;
	Entry->LastHitAt = Now;
	return true;
}

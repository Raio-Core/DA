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

	float FlatPart = SafeNonNegative(Zone.FlatInfamyPerKill) + SafeNonNegative(Season.GetZoneFlatBonus(Report.ZoneTier));
	float LawMultiplier = 1.f;
	if (Report.Law.bInTown)
	{
		// Killing where people live is a crime whatever the gap, and worst on market day.
		FlatPart += SafeNonNegative(Rules.TownFlatInfamyPerKill);
		LawMultiplier = SafeNonNegative(Report.Law.bMarketDay ? Rules.MarketDayInfamyMultiplier : Rules.TownInfamyMultiplier);
	}
	return SafeNonNegative((GapPart + FlatPart) * SafeNonNegative(Season.InfamyGainMultiplier) * LawMultiplier);
}

float FDAInfamyLedger::GetReportShare(const FDAInfamyRules& Rules, EDACrimeReportSource Source)
{
	switch (Source)
	{
	case EDACrimeReportSource::Victim: return FMath::Clamp(DAInfamyLedgerPrivate::SafeNonNegative(Rules.VictimReportShare), 0.f, 1.f);
	case EDACrimeReportSource::Discovered: return FMath::Clamp(DAInfamyLedgerPrivate::SafeNonNegative(Rules.DiscoveryReportShare), 0.f, 1.f);
	case EDACrimeReportSource::Witnessed:
	case EDACrimeReportSource::Rumour:
	default: return 1.f;
	}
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
	const bool bKillAllowed = FDAJusticeOptions::KillClaims(GetBountyTerms(Report.Victim, Rules));
	for (const FDABounty& Bounty : Board.GetBountiesOn(Report.Victim))
	{
		EDABountyClaimBlock Block = CheckClaim(Bounty, Report.Killer, Report.Time, Rules, Association);
		if (Block == EDABountyClaimBlock::None && !bKillAllowed)
		{
			// Wanted alive only: a kill claims nothing.
			Block = EDABountyClaimBlock::Terms;
		}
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
			const float VictimBefore = VictimRecord->Infamy;
			VictimRecord->Infamy = DAInfamyLedgerPrivate::SafeNonNegative(VictimRecord->Infamy * Keep);
			VictimRecord->ScaleLandsFrom(VictimBefore);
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
	if (Gain <= 0.f)
	{
		return Result;
	}

	// 3. Nobody saw it, out where nobody lives: the infamy waits until word of it reaches the law.
	const bool bUnseen = Rules.bRequireWitnesses && Report.Witnessing == EDAKillWitnessing::Unwitnessed && !Report.Law.bInTown;
	if (bUnseen)
	{
		Result.PendingCrimeId = AddPendingCrime(Report.Killer, Report.Victim, EDACrimeKind::Murder, Gain, Report.Law, Report.Time,
			Report.WitnessFactId, Report.KillerPersonId, Rules);
		Result.PendingInfamy = Gain;
		return Result;
	}

	Result.InfamyGained = ApplyInfamyGain(Report.Killer, Report.Victim, Report.Law.Jurisdiction, EDACrimeKind::Murder, Gain, Report.Time, Rules, Season,
		Result.KillerTierAfter, Result.PostedOrRaisedBountyId);
	return Result;
}

int64 FDAInfamyLedger::AddPendingCrime(const FDAPlayerKey& Offender, const FDAPlayerKey& Victim, EDACrimeKind Kind, float Infamy,
	const FDALawContext& Law, double Now, int64 WitnessFactId, int64 OffenderPersonId, const FDAInfamyRules& Rules)
{
	const int32 MaxPending = FMath::Max(1, Rules.MaxPendingCrimes);
	if (PendingCrimes.Num() >= MaxPending)
	{
		PendingCrimes.RemoveAt(0, PendingCrimes.Num() - MaxPending + 1);
	}
	FDAPendingCrime& Crime = PendingCrimes.AddDefaulted_GetRef();
	Crime.CrimeId = NextCrimeId++;
	Crime.Killer = Offender;
	Crime.Victim = Victim;
	Crime.Infamy = Infamy;
	Crime.Law = Law;
	Crime.CommittedAt = Now;
	Crime.ExpiresAt = Rules.UnreportedCrimeExpirySeconds > 0.f ? Now + Rules.UnreportedCrimeExpirySeconds : 0.0;
	Crime.WitnessFactId = WitnessFactId;
	Crime.KillerPersonId = OffenderPersonId;
	Crime.Kind = Kind;
	return Crime.CrimeId;
}

float FDAInfamyLedger::ComputeCrimeInfamy(const FDAInfamyRules& Rules, const FDAPvPSeasonModifiers& Season, const FDACrimeReport& Report)
{
	const FDACrimeKindRules CrimeRules = Rules.Justice.GetCrimeRules(Report.Kind);
	const float Magnitude = FMath::Min(DAInfamyLedgerPrivate::SafeNonNegative(Report.Magnitude), DAInfamyLedgerPrivate::SafeNonNegative(CrimeRules.MaxMagnitude));
	float LawMultiplier = 1.f;
	if (Report.Law.bInTown)
	{
		LawMultiplier = DAInfamyLedgerPrivate::SafeNonNegative(Report.Law.bMarketDay ? Rules.MarketDayInfamyMultiplier : Rules.TownInfamyMultiplier);
	}
	return DAInfamyLedgerPrivate::SafeNonNegative(DAInfamyLedgerPrivate::SafeNonNegative(CrimeRules.BaseInfamy) * Magnitude
		* DAInfamyLedgerPrivate::SafeNonNegative(Season.InfamyGainMultiplier) * LawMultiplier);
}

FDACrimeResolution FDAInfamyLedger::ResolveCrime(const FDACrimeReport& Report, const FDAInfamyRules& Rules, const FDAPvPSeasonModifiers& Season,
	const FDAPlayerAssociationQuery& Association)
{
	FDACrimeResolution Result;
	Result.OffenderTierBefore = GetTier(Report.Offender, Rules);
	Result.OffenderTierAfter = Result.OffenderTierBefore;
	if (!Report.Offender.IsValid() || Report.Offender == Report.Victim
		|| (Report.Victim.IsValid() && AreAssociated(Association, Report.Offender, Report.Victim)))
	{
		return Result;
	}
	const float Gain = ComputeCrimeInfamy(Rules, Season, Report);
	if (Gain <= 0.f)
	{
		return Result;
	}
	const bool bUnseen = Rules.bRequireWitnesses && Report.Witnessing == EDAKillWitnessing::Unwitnessed && !Report.Law.bInTown;
	if (bUnseen)
	{
		Result.PendingCrimeId = AddPendingCrime(Report.Offender, Report.Victim, Report.Kind, Gain, Report.Law, Report.Time, Report.WitnessFactId,
			Report.OffenderPersonId, Rules);
		Result.PendingInfamy = Gain;
		return Result;
	}
	Result.InfamyGained = ApplyInfamyGain(Report.Offender, Report.Victim, Report.Law.Jurisdiction, Report.Kind, Gain, Report.Time, Rules, Season,
		Result.OffenderTierAfter, Result.PostedOrRaisedBountyId);
	return Result;
}

float FDAInfamyLedger::ApplyInfamyGain(const FDAPlayerKey& Killer, const FDAPlayerKey& Victim, FName Land, EDACrimeKind Kind, float Gain, double Now,
	const FDAInfamyRules& Rules, const FDAPvPSeasonModifiers& Season, EDAInfamyTier& OutTierAfter, int64& OutBountyId)
{
	OutBountyId = 0;
	OutTierAfter = GetTier(Killer, Rules);
	if (!Killer.IsValid() || !FMath::IsFinite(Gain) || Gain <= 0.f)
	{
		return 0.f;
	}
	FDAInfamyRecord& KillerRecord = Records.FindOrAdd(Killer);
	const float Before = KillerRecord.Infamy;
	KillerRecord.Infamy = FMath::Min(FMath::Max(1.f, Rules.MaxInfamy), Before + Gain);
	KillerRecord.SecondsUntilDecay = FMath::Max(0.f, Rules.DecayDelaySeconds);
	if (Victim.IsValid())
	{
		KillerRecord.NoteVictim(Victim);
	}
	// Remember whose land it was, so only that faction can settle it, and what kind of crime, so the sentence fits it.
	if (KillerRecord.Infamy > Before)
	{
		KillerRecord.InfamyByLand.FindOrAdd(Land) += KillerRecord.Infamy - Before;
		KillerRecord.NoteCrimeInLand(Land, Kind, Rules.Justice);
	}
	// The law now knows of it: it goes on the history for good.
	Histories.FindOrAdd(Killer).CrimesKnown.FindOrAdd(Kind) += 1;
	OutTierAfter = Rules.GetTierFor(KillerRecord.Infamy);

	// Automatic bounty when the killer climbed past the tier their last one was posted for.
	if (OutTierAfter >= EDAInfamyTier::Wanted && OutTierAfter > KillerRecord.BountyTier)
	{
		const int64 Reward = ComputeSystemBountyReward(Rules, Season, OutTierAfter, KillerRecord.RecentVictims.Num());
		OutBountyId = Board.PostOrRaiseSystemBounty(Killer, OutTierAfter, Reward, Now);
		KillerRecord.BountyTier = OutTierAfter;
	}
	return KillerRecord.Infamy - Before;
}

// ---- Pending crimes ----

const FDAPendingCrime* FDAInfamyLedger::FindPendingCrime(int64 CrimeId) const
{
	return PendingCrimes.FindByPredicate([CrimeId](const FDAPendingCrime& Crime) { return Crime.CrimeId == CrimeId; });
}

TArray<int64> FDAInfamyLedger::FindCrimesReportableBy(const FDAPlayerKey& Reporter, FName ReporterRegion, bool bAnyRegion,
	const FDAPlayerAssociationQuery& Association) const
{
	TArray<int64> Ids;
	if (!Reporter.IsValid())
	{
		return Ids;
	}
	for (const FDAPendingCrime& Crime : PendingCrimes)
	{
		if (Crime.Killer == Reporter || AreAssociated(Association, Reporter, Crime.Killer))
		{
			continue;
		}
		if (Crime.Victim != Reporter && !AreAssociated(Association, Reporter, Crime.Victim))
		{
			continue;
		}
		if (!bAnyRegion && !Crime.Law.Region.IsNone() && Crime.Law.Region != ReporterRegion)
		{
			continue;
		}
		Ids.Add(Crime.CrimeId);
	}
	return Ids;
}

TArray<int64> FDAInfamyLedger::FindCrimesDiscoverableBy(const FDAPlayerKey& Finder, const FDAPlayerKey& Victim, const FDAPlayerAssociationQuery& Association) const
{
	TArray<int64> Ids;
	if (!Finder.IsValid() || !Victim.IsValid() || Finder == Victim)
	{
		return Ids;
	}
	for (const FDAPendingCrime& Crime : PendingCrimes)
	{
		if (Crime.Victim == Victim && Crime.Killer != Finder && !AreAssociated(Association, Finder, Crime.Killer))
		{
			Ids.Add(Crime.CrimeId);
		}
	}
	return Ids;
}

bool FDAInfamyLedger::ReportCrime(int64 CrimeId, EDACrimeReportSource Source, double Now, const FDAInfamyRules& Rules,
	const FDAPvPSeasonModifiers& Season, FDACrimeReportResult& OutResult)
{
	const int32 Index = PendingCrimes.IndexOfByPredicate([CrimeId](const FDAPendingCrime& Crime) { return Crime.CrimeId == CrimeId; });
	if (Index == INDEX_NONE)
	{
		return false;
	}
	const FDAPendingCrime Crime = PendingCrimes[Index];
	PendingCrimes.RemoveAt(Index);

	OutResult = FDACrimeReportResult();
	OutResult.CrimeId = Crime.CrimeId;
	OutResult.Killer = Crime.Killer;
	OutResult.Victim = Crime.Victim;
	OutResult.Source = Source;
	OutResult.Kind = Crime.Kind;
	OutResult.Law = Crime.Law;
	OutResult.KillerTierBefore = GetTier(Crime.Killer, Rules);
	OutResult.KillerTierAfter = OutResult.KillerTierBefore;
	const float Gain = DAInfamyLedgerPrivate::SafeNonNegative(Crime.Infamy) * GetReportShare(Rules, Source);
	OutResult.InfamyGained = ApplyInfamyGain(Crime.Killer, Crime.Victim, Crime.Law.Jurisdiction, Crime.Kind, Gain, Now, Rules, Season,
		OutResult.KillerTierAfter, OutResult.PostedOrRaisedBountyId);
	return true;
}

float FDAInfamyLedger::Pardon(const FDAPlayerKey& Player, float ForgivenShare, const FDAInfamyRules& Rules)
{
	FDAInfamyRecord* Record = Records.Find(Player);
	if (!Record || !FMath::IsFinite(ForgivenShare) || ForgivenShare <= 0.f)
	{
		return 0.f;
	}
	const float Forgiven = Record->Infamy * FMath::Min(1.f, ForgivenShare);
	Record->Infamy = FMath::Max(0.f, Record->Infamy - Forgiven);
	if (Record->Infamy < Rules.BountyClearInfamy)
	{
		Board.WithdrawSystemBounty(Player);
	}
	if (!Board.FindSystemBounty(Player))
	{
		// Climbing back past a tier posts a new bounty.
		Record->BountyTier = FMath::Min(Record->BountyTier, Rules.GetTierFor(Record->Infamy));
	}
	if (Record->Infamy <= 0.f)
	{
		Records.Remove(Player);
	}
	return Forgiven;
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
		const float BeforeDecay = Record->Infamy;
		Record->Infamy = FMath::Max(0.f, Record->Infamy - PerSecond * Remaining);
		Record->ScaleLandsFrom(BeforeDecay);
	}

	const EDAInfamyTier TierAfter = Rules.GetTierFor(Record->Infamy);
	SettleAfterReduction(Player, Rules);

	const bool bHasSystemBounty = Board.FindSystemBounty(Player) != nullptr;
	return TierAfter != TierBefore || bHasSystemBounty != bHadSystemBounty;
}

void FDAInfamyLedger::SettleAfterReduction(const FDAPlayerKey& Player, const FDAInfamyRules& Rules)
{
	FDAInfamyRecord* Record = Records.Find(Player);
	if (!Record)
	{
		return;
	}
	if (Record->Infamy < Rules.BountyClearInfamy)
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
}

float FDAInfamyLedger::ReduceInfamyInLand(const FDAPlayerKey& Player, FName Land, float Amount, const FDAInfamyRules& Rules)
{
	FDAInfamyRecord* Record = Records.Find(Player);
	if (!Record || !FMath::IsFinite(Amount) || Amount <= 0.f)
	{
		return 0.f;
	}
	const float Removed = FMath::Min(Amount, Record->GetInfamyInLand(Land));
	if (Removed <= 0.f)
	{
		return 0.f;
	}
	Record->Infamy = FMath::Max(0.f, Record->Infamy - Removed);
	float& Share = Record->InfamyByLand.FindOrAdd(Land);
	Share = FMath::Max(0.f, Share - Removed);
	if (Share <= UE_KINDA_SMALL_NUMBER || Record->Infamy <= 0.f)
	{
		Record->InfamyByLand.Remove(Land);
	}
	if (Record->Infamy <= 0.f)
	{
		Record->InfamyByLand.Reset();
	}
	Record->PruneCrimeKinds();
	SettleAfterReduction(Player, Rules);
	return Removed;
}

float FDAInfamyLedger::GetInfamyInLand(const FDAPlayerKey& Player, FName Land) const
{
	const FDAInfamyRecord* Record = Records.Find(Player);
	return Record ? Record->GetInfamyInLand(Land) : 0.f;
}

// ---- Redemption ----

float FDAInfamyLedger::GetSentenceSeconds(const FDAInfamyRules& Rules, EDASentenceKind Kind, float Infamy, EDACrimeKind Crime)
{
	if (!FMath::IsFinite(Infamy) || Infamy <= 0.f)
	{
		return 0.f;
	}
	using DAInfamyLedgerPrivate::SafeNonNegative;
	if (Kind == EDASentenceKind::Hindered)
	{
		const float HinderedTime = Infamy * SafeNonNegative(Rules.HinderedSecondsPerInfamy);
		return Rules.MaxSentenceSeconds > 0.f ? FMath::Min(HinderedTime, Rules.MaxSentenceSeconds) : HinderedTime;
	}
	const float Multiplier = SafeNonNegative(Rules.Justice.GetCrimeRules(Crime).SentenceMultiplier);
	if (Kind == EDASentenceKind::Prison)
	{
		const float PrisonTime = FMath::Max(Infamy * SafeNonNegative(Rules.Justice.PrisonSecondsPerInfamy) * Multiplier,
			SafeNonNegative(Rules.Justice.MinPrisonSeconds));
		return Rules.Justice.MaxPrisonSeconds > 0.f ? FMath::Min(PrisonTime, Rules.Justice.MaxPrisonSeconds) : PrisonTime;
	}
	const float JailTime = Infamy * SafeNonNegative(Rules.JailSecondsPerInfamy) * Multiplier;
	return Rules.MaxSentenceSeconds > 0.f ? FMath::Min(JailTime, Rules.MaxSentenceSeconds) : JailTime;
}

EDASentenceKind FDAInfamyLedger::ChooseConfinement(const FDAInfamyRules& Rules, EDACrimeKind Worst, float Infamy)
{
	const FDAJusticeRules& Justice = Rules.Justice;
	if (!Justice.bEnablePrison)
	{
		return EDASentenceKind::Jail;
	}
	const bool bSerious = Justice.GetSeverity(Worst) >= Justice.PrisonMinSeverity;
	const bool bTooMuch = Justice.PrisonMinInfamy > 0.f && FMath::IsFinite(Infamy) && Infamy >= Justice.PrisonMinInfamy;
	return (bSerious || bTooMuch) ? EDASentenceKind::Prison : EDASentenceKind::Jail;
}

EDACrimeKind FDAInfamyLedger::GetWorstCrimeInLand(const FDAPlayerKey& Player, FName Land) const
{
	const FDAInfamyRecord* Record = Records.Find(Player);
	return Record ? Record->GetWorstCrimeInLand(Land) : EDACrimeKind::Unknown;
}

const FDASentence* FDAInfamyLedger::FindSentence(const FDAPlayerKey& Player) const
{
	return Sentences.FindByPredicate([&Player](const FDASentence& Sentence) { return Sentence.Player == Player; });
}

EDARedemptionResult FDAInfamyLedger::StartSentence(const FDAPlayerKey& Player, FName Land, EDASentenceKind Kind, const FDAInfamyRules& Rules,
	float& OutSeconds)
{
	OutSeconds = 0.f;
	if (!Player.IsValid())
	{
		return EDARedemptionResult::NoAuthority;
	}
	if (FindSentence(Player))
	{
		return EDARedemptionResult::AlreadySentenced;
	}
	const float Owed = GetInfamyInLand(Player, Land);
	if (Owed <= 0.f)
	{
		return EDARedemptionResult::NothingToSettle;
	}
	const EDACrimeKind Worst = GetWorstCrimeInLand(Player, Land);
	const EDASentenceKind LockedUp = ChooseConfinement(Rules, Worst, Owed);
	EDASentenceKind Chosen = Kind;
	if (Kind == EDASentenceKind::Jail || Kind == EDASentenceKind::Prison)
	{
		// The crimes decide where they are locked up, not the asking.
		Chosen = LockedUp;
	}
	else if (LockedUp == EDASentenceKind::Prison && !Rules.Justice.bAllowHinderedForPrisonCrimes)
	{
		return EDARedemptionResult::TooSeriousForHindered;
	}
	FDASentence& Sentence = Sentences.AddDefaulted_GetRef();
	Sentence.Player = Player;
	Sentence.Land = Land;
	Sentence.Kind = Chosen;
	Sentence.Crime = Worst;
	Sentence.InfamyToClear = Owed;
	Sentence.SecondsLeft = GetSentenceSeconds(Rules, Chosen, Owed, Worst);
	Sentence.OriginalSeconds = Sentence.SecondsLeft;
	OutSeconds = Sentence.SecondsLeft;
	return EDARedemptionResult::Success;
}

namespace DAInfamyLedgerOptions
{
	/** The land holding most of a record's infamy (where the law most wants them). */
	FName MostInfamousLand(const FDAInfamyRecord& Record)
	{
		FName Land;
		float Most = -1.f;
		for (const TPair<FName, float>& Share : Record.InfamyByLand)
		{
			if (Share.Value > Most)
			{
				Most = Share.Value;
				Land = Share.Key;
			}
		}
		return Land;
	}
}

bool FDAInfamyLedger::SetSentenceSite(const FDAPlayerKey& Player, FName SiteId)
{
	FDASentence* Sentence = Sentences.FindByPredicate([&Player](const FDASentence& Each) { return Each.Player == Player; });
	if (!Sentence)
	{
		return false;
	}
	Sentence->SiteId = SiteId;
	return true;
}

void FDAInfamyLedger::DiscountSentence(const FDAPlayerKey& Player, float ShareOff)
{
	FDASentence* Sentence = Sentences.FindByPredicate([&Player](const FDASentence& Each) { return Each.Player == Player; });
	if (!Sentence || !FMath::IsFinite(ShareOff) || ShareOff <= 0.f)
	{
		return;
	}
	const float Keep = 1.f - FMath::Clamp(ShareOff, 0.f, 0.9f);
	Sentence->SecondsLeft *= Keep;
	Sentence->OriginalSeconds *= Keep;
}

void FDAInfamyLedger::StoreInLocker(const FDAPlayerKey& Player, FName Land, FName SiteId, FName Policy, TConstArrayView<FDALockedItem> Items,
	double Now)
{
	if (!Player.IsValid() || Items.Num() == 0)
	{
		return;
	}
	FDAGearLocker& Locker = Lockers.FindOrAdd(Player);
	if (Locker.Items.Num() == 0)
	{
		Locker.TakenAt = Now;
	}
	Locker.Player = Player;
	Locker.Land = Land;
	Locker.SiteId = SiteId;
	Locker.Policy = Policy;
	Locker.ReleasedAt = 0.0;
	Locker.Fee = 0;
	for (const FDALockedItem& Item : Items)
	{
		if (Item.ItemId.IsNone() || Item.Count <= 0)
		{
			continue;
		}
		if (FDALockedItem* Same = Locker.Items.FindByPredicate([&Item](const FDALockedItem& Each) { return Each.ItemId == Item.ItemId; }))
		{
			Same->Count += Item.Count;
		}
		else
		{
			Locker.Items.Add(Item);
		}
	}
}

void FDAInfamyLedger::ReleaseLocker(const FDAPlayerKey& Player, int64 Fee, double Now)
{
	if (FDAGearLocker* Locker = Lockers.Find(Player))
	{
		Locker->ReleasedAt = FMath::Max(Now, 1e-3);
		Locker->Fee = FMath::Max<int64>(0, Fee);
	}
}

bool FDAInfamyLedger::TakeLocker(const FDAPlayerKey& Player, FDAGearLocker& Out)
{
	return Lockers.RemoveAndCopyValue(Player, Out);
}

void FDAInfamyLedger::ExpireLockers(double Now, const FDAInfamyRules& Rules, TArray<FDAGearLocker>& OutUnclaimed)
{
	TArray<FDAPlayerKey> Gone;
	for (const TPair<FDAPlayerKey, FDAGearLocker>& Entry : Lockers)
	{
		const FDAGearLocker& Locker = Entry.Value;
		const FDAGearPolicy* Policy = Rules.Gear.Policies.Find(Locker.Policy);
		const FDAGearPolicy& Used = Policy ? *Policy : Rules.Gear.PolicyFor(Locker.Land, NAME_None);
		if (Locker.ReleasedAt > 0.0 && Used.Unclaimed != EDAUnclaimedGear::KeptForever && Now - Locker.ReleasedAt >= Used.UnclaimedSeconds)
		{
			Gone.Add(Entry.Key);
		}
	}
	for (const FDAPlayerKey& Key : Gone)
	{
		FDAGearLocker Locker;
		if (Lockers.RemoveAndCopyValue(Key, Locker))
		{
			OutUnclaimed.Add(MoveTemp(Locker));
		}
	}
}

EDABountyTerms FDAInfamyLedger::GetBountyTerms(const FDAPlayerKey& Target, const FDAInfamyRules& Rules) const
{
	const FDAInfamyRecord* Record = Records.Find(Target);
	if (!Record)
	{
		return Rules.Arrest.Default.DefaultTerms;
	}
	const FName Land = DAInfamyLedgerOptions::MostInfamousLand(*Record);
	return FDAJusticeOptions::TermsFor(Rules.Arrest.PolicyFor(Land), Record->GetWorstCrimeInLand(Land));
}

FDAKillResolution FDAInfamyLedger::CaptureBounties(const FDAPlayerKey& Target, const FDAPlayerKey& Hunter, double Now, const FDAInfamyRules& Rules,
	const FDAPlayerAssociationQuery& Association)
{
	FDAKillResolution Result;
	if (!Target.IsValid() || !Hunter.IsValid() || Target == Hunter)
	{
		return Result;
	}
	const EDABountyTerms Terms = GetBountyTerms(Target, Rules);
	const FDAInfamyRecord* Record = Records.Find(Target);
	const FName Land = Record ? DAInfamyLedgerOptions::MostInfamousLand(*Record) : NAME_None;
	const float Bonus = FMath::Max(0.f, Rules.Arrest.PolicyFor(Land).AliveBonus);
	for (const FDABounty& Bounty : Board.GetBountiesOn(Target))
	{
		EDABountyClaimBlock Block = CheckClaim(Bounty, Hunter, Now, Rules, Association);
		if (Block == EDABountyClaimBlock::None && !FDAJusticeOptions::CaptureClaims(Terms))
		{
			Block = EDABountyClaimBlock::Terms;
		}
		if (Block != EDABountyClaimBlock::None)
		{
			FDABlockedClaim& Blocked = Result.Blocked.AddDefaulted_GetRef();
			Blocked.BountyId = Bounty.BountyId;
			Blocked.Reason = Block;
			continue;
		}
		FDABountyClaim& Claim = Result.Claims.AddDefaulted_GetRef();
		Board.Remove(Bounty.BountyId, &Claim.Bounty);
		Claim.Hunter = Hunter;
		// Brought in alive: the land's bonus on the reward it mints (never on another player's escrow).
		Claim.Bounty.MintedReward += static_cast<int64>(FMath::FloorToDouble(static_cast<double>(Claim.Bounty.MintedReward) * Bonus));
	}
	if (Result.Claims.Num() > 0)
	{
		FClaimEntry& Entry = RecentClaims.AddDefaulted_GetRef();
		Entry.Hunter = Hunter;
		Entry.Target = Target;
		Entry.Time = Now;
	}
	return Result;
}

bool FDAInfamyLedger::FillEscapeContext(const FDAPlayerKey& Player, FDAEscapeContext& Context) const
{
	const FDASentence* Sentence = FindSentence(Player);
	if (!Sentence || !Sentence->IsLockedUp())
	{
		return false;
	}
	Context.bPrison = Sentence->Kind == EDASentenceKind::Prison;
	Context.SecondsServed = FMath::Max(0.f, Sentence->OriginalSeconds - Sentence->SecondsCutByActivities - Sentence->SecondsLeft);
	Context.GuardAlertness = FMath::Max(0.f, Sentence->GuardAlertness);
	const FDACriminalHistory* Known = Histories.Find(Player);
	// Friends made on this stretch count already.
	Context.UnderworldStanding = (Known ? Known->UnderworldStanding : 0.f) + FMath::Max(0.f, Sentence->UnderworldEarned);
	Context.PastEscapes = Known ? Known->Escapes : 0;
	Context.PastFailedEscapes = Known ? Known->FailedEscapes : 0;
	return true;
}

FDAEscapeOutcome FDAInfamyLedger::AttemptEscape(const FDAPlayerKey& Player, FDAEscapeContext Context, float Roll, const FDAInfamyRules& Rules)
{
	FDAEscapeOutcome Outcome;
	const int32 Index = Sentences.IndexOfByPredicate([&Player](const FDASentence& Each) { return Each.Player == Player; });
	if (Index == INDEX_NONE || !FillEscapeContext(Player, Context))
	{
		return Outcome;
	}
	if (!Rules.Justice.Escape.FindMethod(Context.Method))
	{
		Outcome.Result = EDAEscapeResult::TooSoon;
		return Outcome;
	}
	FDASentence& Sentence = Sentences[Index];
	Outcome.Resolution = FDAPrisonLife::ResolveEscape(Context, Roll, Rules.Justice.Escape);
	const FDAEscapeResolution& Resolution = Outcome.Resolution;
	Sentence.GuardAlertness += Resolution.Alertness;
	Outcome.Sentence = Sentence;
	FDACriminalHistory& History = Histories.FindOrAdd(Player);
	switch (Resolution.Kind)
	{
	case EDAEscapeOutcomeKind::Escaped:
		Outcome.Result = EDAEscapeResult::Escaped;
		++History.Escapes;
		// What they made inside is theirs to keep, and a break makes a name.
		History.UnderworldStanding += FMath::Max(0.f, Sentence.UnderworldEarned) + FMath::Max(0.f, Resolution.StandingEarned);
		Sentences.RemoveAt(Index);
		break;
	case EDAEscapeOutcomeKind::Caught:
		Outcome.Result = EDAEscapeResult::Caught;
		++History.FailedEscapes;
		Outcome.SecondsAdded = FMath::Max(0.f, Sentence.OriginalSeconds) * FMath::Max(0.f, Resolution.ExtraShare);
		Sentence.SecondsLeft += Outcome.SecondsAdded;
		Sentence.OriginalSeconds += Outcome.SecondsAdded;
		Outcome.Sentence = Sentence;
		break;
	default:
		Outcome.Result = EDAEscapeResult::Aborted;
		break;
	}
	return Outcome;
}

bool FDAInfamyLedger::FillWagerContext(const FDAPlayerKey& Player, FDAWagerContext& Context) const
{
	const FDASentence* Sentence = FindSentence(Player);
	if (!Sentence || !Sentence->IsLockedUp())
	{
		return false;
	}
	Context.bPrison = Sentence->Kind == EDASentenceKind::Prison;
	const FDACriminalHistory* Known = Histories.Find(Player);
	Context.UnderworldStanding = (Known ? Known->UnderworldStanding : 0.f) + FMath::Max(0.f, Sentence->UnderworldEarned);
	Context.Streak = FMath::Max(0.f, Sentence->WinStreak);
	return true;
}

void FDAInfamyLedger::NoteWager(const FDAPlayerKey& Player, const FDAWagerResolution& Resolution)
{
	FDASentence* Sentence = Sentences.FindByPredicate([&Player](const FDASentence& Each) { return Each.Player == Player; });
	if (!Sentence)
	{
		return;
	}
	Sentence->WinStreak += FMath::Max(0.f, Resolution.StreakAdded);
	if (Resolution.StandingChange >= 0.f)
	{
		Sentence->UnderworldEarned += Resolution.StandingChange;
		return;
	}
	// A spotted cheat loses face: first what this stretch earned, then the name they came in with.
	float Loss = -Resolution.StandingChange;
	const float FromSentence = FMath::Min(Loss, FMath::Max(0.f, Sentence->UnderworldEarned));
	Sentence->UnderworldEarned -= FromSentence;
	Loss -= FromSentence;
	if (Loss > 0.f)
	{
		if (FDACriminalHistory* History = Histories.Find(Player))
		{
			History->UnderworldStanding = FMath::Max(0.f, History->UnderworldStanding - Loss);
		}
	}
}

EDASentenceActivityResult FDAInfamyLedger::SetSentenceActivity(const FDAPlayerKey& Player, FName ActivityId, const FDAInfamyRules& Rules)
{
	if (!Player.IsValid())
	{
		return EDASentenceActivityResult::NoAuthority;
	}
	FDASentence* Sentence = Sentences.FindByPredicate([&Player](const FDASentence& Each) { return Each.Player == Player; });
	if (!Sentence || !Sentence->IsLockedUp())
	{
		return EDASentenceActivityResult::NotServing;
	}
	if (ActivityId.IsNone())
	{
		Sentence->ActivityId = NAME_None;
		Sentence->SecondsAtActivity = 0.f;
		return EDASentenceActivityResult::Success;
	}
	const FDASentenceActivity* Activity = Rules.Justice.FindActivity(ActivityId);
	if (!Activity)
	{
		return EDASentenceActivityResult::UnknownActivity;
	}
	if (!Activity->IsAllowedIn(Sentence->Kind == EDASentenceKind::Prison))
	{
		return EDASentenceActivityResult::NotAllowedHere;
	}
	if (Sentence->ActivityId != ActivityId)
	{
		// A change of work is a rest from the last one.
		Sentence->SecondsAtActivity = 0.f;
	}
	Sentence->ActivityId = ActivityId;
	return EDASentenceActivityResult::Success;
}

float FDAInfamyLedger::ServeSentence(const FDAPlayerKey& Player, float Seconds, bool bInPlace, const FDAInfamyRules& Rules, bool* OutEnded,
	FDASentence* OutServed, float ActivityOutput)
{
	if (OutEnded)
	{
		*OutEnded = false;
	}
	const int32 Index = Sentences.IndexOfByPredicate([&Player](const FDASentence& Sentence) { return Sentence.Player == Player; });
	if (Index == INDEX_NONE || !FMath::IsFinite(Seconds) || Seconds <= 0.f)
	{
		return 0.f;
	}
	FDASentence& Sentence = Sentences[Index];
	Sentence.GuardAlertness = FDAPrisonLife::Decay(Sentence.GuardAlertness, Seconds, Rules.Justice.Escape.AlertnessHalfLifeSeconds);
	Sentence.WinStreak = FDAPrisonLife::Decay(Sentence.WinStreak, Seconds, Rules.Justice.Gambling.StreakHalfLifeSeconds);
	const float Output = FMath::IsFinite(ActivityOutput) ? FMath::Max(0.f, ActivityOutput) : 1.f;
	if (Sentence.Kind == EDASentenceKind::Hindered || bInPlace)
	{
		float Taken = Seconds;
		const FDASentenceActivity* Activity = Sentence.IsLockedUp() ? Rules.Justice.FindActivity(Sentence.ActivityId) : nullptr;
		if (Activity && Activity->IsAllowedIn(Sentence.Kind == EDASentenceKind::Prison))
		{
			// Activities take extra time off, but never more than the cap over the whole sentence.
			const float CapSeconds = FMath::Max(0.f, Sentence.OriginalSeconds) * FMath::Clamp(Rules.Justice.MaxActivityReductionShare, 0.f, 1.f);
			const float RoomLeft = FMath::Max(0.f, CapSeconds - Sentence.SecondsCutByActivities);
			const float Extra = FMath::Min(Seconds * DAInfamyLedgerPrivate::SafeNonNegative(Activity->ExtraSecondsPerSecond) * Output, RoomLeft);
			Sentence.SecondsCutByActivities += Extra;
			Taken += Extra;
			// Only the time actually served at it earns standing, not what the cut skipped.
			const float SecondsAtIt = FMath::Min(Seconds, Sentence.SecondsLeft);
			Sentence.UnderworldEarned += DAInfamyLedgerPrivate::SafeNonNegative(Activity->UnderworldPerHour) * Output * SecondsAtIt / 3600.f;
			Sentence.SecondsAtActivity += Seconds;
		}
		Sentence.SecondsLeft = FMath::Max(0.f, Sentence.SecondsLeft - Taken);
	}
	if (Sentence.SecondsLeft > 0.f)
	{
		return 0.f;
	}
	const FDASentence Served = Sentence;
	Sentences.RemoveAt(Index);
	if (OutEnded)
	{
		*OutEnded = true;
	}
	if (OutServed)
	{
		*OutServed = Served;
	}
	if (Served.IsLockedUp())
	{
		FDACriminalHistory& History = Histories.FindOrAdd(Served.Player);
		History.SentencesServed.FindOrAdd(Served.Crime) += 1;
		if (Served.Kind == EDASentenceKind::Prison)
		{
			++History.PrisonTerms;
		}
		else
		{
			++History.JailTerms;
		}
		History.SecondsServed += FMath::Max(0.f, Served.OriginalSeconds - Served.SecondsCutByActivities);
		History.UnderworldStanding += FMath::Max(0.f, Served.UnderworldEarned);
	}
	return ReduceInfamyInLand(Served.Player, Served.Land, Served.InfamyToClear, Rules);
}

EDARedemptionPath FDAInfamyLedger::GetRedemptionPath(const FDAInfamyRules& Rules, FName Jurisdiction)
{
	if (Jurisdiction.IsNone())
	{
		return EDARedemptionPath::None;
	}
	const EDARedemptionPath* Path = Rules.FactionRedemption.Find(Jurisdiction);
	return Path ? *Path : Rules.DefaultRedemption;
}

namespace DAInfamyLedgerPrivate
{
	double CoinsPerInfamy(const FDAInfamyRules& Rules, EDARedemptionPath Path)
	{
		switch (Path)
		{
		case EDARedemptionPath::Fine: return SafeNonNegative(Rules.FineCoinsPerInfamy);
		case EDARedemptionPath::BloodPrice: return SafeNonNegative(Rules.BloodPriceCoinsPerInfamy);
		default: return 0.0;
		}
	}
}

int64 FDAInfamyLedger::QuoteRedemptionCoins(const FDAInfamyRules& Rules, EDARedemptionPath Path, float Infamy)
{
	const double Rate = DAInfamyLedgerPrivate::CoinsPerInfamy(Rules, Path);
	if (Rate <= 0.0 || !FMath::IsFinite(Infamy) || Infamy <= 0.f)
	{
		return 0;
	}
	const double Coins = FMath::CeilToDouble(static_cast<double>(Infamy) * Rate - 1.0e-6);
	return Coins >= static_cast<double>(MAX_int64) ? MAX_int64 : FMath::Max<int64>(0, static_cast<int64>(Coins));
}

float FDAInfamyLedger::InfamyCoveredBy(const FDAInfamyRules& Rules, EDARedemptionPath Path, int64 Coins)
{
	const double Rate = DAInfamyLedgerPrivate::CoinsPerInfamy(Rules, Path);
	if (Rate <= 0.0 || Coins <= 0)
	{
		return 0.f;
	}
	return static_cast<float>(static_cast<double>(Coins) / Rate);
}

bool FDAInfamyLedger::IsLockedOut(const FDAPlayerKey& Player, FName Jurisdiction, const FDAInfamyRules& Rules) const
{
	return !Jurisdiction.IsNone() && Rules.LockoutFactions.Contains(Jurisdiction) && GetTier(Player, Rules) >= Rules.LockoutTier
		&& Rules.LockoutTier != EDAInfamyTier::Clean;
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

void FDAInfamyLedger::Expire(double Now, const FDAInfamyRules& Rules, TArray<FDABounty>& OutExpired, TArray<FDAPendingCrime>* OutColdCrimes,
	TArray<FAggressionEntry>* OutAssaults)
{
	Board.RemoveExpired(Now, OutExpired);

	PendingCrimes.RemoveAll([Now, OutColdCrimes](const FDAPendingCrime& Crime)
	{
		const bool bCold = Crime.ExpiresAt > 0.0 && Now >= Crime.ExpiresAt;
		if (bCold && OutColdCrimes)
		{
			OutColdCrimes->Add(Crime);
		}
		return bCold;
	});

	const double KillHorizon = FMath::Max(0.f, Rules.RepeatKillWindowSeconds);
	RecentKills.RemoveAll([Now, KillHorizon](const FKillEntry& Entry) { return Now - Entry.Time >= KillHorizon; });

	const double ClaimHorizon = FMath::Max(0.f, Rules.ClaimCooldownSeconds);
	RecentClaims.RemoveAll([Now, ClaimHorizon](const FClaimEntry& Entry) { return Now - Entry.Time >= ClaimHorizon; });

	const double FightHorizon = DAInfamyLedgerPrivate::AggressionExpiry(Rules);
	Aggressions.RemoveAll([Now, FightHorizon, OutAssaults](const FAggressionEntry& Entry)
	{
		const bool bOver = Now - Entry.LastHitAt >= FightHorizon;
		if (bOver && Entry.bAssaultIfNoKill && OutAssaults)
		{
			OutAssaults->Add(Entry);
		}
		return bOver;
	});
}

bool FDAInfamyLedger::IsAssaultHere(const FDAInfamyRules& Rules, const FDALawContext& Law, EDAZoneRiskTier Zone, EDAInfamyTier DefenderTier)
{
	if (!Rules.Justice.bAssaultEnabled || DefenderTier >= EDAInfamyTier::Wanted)
	{
		return false;
	}
	return Law.bInTown || Zone != EDAZoneRiskTier::Full || Rules.Justice.bAssaultInWilds;
}

void FDAInfamyLedger::MarkFightAsAssault(const FDAPlayerKey& Attacker, const FDAPlayerKey& Defender, const FDALawContext& Law, const FVector& Location)
{
	FAggressionEntry* Entry = Aggressions.FindByPredicate([&Attacker, &Defender](const FAggressionEntry& Each)
	{
		return Each.Aggressor == Attacker && Each.Defender == Defender;
	});
	if (Entry)
	{
		Entry->bAssaultIfNoKill = true;
		Entry->Law = Law;
		Entry->Location = Location;
	}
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
	Entry->bAssaultIfNoKill = false;
	Entry->Law = FDALawContext();
	Entry->Location = FVector::ZeroVector;
	return true;
}

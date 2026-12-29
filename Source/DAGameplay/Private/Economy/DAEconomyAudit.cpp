// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Economy/DAEconomyAudit.h"
#include "Economy/DAEconomyJournal.h"

const TCHAR* LexToString(EDAEconomyFindingKind Kind)
{
	switch (Kind)
	{
	case EDAEconomyFindingKind::UnbalancedReason: return TEXT("UnbalancedReason");
	case EDAEconomyFindingKind::UnnamedFlow: return TEXT("UnnamedFlow");
	case EDAEconomyFindingKind::TransferTouchedWorld: return TEXT("TransferTouchedWorld");
	case EDAEconomyFindingKind::WrongWayFaucet: return TEXT("WrongWayFaucet");
	case EDAEconomyFindingKind::WrongWaySink: return TEXT("WrongWaySink");
	case EDAEconomyFindingKind::HolderMismatch: return TEXT("HolderMismatch");
	case EDAEconomyFindingKind::MarketInvariant: return TEXT("MarketInvariant");
	case EDAEconomyFindingKind::OffMarketPair: return TEXT("OffMarketPair");
	case EDAEconomyFindingKind::WashTrading: return TEXT("WashTrading");
	case EDAEconomyFindingKind::Funnelling: return TEXT("Funnelling");
	case EDAEconomyFindingKind::PriceManipulation: return TEXT("PriceManipulation");
	}
	return TEXT("Unknown");
}

FString FDAEconomyFlag::Describe() const
{
	FString Text = FString::Printf(TEXT("[%s%s] %s %s"), bOpen ? TEXT("OPEN") : TEXT("closed"), bAcknowledged ? TEXT(", seen") : TEXT(""),
		LexToString(Kind), *Subject.ToString());
	if (!Other.IsNone())
	{
		Text += FString::Printf(TEXT(" & %s"), *Other.ToString());
	}
	Text += FString::Printf(TEXT(" (%s) score %.2f, %d hit(s), last %lld: %s"), Asset.IsNone() ? TEXT("coin") : *Asset.ToString(),
		Score, Hits, LastAmount, *LastDetail);
	return Text;
}

float FDAEconomyAuditor::Severity(double Magnitude, double Scale)
{
	const double M = FMath::Abs(Magnitude);
	if (M <= 0.0)
	{
		return 0.f;
	}
	return static_cast<float>(1.0 - FMath::Exp(-M / FMath::Max(Scale, 1.0)));
}

void FDAEconomyAuditor::AuditJournal(const FDAEconomyJournal& Journal, const FDAEconomyAuditRules& Rules, TArray<FDAEconomyFinding>& OutFindings)
{
	for (const TPair<FName, FDAEconomyJournal::FAssetDeltas>& ReasonPair : Journal.GetWindow())
	{
		const FName Reason = ReasonPair.Key;
		bool bKnown = false;
		const EDAEconomyReasonKind Kind = Journal.GetKind(Reason, bKnown);
		for (const TPair<FName, FDAEconomyJournal::FHolderDeltas>& AssetPair : ReasonPair.Value)
		{
			const FName Asset = AssetPair.Key;
			int64 Net = 0;
			int64 WorldLeg = 0;
			for (const TPair<FName, int64>& Leg : AssetPair.Value)
			{
				Net += Leg.Value;
				if (Leg.Key == DAEconomyHolders::World)
				{
					WorldLeg += Leg.Value;
				}
			}
			const double Volume = static_cast<double>(Journal.GetWindowVolume(Reason, Asset));
			const double Scale = FMath::Max(static_cast<double>(Asset.IsNone() ? Rules.HoleScaleCoins : Rules.HoleScaleItems),
				Volume * Rules.HoleScaleOfVolume);
			const TCHAR* AssetText = Asset.IsNone() ? TEXT("coin") : *Asset.ToString();

			if (Net != 0)
			{
				FDAEconomyFinding& F = OutFindings.AddDefaulted_GetRef();
				F.Kind = EDAEconomyFindingKind::UnbalancedReason;
				F.Subject = Reason;
				F.Asset = Asset;
				F.Amount = Net;
				F.Severity = Severity(static_cast<double>(Net), Scale);
				F.Detail = FString::Printf(TEXT("%s postings of %s sum to %lld (gross %.0f): %s with no other side"),
					*Reason.ToString(), AssetText, Net, Volume, Net > 0 ? TEXT("made") : TEXT("lost"));
			}
			if (!bKnown)
			{
				FDAEconomyFinding& F = OutFindings.AddDefaulted_GetRef();
				F.Kind = EDAEconomyFindingKind::UnnamedFlow;
				F.Subject = Reason;
				F.Asset = Asset;
				F.Amount = static_cast<int64>(Volume);
				F.Severity = Rules.UnnamedWeight * Severity(Volume, Scale);
				F.Detail = FString::Printf(TEXT("%.0f %s moved under unregistered reason %s"), Volume, AssetText, *Reason.ToString());
				continue;
			}
			if (WorldLeg == 0)
			{
				continue;
			}
			const bool bMade = WorldLeg < 0;
			EDAEconomyFindingKind Wrong = EDAEconomyFindingKind::TransferTouchedWorld;
			bool bWrong = false;
			switch (Kind)
			{
			case EDAEconomyReasonKind::Transfer: bWrong = true; break;
			case EDAEconomyReasonKind::Faucet: bWrong = !bMade; Wrong = EDAEconomyFindingKind::WrongWayFaucet; break;
			case EDAEconomyReasonKind::Sink: bWrong = bMade; Wrong = EDAEconomyFindingKind::WrongWaySink; break;
			case EDAEconomyReasonKind::FaucetOrSink: break;
			}
			if (bWrong)
			{
				FDAEconomyFinding& F = OutFindings.AddDefaulted_GetRef();
				F.Kind = Wrong;
				F.Subject = Reason;
				F.Asset = Asset;
				F.Amount = -WorldLeg;
				F.Severity = Severity(static_cast<double>(WorldLeg), Scale);
				F.Detail = FString::Printf(TEXT("%s (a %s) %s %lld %s"), *Reason.ToString(), LexToString(Kind), bMade ? TEXT("made") : TEXT("destroyed"),
					FMath::Abs(WorldLeg), AssetText);
			}
		}
	}
}

void FDAEconomyAuditor::Reconcile(const TMap<FName, int64>& MeasuredNow, const FDAEconomyJournal& Journal, const FDAEconomyAuditRules& Rules,
	TArray<FDAEconomyFinding>& OutFindings) const
{
	for (const TPair<FName, int64>& Pair : MeasuredNow)
	{
		const int64* Then = Baseline.Find(Pair.Key);
		if (!Then)
		{
			continue;
		}
		const int64 MeasuredChange = Pair.Value - *Then;
		const int64 JournalChange = Journal.GetBalance(Pair.Key);
		const int64 Mismatch = MeasuredChange - JournalChange;
		if (Mismatch == 0)
		{
			continue;
		}
		const double Scale = FMath::Max(static_cast<double>(Rules.MismatchScaleCoins),
			static_cast<double>(FMath::Max(Pair.Value, *Then)) * Rules.MismatchScaleOfHoldings);
		FDAEconomyFinding& F = OutFindings.AddDefaulted_GetRef();
		F.Kind = EDAEconomyFindingKind::HolderMismatch;
		F.Subject = Pair.Key;
		F.Amount = Mismatch;
		F.Severity = Severity(static_cast<double>(Mismatch), Scale);
		F.Detail = FString::Printf(TEXT("%s holds %lld (was %lld, so %+lld) but the journal shows %+lld"), *Pair.Key.ToString(), Pair.Value, *Then,
			MeasuredChange, JournalChange);
	}
}

FString FDAEconomyAuditor::MakeKey(EDAEconomyFindingKind Kind, FName Subject, FName Other, FName Asset)
{
	return FString::Printf(TEXT("%s|%s|%s|%s"), LexToString(Kind), *Subject.ToString(), *Other.ToString(), *Asset.ToString());
}

TArray<FDAEconomyFlag> FDAEconomyAuditor::Absorb(const TArray<FDAEconomyFinding>& Findings, double Now, const FDAEconomyAuditRules& Rules)
{
	const float Alpha = FMath::Clamp(Rules.Smoothing, 0.01f, 1.f);
	TSet<FString> Touched;
	TArray<FDAEconomyFlag> Opened;

	// Several findings of one kind about one thing in one round count once, at the worst of them.
	TMap<FString, const FDAEconomyFinding*> Worst;
	for (const FDAEconomyFinding& Finding : Findings)
	{
		const FString Key = MakeKey(Finding.Kind, Finding.Subject, Finding.Other, Finding.Asset);
		const FDAEconomyFinding** Existing = Worst.Find(Key);
		if (!Existing || (*Existing)->Severity < Finding.Severity)
		{
			Worst.Add(Key, &Finding);
		}
	}
	for (const TPair<FString, const FDAEconomyFinding*>& Pair : Worst)
	{
		const FDAEconomyFinding& Finding = *Pair.Value;
		FDAEconomyFlag* Flag = Flags.Find(Pair.Key);
		if (!Flag)
		{
			Flag = &Flags.Add(Pair.Key);
			Flag->Kind = Finding.Kind;
			Flag->Subject = Finding.Subject;
			Flag->Other = Finding.Other;
			Flag->Asset = Finding.Asset;
			Flag->FirstSeen = Now;
		}
		Flag->Score += Alpha * (FMath::Clamp(Finding.Severity, 0.f, 1.f) - Flag->Score);
		++Flag->Hits;
		Flag->LastSeen = Now;
		Flag->LastAmount = Finding.Amount;
		Flag->LastDetail = Finding.Detail;
		Touched.Add(Pair.Key);
	}

	TArray<FString> Drop;
	for (TPair<FString, FDAEconomyFlag>& Pair : Flags)
	{
		FDAEconomyFlag& Flag = Pair.Value;
		if (!Touched.Contains(Pair.Key))
		{
			Flag.Score *= 1.f - Alpha;
		}
		if (!Flag.bOpen && Flag.Score >= Rules.OpenLevel)
		{
			Flag.bOpen = true;
			Flag.bAcknowledged = false;
			Opened.Add(Flag);
		}
		else if (Flag.bOpen && Flag.Score < Rules.CloseLevel)
		{
			Flag.bOpen = false;
		}
		if (!Flag.bOpen && Flag.Score < 0.01f)
		{
			Drop.Add(Pair.Key);
		}
	}
	for (const FString& Key : Drop)
	{
		Flags.Remove(Key);
	}

	// Over the cap: the quietest closed flags go first. Open flags are never dropped.
	const int32 Cap = FMath::Max(16, Rules.MaxFlags);
	if (Flags.Num() > Cap)
	{
		TArray<TPair<float, FString>> Closed;
		for (const TPair<FString, FDAEconomyFlag>& Pair : Flags)
		{
			if (!Pair.Value.bOpen)
			{
				Closed.Add(TPair<float, FString>(Pair.Value.Score, Pair.Key));
			}
		}
		Closed.Sort([](const TPair<float, FString>& A, const TPair<float, FString>& B) { return A.Key < B.Key; });
		for (int32 i = 0; i < Closed.Num() && Flags.Num() > Cap; ++i)
		{
			Flags.Remove(Closed[i].Value);
		}
	}
	return Opened;
}

int32 FDAEconomyAuditor::NumOpenFlags() const
{
	int32 Count = 0;
	for (const TPair<FString, FDAEconomyFlag>& Pair : Flags)
	{
		Count += Pair.Value.bOpen ? 1 : 0;
	}
	return Count;
}

bool FDAEconomyAuditor::Acknowledge(const FString& Key)
{
	FDAEconomyFlag* Flag = Flags.Find(Key);
	if (!Flag)
	{
		return false;
	}
	Flag->bAcknowledged = true;
	return true;
}

void FDAEconomyAuditor::Restore(const TMap<FName, int64>& InBaseline, const TArray<FDAEconomyFlag>& InFlags)
{
	Baseline = InBaseline;
	Flags.Reset();
	for (const FDAEconomyFlag& Flag : InFlags)
	{
		Flags.Add(MakeKey(Flag.Kind, Flag.Subject, Flag.Other, Flag.Asset), Flag);
	}
}

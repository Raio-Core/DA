// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "PublicWorks/DAPublicWorksPersistence.h"
#include "Persistence/DASaveCodec.h"

namespace DAPublicWorksPersistencePrivate
{
	/** Honour points are kept to a thousandth, as whole numbers, so saves are exact on every platform. */
	constexpr double PointScale = 1000.0;

	bool Fail(FString& OutError, const TCHAR* Reason)
	{
		OutError = Reason;
		return false;
	}

	void WriteCredits(FDASaveWriter& W, const TArray<FDAPublicWorkCredit>& Credits)
	{
		W.WriteU32(static_cast<uint32>(Credits.Num()));
		for (const FDAPublicWorkCredit& Credit : Credits)
		{
			W.WriteString(Credit.Key);
			W.WriteString(Credit.Name);
			W.WriteI64(static_cast<int64>(FMath::RoundToDouble(Credit.Points * PointScale)));
			W.WriteI64(Credit.Coins);
			W.WriteI64(Credit.Units);
		}
	}

	bool ReadCredits(FDASaveReader& R, TArray<FDAPublicWorkCredit>& Out)
	{
		int32 Count = 0;
		if (!R.ReadCount(Count, 28) || Count > DAPublicWorksPersistence::MaxCredits)
		{
			return false;
		}
		for (int32 Index = 0; Index < Count; ++Index)
		{
			FDAPublicWorkCredit& Credit = Out.AddDefaulted_GetRef();
			int64 ScaledPoints = 0;
			if (!R.ReadString(Credit.Key) || !R.ReadString(Credit.Name) || !R.ReadI64(ScaledPoints) || !R.ReadI64(Credit.Coins) || !R.ReadI64(Credit.Units)
				|| Credit.Key.IsEmpty() || ScaledPoints < 0 || Credit.Coins < 0 || Credit.Units < 0)
			{
				return false;
			}
			Credit.Points = static_cast<double>(ScaledPoints) / PointScale;
		}
		return true;
	}
}

void DAPublicWorksPersistence::Write(const TArray<FDAPublicWorkState>& States, const FDAPublicWorksTotals& Totals, int64 LastRegionDay, TArray<uint8>& OutData)
{
	using namespace DAPublicWorksPersistencePrivate;
	FDASaveWriter W;
	W.WriteI64(LastRegionDay);
	W.WriteI64(Totals.CoinIn);
	W.WriteI64(Totals.UnitsIn);
	W.WriteI64(Totals.CoinFromVillages);
	W.WriteI64(Totals.UnitsFromVillages);
	W.WriteI64(Totals.CoinSunk);
	W.WriteI64(Totals.UnitsSunk);
	W.WriteU32(static_cast<uint32>(States.Num()));
	for (const FDAPublicWorkState& State : States)
	{
		W.WriteName(State.WorkId);
		W.WriteFloat(State.Integrity);
		W.WriteBool(State.bRoundOpen);
		W.WriteU32(static_cast<uint32>(State.Lines.Num()));
		for (const FDAPublicWorkLine& Line : State.Lines)
		{
			W.WriteName(Line.ItemId);
			W.WriteI32(Line.Needed);
			W.WriteI32(Line.Pledged);
		}
		W.WriteI64(State.CoinsNeeded);
		W.WriteI64(State.CoinsPledged);
		W.WriteI64(State.LastRolledDay);
		W.WriteI32(State.TimesRestored);
		W.WriteI64(State.LifetimeCoinSunk);
		W.WriteI64(State.LifetimeUnitsSunk);
		W.WriteU8(static_cast<uint8>(State.LastDamageCause));
		W.WriteFloat(static_cast<float>(State.LastDamageWorldHours));
		WriteCredits(W, State.Contributors);
		WriteCredits(W, State.GuildCredits);
	}
	OutData = MoveTemp(W.GetBuffer());
}

bool DAPublicWorksPersistence::Read(uint32 SavedVersion, const TArray<uint8>& Data, TArray<FDAPublicWorkState>& OutStates, FDAPublicWorksTotals& OutTotals,
	int64& OutLastRegionDay, FString& OutError)
{
	using namespace DAPublicWorksPersistencePrivate;
	if (SavedVersion != SectionVersion)
	{
		return Fail(OutError, TEXT("unknown public works section version"));
	}
	FDASaveReader R(Data);
	FDAPublicWorksTotals Totals;
	int64 RegionDay = -1;
	if (!R.ReadI64(RegionDay) || !R.ReadI64(Totals.CoinIn) || !R.ReadI64(Totals.UnitsIn) || !R.ReadI64(Totals.CoinFromVillages)
		|| !R.ReadI64(Totals.UnitsFromVillages) || !R.ReadI64(Totals.CoinSunk) || !R.ReadI64(Totals.UnitsSunk))
	{
		return Fail(OutError, TEXT("public works totals are damaged"));
	}
	if (RegionDay < -1 || Totals.CoinIn < 0 || Totals.UnitsIn < 0 || Totals.CoinFromVillages < 0 || Totals.UnitsFromVillages < 0
		|| Totals.CoinSunk < 0 || Totals.UnitsSunk < 0 || Totals.CoinFromVillages > Totals.CoinIn || Totals.UnitsFromVillages > Totals.UnitsIn)
	{
		return Fail(OutError, TEXT("public works totals out of range"));
	}
	int32 NumWorks = 0;
	if (!R.ReadCount(NumWorks, 40) || NumWorks > MaxWorks)
	{
		return Fail(OutError, TEXT("public works count is damaged"));
	}
	TArray<FDAPublicWorkState> States;
	TSet<FName> Seen;
	int64 CoinHeld = 0;
	int64 UnitsHeld = 0;
	int64 CoinSunk = 0;
	int64 UnitsSunk = 0;
	for (int32 WorkIndex = 0; WorkIndex < NumWorks; ++WorkIndex)
	{
		FDAPublicWorkState& State = States.AddDefaulted_GetRef();
		int32 NumLines = 0;
		if (!R.ReadName(State.WorkId) || !R.ReadFloat(State.Integrity) || !R.ReadBool(State.bRoundOpen) || !R.ReadCount(NumLines, 12) || NumLines > MaxLines)
		{
			return Fail(OutError, TEXT("a public work is damaged"));
		}
		if (State.WorkId.IsNone() || Seen.Contains(State.WorkId) || !FMath::IsFinite(State.Integrity) || State.Integrity < 0.f || State.Integrity > 100.f)
		{
			return Fail(OutError, TEXT("a public work has a bad id or integrity"));
		}
		Seen.Add(State.WorkId);
		for (int32 LineIndex = 0; LineIndex < NumLines; ++LineIndex)
		{
			FDAPublicWorkLine& Line = State.Lines.AddDefaulted_GetRef();
			if (!R.ReadName(Line.ItemId) || !R.ReadI32(Line.Needed) || !R.ReadI32(Line.Pledged)
				|| Line.ItemId.IsNone() || Line.Needed < 0 || Line.Pledged < 0 || Line.Pledged > Line.Needed)
			{
				return Fail(OutError, TEXT("a repair line is damaged"));
			}
		}
		uint8 Cause = 0;
		float DamageHours = 0.f;
		if (!R.ReadI64(State.CoinsNeeded) || !R.ReadI64(State.CoinsPledged) || !R.ReadI64(State.LastRolledDay) || !R.ReadI32(State.TimesRestored)
			|| !R.ReadI64(State.LifetimeCoinSunk) || !R.ReadI64(State.LifetimeUnitsSunk) || !R.ReadU8(Cause) || !R.ReadFloat(DamageHours))
		{
			return Fail(OutError, TEXT("a public work is damaged"));
		}
		if (State.CoinsNeeded < 0 || State.CoinsPledged < 0 || State.CoinsPledged > State.CoinsNeeded || State.LastRolledDay < -1 || State.TimesRestored < 0
			|| State.LifetimeCoinSunk < 0 || State.LifetimeUnitsSunk < 0 || Cause > static_cast<uint8>(EDAPublicWorkDamageCause::Admin)
			|| !FMath::IsFinite(DamageHours) || DamageHours < 0.f || (!State.bRoundOpen && (State.Lines.Num() > 0 || State.CoinsNeeded > 0)))
		{
			return Fail(OutError, TEXT("a public work has values out of range"));
		}
		State.LastDamageCause = static_cast<EDAPublicWorkDamageCause>(Cause);
		State.LastDamageWorldHours = DamageHours;
		if (!ReadCredits(R, State.Contributors) || !ReadCredits(R, State.GuildCredits))
		{
			return Fail(OutError, TEXT("an honour board is damaged"));
		}
		CoinHeld += State.CoinsPledged;
		UnitsHeld += State.PledgedUnits();
		CoinSunk += State.LifetimeCoinSunk;
		UnitsSunk += State.LifetimeUnitsSunk;
	}
	if (R.HasFailed() || !R.IsAtEnd())
	{
		return Fail(OutError, TEXT("public works section has trailing or missing bytes"));
	}
	// The books must balance: everything that came in is pledged or was used up by a work still on the list.
	if (Totals.CoinIn != CoinHeld + Totals.CoinSunk || Totals.UnitsIn != UnitsHeld + Totals.UnitsSunk || Totals.CoinSunk != CoinSunk || Totals.UnitsSunk != UnitsSunk)
	{
		return Fail(OutError, TEXT("public works totals do not add up"));
	}
	OutStates = MoveTemp(States);
	OutTotals = Totals;
	OutLastRegionDay = RegionDay;
	return true;
}

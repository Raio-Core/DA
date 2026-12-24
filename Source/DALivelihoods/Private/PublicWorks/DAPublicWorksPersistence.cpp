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
	W.WriteI64(Totals.CoinTaken);
	W.WriteI64(Totals.UnitsTaken);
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
		W.WriteI64(State.LifetimeCoinTaken);
		W.WriteI64(State.LifetimeUnitsTaken);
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
	if (SavedVersion != 1 && SavedVersion != SectionVersion)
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
	const bool bHasTaken = SavedVersion >= 2;
	if (bHasTaken && (!R.ReadI64(Totals.CoinTaken) || !R.ReadI64(Totals.UnitsTaken)))
	{
		return Fail(OutError, TEXT("public works totals are damaged"));
	}
	if (RegionDay < -1 || Totals.CoinIn < 0 || Totals.UnitsIn < 0 || Totals.CoinFromVillages < 0 || Totals.UnitsFromVillages < 0
		|| Totals.CoinSunk < 0 || Totals.UnitsSunk < 0 || Totals.CoinTaken < 0 || Totals.UnitsTaken < 0 || Totals.CoinFromVillages > Totals.CoinIn || Totals.UnitsFromVillages > Totals.UnitsIn)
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
	int64 CoinTaken = 0;
	int64 UnitsTaken = 0;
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
			|| !R.ReadI64(State.LifetimeCoinSunk) || !R.ReadI64(State.LifetimeUnitsSunk)
			|| (bHasTaken && (!R.ReadI64(State.LifetimeCoinTaken) || !R.ReadI64(State.LifetimeUnitsTaken))) || !R.ReadU8(Cause) || !R.ReadFloat(DamageHours))
		{
			return Fail(OutError, TEXT("a public work is damaged"));
		}
		if (State.CoinsNeeded < 0 || State.CoinsPledged < 0 || State.CoinsPledged > State.CoinsNeeded || State.LastRolledDay < -1 || State.TimesRestored < 0
			|| State.LifetimeCoinSunk < 0 || State.LifetimeUnitsSunk < 0 || State.LifetimeCoinTaken < 0 || State.LifetimeUnitsTaken < 0
			|| Cause > static_cast<uint8>(EDAPublicWorkDamageCause::Sabotage)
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
		CoinTaken += State.LifetimeCoinTaken;
		UnitsTaken += State.LifetimeUnitsTaken;
	}
	if (R.HasFailed() || !R.IsAtEnd())
	{
		return Fail(OutError, TEXT("public works section has trailing or missing bytes"));
	}
	// The books must balance: everything that came in is pledged, was used up, or was carried off from a work still on the list.
	if (Totals.CoinIn != CoinHeld + Totals.CoinSunk + Totals.CoinTaken || Totals.UnitsIn != UnitsHeld + Totals.UnitsSunk + Totals.UnitsTaken
		|| Totals.CoinSunk != CoinSunk || Totals.UnitsSunk != UnitsSunk || Totals.CoinTaken != CoinTaken || Totals.UnitsTaken != UnitsTaken)
	{
		return Fail(OutError, TEXT("public works totals do not add up"));
	}
	OutStates = MoveTemp(States);
	OutTotals = Totals;
	OutLastRegionDay = RegionDay;
	return true;
}

// ---- Sabotage section ----

namespace DAPublicWorksSabotagePersistencePrivate
{
	/** World hours are saved as whole thousandths so saves are exact on every platform. */
	constexpr double MilliHours = 1000.0;

	void WriteHours(FDASaveWriter& W, double Hours)
	{
		W.WriteI64(static_cast<int64>(FMath::RoundToDouble(FMath::Max(0.0, Hours) * MilliHours)));
	}

	bool ReadHours(FDASaveReader& R, double& Out)
	{
		int64 Scaled = 0;
		if (!R.ReadI64(Scaled) || Scaled < 0)
		{
			return false;
		}
		Out = static_cast<double>(Scaled) / MilliHours;
		return true;
	}

	void WriteDecaying(FDASaveWriter& W, const FDAPublicWorkDecaying& Value)
	{
		W.WriteFloat(Value.Value);
		WriteHours(W, Value.AtHours);
	}

	bool ReadDecaying(FDASaveReader& R, FDAPublicWorkDecaying& Out)
	{
		return R.ReadFloat(Out.Value) && FMath::IsFinite(Out.Value) && Out.Value >= 0.f && ReadHours(R, Out.AtHours);
	}

	bool GoodAmount(float Value)
	{
		return FMath::IsFinite(Value) && Value >= 0.f && Value < 1.0e7f;
	}

	bool FailSabotage(FString& OutError, const TCHAR* Reason)
	{
		OutError = Reason;
		return false;
	}
}

void DAPublicWorksSabotagePersistence::Write(const FDAPublicWorksSabotage& Sabotage, TArray<uint8>& OutData)
{
	using namespace DAPublicWorksSabotagePersistencePrivate;
	FDASaveWriter W;
	const TArray<FDAPublicWorkSabotageState> States = Sabotage.GetSortedStates();
	W.WriteU32(static_cast<uint32>(States.Num()));
	for (const FDAPublicWorkSabotageState& State : States)
	{
		W.WriteName(State.WorkId);
		WriteHours(W, State.JamUntilHours);
		W.WriteFloat(State.PoisonDays);
		W.WriteFloat(State.PoisonPotency);
		W.WriteFloat(State.Weakness);
		W.WriteFloat(State.HarmToday);
		W.WriteI64(State.HarmDay);
		WriteDecaying(W, State.Urgency);
		W.WriteI64(State.LastReactedDay);
		W.WriteI32(State.TimesSabotaged);
	}
	const TArray<TPair<FName, FDAPublicWorkDecaying>> Alert = Sabotage.GetSortedAlertness();
	W.WriteU32(static_cast<uint32>(Alert.Num()));
	for (const TPair<FName, FDAPublicWorkDecaying>& Pair : Alert)
	{
		W.WriteName(Pair.Key);
		WriteDecaying(W, Pair.Value);
	}
	const TArray<TPair<FString, FDAPublicWorkDecaying>> Known = Sabotage.GetSortedRecords();
	W.WriteU32(static_cast<uint32>(Known.Num()));
	for (const TPair<FString, FDAPublicWorkDecaying>& Pair : Known)
	{
		W.WriteString(Pair.Key);
		WriteDecaying(W, Pair.Value);
	}
	OutData = MoveTemp(W.GetBuffer());
}

bool DAPublicWorksSabotagePersistence::Read(uint32 SavedVersion, const TArray<uint8>& Data, FDAPublicWorksSabotage& Out, FString& OutError)
{
	using namespace DAPublicWorksSabotagePersistencePrivate;
	if (SavedVersion != SectionVersion)
	{
		return FailSabotage(OutError, TEXT("unknown public works sabotage section version"));
	}
	FDASaveReader R(Data);
	int32 NumStates = 0;
	if (!R.ReadCount(NumStates, 40) || NumStates > MaxEntries)
	{
		return FailSabotage(OutError, TEXT("sabotage work count is damaged"));
	}
	TArray<FDAPublicWorkSabotageState> States;
	TSet<FName> SeenWorks;
	for (int32 Index = 0; Index < NumStates; ++Index)
	{
		FDAPublicWorkSabotageState& State = States.AddDefaulted_GetRef();
		if (!R.ReadName(State.WorkId) || !ReadHours(R, State.JamUntilHours) || !R.ReadFloat(State.PoisonDays) || !R.ReadFloat(State.PoisonPotency)
			|| !R.ReadFloat(State.Weakness) || !R.ReadFloat(State.HarmToday) || !R.ReadI64(State.HarmDay) || !ReadDecaying(R, State.Urgency)
			|| !R.ReadI64(State.LastReactedDay) || !R.ReadI32(State.TimesSabotaged))
		{
			return FailSabotage(OutError, TEXT("a sabotaged work is damaged"));
		}
		if (State.WorkId.IsNone() || SeenWorks.Contains(State.WorkId) || !GoodAmount(State.PoisonDays) || !GoodAmount(State.PoisonPotency)
			|| !GoodAmount(State.Weakness) || !GoodAmount(State.HarmToday) || State.HarmDay < -1 || State.LastReactedDay < -1 || State.TimesSabotaged < 0)
		{
			return FailSabotage(OutError, TEXT("a sabotaged work has values out of range"));
		}
		SeenWorks.Add(State.WorkId);
	}
	int32 NumAlert = 0;
	if (!R.ReadCount(NumAlert, 12) || NumAlert > MaxEntries)
	{
		return FailSabotage(OutError, TEXT("village alertness is damaged"));
	}
	TArray<TPair<FName, FDAPublicWorkDecaying>> Alert;
	TSet<FName> SeenRegions;
	for (int32 Index = 0; Index < NumAlert; ++Index)
	{
		TPair<FName, FDAPublicWorkDecaying> Pair;
		if (!R.ReadName(Pair.Key) || !ReadDecaying(R, Pair.Value) || Pair.Key.IsNone() || SeenRegions.Contains(Pair.Key))
		{
			return FailSabotage(OutError, TEXT("village alertness is damaged"));
		}
		SeenRegions.Add(Pair.Key);
		Alert.Add(Pair);
	}
	int32 NumKnown = 0;
	if (!R.ReadCount(NumKnown, 16) || NumKnown > MaxEntries)
	{
		return FailSabotage(OutError, TEXT("saboteur records are damaged"));
	}
	TArray<TPair<FString, FDAPublicWorkDecaying>> Known;
	TSet<FString> SeenPlayers;
	for (int32 Index = 0; Index < NumKnown; ++Index)
	{
		TPair<FString, FDAPublicWorkDecaying> Pair;
		if (!R.ReadString(Pair.Key) || !ReadDecaying(R, Pair.Value) || Pair.Key.IsEmpty() || SeenPlayers.Contains(Pair.Key))
		{
			return FailSabotage(OutError, TEXT("saboteur records are damaged"));
		}
		SeenPlayers.Add(Pair.Key);
		Known.Add(Pair);
	}
	if (R.HasFailed() || !R.IsAtEnd())
	{
		return FailSabotage(OutError, TEXT("public works sabotage section has trailing or missing bytes"));
	}
	Out.Restore(MoveTemp(States), MoveTemp(Alert), MoveTemp(Known));
	return true;
}

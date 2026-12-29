// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Renown/DARenownTypes.h"
#include "DALivelihoodPersistence.h"
#include "Persistence/DASaveCodec.h"

// ---- Ledger ----

void FDARenownLedger::AddMorality(FName Player, float Delta)
{
	if (Player.IsNone() || !FMath::IsFinite(Delta) || Delta == 0.f)
	{
		return;
	}
	float& Value = Morality.FindOrAdd(Player);
	Value = MoralityCurve.Apply(Value, Delta);
}

void FDARenownLedger::AddHiddenCrime(const FDAHiddenCrime& Crime, int32 MaxCrimes)
{
	HiddenCrimes.Add(Crime);
	const int32 Over = HiddenCrimes.Num() - FMath::Max(1, MaxCrimes);
	if (Over > 0)
	{
		HiddenCrimes.RemoveAt(0, Over);
	}
}

void FDARenownLedger::StepHiddenCrimes(float Seconds, TFunctionRef<bool(const FDAHiddenCrime&)> IsKnown, TArray<FDAHiddenCrime>& OutKnown)
{
	for (int32 Index = 0; Index < HiddenCrimes.Num();)
	{
		FDAHiddenCrime& Crime = HiddenCrimes[Index];
		Crime.SecondsLeft -= FMath::Max(0.f, Seconds);
		const bool bKnown = IsKnown(Crime);
		if (bKnown)
		{
			OutKnown.Add(Crime);
		}
		if (bKnown || Crime.SecondsLeft <= 0.f)
		{
			HiddenCrimes.RemoveAt(Index);
		}
		else
		{
			++Index;
		}
	}
}

// ---- Rules ----

EDARenownAttitude FDARenownLogic::GetAttitude(float Renown, const FDARenownReaction& Reaction)
{
	if (Renown <= Reaction.HostileAt && Renown < 0.f)
	{
		return EDARenownAttitude::Hostile;
	}
	return Renown >= Reaction.FriendlyAt && Renown > 0.f ? EDARenownAttitude::Friendly : EDARenownAttitude::Neutral;
}

int32 FDARenownLogic::ShopPercent(float Renown, const FDARenownReaction& Reaction)
{
	if (GetAttitude(Renown, Reaction) == EDARenownAttitude::Friendly)
	{
		const float Span = Reaction.BestDiscountAt - Reaction.FriendlyAt;
		const float Alpha = Span > KINDA_SMALL_NUMBER ? FMath::Clamp((Renown - Reaction.FriendlyAt) / Span, 0.f, 1.f) : 1.f;
		const float Best = static_cast<float>(FMath::Max(Reaction.FriendlyDiscountPercent, Reaction.BestDiscountPercent));
		return FMath::RoundToInt32(FMath::Lerp(static_cast<float>(Reaction.FriendlyDiscountPercent), Best, Alpha));
	}
	if (Renown < 0.f)
	{
		const float Alpha = Reaction.HostileAt < -KINDA_SMALL_NUMBER ? FMath::Clamp(Renown / Reaction.HostileAt, 0.f, 1.f) : 1.f;
		return -FMath::RoundToInt32(Alpha * Reaction.WorstSurchargePercent);
	}
	return 0;
}

const FDARenownTitle* FDARenownLogic::PickTitle(const TArray<FDARenownTitle>& Titles, FName Faction, float Renown)
{
	const FDARenownTitle* Best = nullptr;
	for (const FDARenownTitle& Title : Titles)
	{
		if ((!Title.Faction.IsNone() && Title.Faction != Faction) || !Title.IsEarnedAt(Renown))
		{
			continue;
		}
		const float Gate = FMath::Abs(Title.Renown);
		const float BestGate = Best ? FMath::Abs(Best->Renown) : 0.f;
		if (!Best || Gate > BestGate || (Gate == BestGate && Best->Faction.IsNone() && !Title.Faction.IsNone()))
		{
			Best = &Title;
		}
	}
	return Best;
}

int64 FDARenownLogic::AmnestyCost(float Renown, float Infamy, const FDAAmnestyRules& Rules)
{
	const double Below = FMath::Max(0.0, -static_cast<double>(Renown));
	const double Crimes = FMath::Max(0.0, static_cast<double>(Infamy));
	if (!Rules.bEnabled || (Below <= 0.0 && Crimes <= 0.0))
	{
		return 0;
	}
	const double Extra = Below * FMath::Max(0.f, Rules.CoinsPerRenownBelowZero) + Crimes * FMath::Max(0.f, Rules.CoinsPerInfamy);
	return FMath::Max<int64>(1, Rules.BaseCoins) + static_cast<int64>(FMath::CeilToDouble(Extra));
}

float FDARenownLogic::RenownAfterAmnesty(float Renown, float Gain, const FDARenownReaction& Reaction, const FDAAmnestyRules& Rules)
{
	if (Renown >= 0.f)
	{
		return Renown;
	}
	const float Clear = Reaction.HostileAt + FMath::Max(1.f, Rules.ClearOfHostile);
	return FMath::Min(0.f, FMath::Max(Renown + FMath::Max(0.f, Gain), Clear));
}

// ---- Saving ----

namespace DARenownPersistencePrivate
{
	constexpr int32 MaxMoralityEntries = 1000000;
	constexpr int32 MaxSavedCrimes = 100000;
	/** A name is at least its 4-byte length. */
	constexpr int32 SmallestName = 4;
	constexpr uint8 LastDeed = static_cast<uint8>(EDARenownDeed::PaidAmnesty);

	bool Refuse(FString& OutError, const TCHAR* Reason)
	{
		OutError = Reason;
		return false;
	}
}

void DARenownPersistence::Write(const FDARenownLedger& Ledger, TArray<uint8>& OutData)
{
	TArray<FName> Players;
	Ledger.Morality.GetKeys(Players);
	Players.RemoveAll([](const FName& Key) { return !DALivelihoodKeys::IsSaved(Key); });
	Players.Sort(FNameLexicalLess());

	FDASaveWriter W;
	W.WriteI32(Players.Num());
	for (const FName Player : Players)
	{
		W.WriteName(Player);
		W.WriteFloat(Ledger.Morality[Player]);
	}

	TArray<FDAHiddenCrime> Crimes = Ledger.HiddenCrimes;
	Crimes.RemoveAll([](const FDAHiddenCrime& Crime) { return !DALivelihoodKeys::IsSaved(Crime.Killer); });
	W.WriteI32(Crimes.Num());
	for (const FDAHiddenCrime& Crime : Crimes)
	{
		W.WriteName(Crime.Killer);
		W.WriteName(Crime.Faction);
		W.WriteName(Crime.Region);
		W.WriteU8(static_cast<uint8>(Crime.Deed));
		W.WriteI64(Crime.FactId);
		W.WriteI64(Crime.KillerPersonId);
		W.WriteFloat(Crime.SecondsLeft);
	}
	OutData = W.GetBuffer();
}

bool DARenownPersistence::Read(uint32 SavedVersion, const TArray<uint8>& Data, FDARenownLedger& OutLedger, FString& OutError)
{
	using namespace DARenownPersistencePrivate;
	if (SavedVersion != SectionVersion)
	{
		return Refuse(OutError, TEXT("renown section is from an unknown version"));
	}
	FDASaveReader R(Data);
	FDARenownLedger Loaded;
	Loaded.MoralityCurve = OutLedger.MoralityCurve;
	int32 PlayerCount = 0;
	if (!R.ReadCount(PlayerCount, SmallestName + 4) || PlayerCount > MaxMoralityEntries)
	{
		return Refuse(OutError, TEXT("renown section header is bad"));
	}
	for (int32 Index = 0; Index < PlayerCount; ++Index)
	{
		FName Player;
		float Value = 0.f;
		if (!R.ReadName(Player) || !R.ReadFloat(Value) || Player.IsNone() || Loaded.Morality.Contains(Player)
			|| !FMath::IsFinite(Value))
		{
			return Refuse(OutError, TEXT("morality entry is bad"));
		}
		Loaded.Morality.Add(Player, Value);
	}
	int32 CrimeCount = 0;
	if (!R.ReadCount(CrimeCount, SmallestName * 3 + 1 + 8 + 8 + 4) || CrimeCount > MaxSavedCrimes)
	{
		return Refuse(OutError, TEXT("hidden crime count is bad"));
	}
	for (int32 Index = 0; Index < CrimeCount; ++Index)
	{
		FDAHiddenCrime Crime;
		uint8 Deed = 0;
		if (!R.ReadName(Crime.Killer) || !R.ReadName(Crime.Faction) || !R.ReadName(Crime.Region) || !R.ReadU8(Deed)
			|| !R.ReadI64(Crime.FactId) || !R.ReadI64(Crime.KillerPersonId) || !R.ReadFloat(Crime.SecondsLeft))
		{
			return Refuse(OutError, TEXT("hidden crime is truncated"));
		}
		if (Crime.Killer.IsNone() || Crime.Faction.IsNone() || Crime.Region.IsNone() || Deed > LastDeed || Crime.FactId <= 0
			|| Crime.KillerPersonId <= 0 || !FMath::IsFinite(Crime.SecondsLeft))
		{
			return Refuse(OutError, TEXT("hidden crime has bad values"));
		}
		Crime.Deed = static_cast<EDARenownDeed>(Deed);
		Loaded.HiddenCrimes.Add(Crime);
	}
	if (!R.IsAtEnd())
	{
		return Refuse(OutError, TEXT("renown section has extra bytes"));
	}
	OutLedger = MoveTemp(Loaded);
	return true;
}

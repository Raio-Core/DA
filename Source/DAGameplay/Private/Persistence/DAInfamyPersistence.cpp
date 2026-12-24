// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Persistence/DAInfamyPersistence.h"
#include "Persistence/DASaveCodec.h"

namespace DAInfamyPersistenceInternal
{
	/** Saved times are milliseconds relative to the save; about 292 million years either way fits. */
	constexpr double MaxOffsetSeconds = 1.0e12;

	int64 ToOffsetMs(double Time, double Now)
	{
		const double Offset = FMath::Clamp(Time - Now, -MaxOffsetSeconds, MaxOffsetSeconds);
		return FMath::IsFinite(Offset) ? static_cast<int64>(FMath::FloorToDouble(Offset * 1000.0 + 0.5)) : 0;
	}

	bool FromOffsetMs(int64 OffsetMs, double Now, double& OutTime)
	{
		const double Offset = static_cast<double>(OffsetMs) / 1000.0;
		if (Offset < -MaxOffsetSeconds || Offset > MaxOffsetSeconds)
		{
			return false;
		}
		OutTime = Now + Offset;
		return true;
	}

	bool ReadKey(FDASaveReader& R, FDAPlayerKey& Out)
	{
		return R.ReadString(Out.Id);
	}

	bool ReadTime(FDASaveReader& R, double Now, double& Out)
	{
		int64 OffsetMs = 0;
		return R.ReadI64(OffsetMs) && FromOffsetMs(OffsetMs, Now, Out);
	}

	bool CheckedAdd(int64& InOutTotal, int64 Amount)
	{
		if (Amount < 0 || InOutTotal > MAX_int64 - Amount)
		{
			return false;
		}
		InOutTotal += Amount;
		return true;
	}

	bool Fail(FString& OutError, const TCHAR* Reason)
	{
		OutError = Reason;
		return false;
	}
}

void DAInfamyPersistence::Write(const FDAInfamyLedger& Ledger, const FDABountyPayouts& Payouts, double Now, TArray<uint8>& OutData)
{
	WriteAsVersion(Ledger, Payouts, Now, SectionVersion, OutData);
}

void DAInfamyPersistence::WriteAsVersion(const FDAInfamyLedger& Ledger, const FDABountyPayouts& Payouts, double Now, uint32 Version,
	TArray<uint8>& OutData)
{
	using namespace DAInfamyPersistenceInternal;
	FDASaveWriter W;

	// ---- Records (sorted by key so the same data always gives the same bytes) ----
	TArray<FDAPlayerKey> Keys;
	Ledger.Records.GetKeys(Keys);
	Keys.Sort([](const FDAPlayerKey& A, const FDAPlayerKey& B) { return A.Id < B.Id; });
	W.WriteU32(Keys.Num());
	for (const FDAPlayerKey& Key : Keys)
	{
		const FDAInfamyRecord& Record = Ledger.Records[Key];
		W.WriteString(Key.Id);
		W.WriteFloat(Record.Infamy);
		W.WriteFloat(Record.SecondsUntilDecay);
		W.WriteU8(static_cast<uint8>(Record.BountyTier));
		W.WriteU32(Record.RecentVictims.Num());
		for (const FDAPlayerKey& Victim : Record.RecentVictims)
		{
			W.WriteString(Victim.Id);
		}
		// Version 3: infamy per faction land, sorted so the same data gives the same bytes.
		if (Version < 3)
		{
			continue;
		}
		TArray<FName> Lands;
		Record.InfamyByLand.GetKeys(Lands);
		Lands.Sort([](const FName& A, const FName& B) { return A.ToString() < B.ToString(); });
		W.WriteU32(Lands.Num());
		for (const FName& Land : Lands)
		{
			W.WriteString(Land.IsNone() ? FString() : Land.ToString());
			W.WriteFloat(Record.InfamyByLand[Land]);
		}
	}

	// ---- Board (in board order: oldest first is part of the rules) ----
	W.WriteI64(Ledger.Board.NextBountyId);
	W.WriteU32(Ledger.Board.Bounties.Num());
	for (const FDABounty& Bounty : Ledger.Board.Bounties)
	{
		W.WriteI64(Bounty.BountyId);
		W.WriteString(Bounty.Target.Id);
		W.WriteU8(static_cast<uint8>(Bounty.Source));
		W.WriteString(Bounty.Funder.Id);
		W.WriteI64(Bounty.EscrowedCoins);
		W.WriteI64(Bounty.MintedReward);
		W.WriteU8(static_cast<uint8>(Bounty.Tier));
		W.WriteI64(ToOffsetMs(Bounty.PostedAt, Now));
		// ExpiresAt 0 means "never", which is not a time to rebase.
		const bool bExpires = Bounty.ExpiresAt > 0.0;
		W.WriteBool(bExpires);
		W.WriteI64(bExpires ? ToOffsetMs(Bounty.ExpiresAt, Now) : 0);
	}

	// ---- Anti-abuse histories ----
	W.WriteU32(Ledger.RecentKills.Num());
	for (const FDAInfamyLedger::FKillEntry& Kill : Ledger.RecentKills)
	{
		W.WriteString(Kill.Killer.Id);
		W.WriteString(Kill.Victim.Id);
		W.WriteI64(ToOffsetMs(Kill.Time, Now));
	}
	W.WriteU32(Ledger.RecentClaims.Num());
	for (const FDAInfamyLedger::FClaimEntry& Claim : Ledger.RecentClaims)
	{
		W.WriteString(Claim.Hunter.Id);
		W.WriteString(Claim.Target.Id);
		W.WriteI64(ToOffsetMs(Claim.Time, Now));
	}

	// ---- Owed payments ----
	W.WriteU32(Payouts.Owed.Num());
	for (const FDAOwedBountyPayment& Payment : Payouts.Owed)
	{
		W.WriteString(Payment.Player.Id);
		W.WriteI64(Payment.Amount);
		W.WriteU8(static_cast<uint8>(Payment.Reason));
	}

	if (Version < 2)
	{
		OutData = W.GetBuffer();
		return;
	}

	// ---- Pending crimes (version 2; oldest first, which is the order they are dropped in) ----
	W.WriteI64(Ledger.NextCrimeId);
	W.WriteU32(Ledger.PendingCrimes.Num());
	for (const FDAPendingCrime& Crime : Ledger.PendingCrimes)
	{
		W.WriteI64(Crime.CrimeId);
		W.WriteString(Crime.Killer.Id);
		W.WriteString(Crime.Victim.Id);
		W.WriteFloat(Crime.Infamy);
		W.WriteString(Crime.Law.Region.IsNone() ? FString() : Crime.Law.Region.ToString());
		W.WriteString(Crime.Law.Jurisdiction.IsNone() ? FString() : Crime.Law.Jurisdiction.ToString());
		W.WriteBool(Crime.Law.bInTown);
		W.WriteBool(Crime.Law.bMarketDay);
		W.WriteI64(ToOffsetMs(Crime.CommittedAt, Now));
		// ExpiresAt 0 means "never", which is not a time to rebase.
		const bool bExpires = Crime.ExpiresAt > 0.0;
		W.WriteBool(bExpires);
		W.WriteI64(bExpires ? ToOffsetMs(Crime.ExpiresAt, Now) : 0);
		W.WriteI64(Crime.WitnessFactId);
		W.WriteI64(Crime.KillerPersonId);
	}

	// ---- Sentences (version 3) ----
	if (Version < 3)
	{
		OutData = W.GetBuffer();
		return;
	}
	W.WriteU32(Ledger.Sentences.Num());
	for (const FDASentence& Sentence : Ledger.Sentences)
	{
		W.WriteString(Sentence.Player.Id);
		W.WriteString(Sentence.Land.IsNone() ? FString() : Sentence.Land.ToString());
		W.WriteU8(static_cast<uint8>(Sentence.Kind));
		W.WriteFloat(Sentence.InfamyToClear);
		W.WriteFloat(Sentence.SecondsLeft);
	}

	// ---- Justice (version 4): kinds of crime, sentence details and criminal histories ----
	if (Version < 4)
	{
		OutData = W.GetBuffer();
		return;
	}
	// Worst crime per land, for records that have any (same key order as the records).
	TArray<FDAPlayerKey> KindKeys;
	for (const FDAPlayerKey& Key : Keys)
	{
		if (Ledger.Records[Key].WorstCrimeByLand.Num() > 0)
		{
			KindKeys.Add(Key);
		}
	}
	W.WriteU32(KindKeys.Num());
	for (const FDAPlayerKey& Key : KindKeys)
	{
		const FDAInfamyRecord& Record = Ledger.Records[Key];
		TArray<FName> KindLands;
		Record.WorstCrimeByLand.GetKeys(KindLands);
		KindLands.Sort([](const FName& A, const FName& B) { return A.ToString() < B.ToString(); });
		W.WriteString(Key.Id);
		W.WriteU32(KindLands.Num());
		for (const FName& Land : KindLands)
		{
			W.WriteString(Land.IsNone() ? FString() : Land.ToString());
			W.WriteU8(static_cast<uint8>(Record.WorstCrimeByLand[Land]));
		}
	}
	// One kind per pending crime, in the same order as above.
	W.WriteU32(Ledger.PendingCrimes.Num());
	for (const FDAPendingCrime& Crime : Ledger.PendingCrimes)
	{
		W.WriteU8(static_cast<uint8>(Crime.Kind));
	}
	// Sentence details, in the same order as the sentences above.
	W.WriteU32(Ledger.Sentences.Num());
	for (const FDASentence& Sentence : Ledger.Sentences)
	{
		W.WriteU8(static_cast<uint8>(Sentence.Crime));
		W.WriteFloat(Sentence.OriginalSeconds);
		W.WriteFloat(Sentence.SecondsCutByActivities);
		W.WriteString(Sentence.ActivityId.IsNone() ? FString() : Sentence.ActivityId.ToString());
		W.WriteFloat(Sentence.UnderworldEarned);
	}
	// Criminal histories, sorted by key; each count list sorted by kind.
	TArray<FDAPlayerKey> HistoryKeys;
	Ledger.Histories.GetKeys(HistoryKeys);
	HistoryKeys.Sort([](const FDAPlayerKey& A, const FDAPlayerKey& B) { return A.Id < B.Id; });
	auto WriteCounts = [&W](const TMap<EDACrimeKind, int32>& Counts)
	{
		TArray<EDACrimeKind> Kinds;
		Counts.GetKeys(Kinds);
		Kinds.Sort([](EDACrimeKind A, EDACrimeKind B) { return static_cast<uint8>(A) < static_cast<uint8>(B); });
		W.WriteU32(Kinds.Num());
		for (EDACrimeKind Kind : Kinds)
		{
			W.WriteU8(static_cast<uint8>(Kind));
			W.WriteI32(Counts[Kind]);
		}
	};
	W.WriteU32(HistoryKeys.Num());
	for (const FDAPlayerKey& Key : HistoryKeys)
	{
		const FDACriminalHistory& History = Ledger.Histories[Key];
		W.WriteString(Key.Id);
		WriteCounts(History.CrimesKnown);
		WriteCounts(History.SentencesServed);
		W.WriteI32(History.JailTerms);
		W.WriteI32(History.PrisonTerms);
		W.WriteFloat(History.SecondsServed);
		W.WriteFloat(History.UnderworldStanding);
	}

	// ---- Prison life (version 5): same orders as above ----
	if (Version < 5)
	{
		OutData = W.GetBuffer();
		return;
	}
	W.WriteU32(Ledger.Sentences.Num());
	for (const FDASentence& Sentence : Ledger.Sentences)
	{
		W.WriteFloat(Sentence.GuardAlertness);
		W.WriteFloat(Sentence.SecondsAtActivity);
		W.WriteFloat(Sentence.WinStreak);
	}
	W.WriteU32(HistoryKeys.Num());
	for (const FDAPlayerKey& Key : HistoryKeys)
	{
		const FDACriminalHistory& History = Ledger.Histories[Key];
		W.WriteI32(History.Escapes);
		W.WriteI32(History.FailedEscapes);
	}

	// ---- Sites and lockers (version 6): sentences in the same order; lockers sorted by player ----
	if (Version < 6)
	{
		OutData = W.GetBuffer();
		return;
	}
	W.WriteU32(Ledger.Sentences.Num());
	for (const FDASentence& Sentence : Ledger.Sentences)
	{
		W.WriteString(Sentence.SiteId.IsNone() ? FString() : Sentence.SiteId.ToString());
	}
	TArray<FDAPlayerKey> LockerKeys;
	Ledger.Lockers.GetKeys(LockerKeys);
	LockerKeys.Sort([](const FDAPlayerKey& A, const FDAPlayerKey& B) { return A.Id < B.Id; });
	W.WriteU32(LockerKeys.Num());
	for (const FDAPlayerKey& Key : LockerKeys)
	{
		const FDAGearLocker& Locker = Ledger.Lockers[Key];
		W.WriteString(Key.Id);
		W.WriteString(Locker.Land.IsNone() ? FString() : Locker.Land.ToString());
		W.WriteString(Locker.SiteId.IsNone() ? FString() : Locker.SiteId.ToString());
		W.WriteString(Locker.Policy.IsNone() ? FString() : Locker.Policy.ToString());
		W.WriteI64(ToOffsetMs(Locker.TakenAt, Now));
		W.WriteU8(Locker.ReleasedAt > 0.0 ? 1 : 0);
		W.WriteI64(Locker.ReleasedAt > 0.0 ? ToOffsetMs(Locker.ReleasedAt, Now) : 0);
		W.WriteI64(Locker.Fee);
		W.WriteU32(Locker.Items.Num());
		for (const FDALockedItem& Item : Locker.Items)
		{
			W.WriteString(Item.ItemId.ToString());
			W.WriteI32(Item.Count);
		}
	}

	OutData = W.GetBuffer();
}

bool DAInfamyPersistence::Read(uint32 SavedVersion, const TArray<uint8>& Data, double Now, FDAInfamyLedger& OutLedger,
	FDABountyPayouts& OutPayouts, FString& OutError)
{
	using namespace DAInfamyPersistenceInternal;
	// Version 1 had no pending crimes; it reads as a world where every crime so far was seen. Versions 1 and 2 had no
	// lands or sentences: their infamy reads as earned in no one's land.
	if (SavedVersion < 1 || SavedVersion > SectionVersion)
	{
		return Fail(OutError, TEXT("infamy section is a different version and no migration exists"));
	}
	if (!FMath::IsFinite(Now))
	{
		return Fail(OutError, TEXT("server clock is not a number"));
	}

	FDASaveReader R(Data);
	FDAInfamyLedger Ledger;
	FDABountyPayouts Payouts;

	// ---- Records ----
	int32 RecordCount = 0;
	if (!R.ReadCount(RecordCount, 4 + 4 + 4 + 1 + 4) || RecordCount > MaxEntries)
	{
		return Fail(OutError, TEXT("infamy record list is damaged"));
	}
	for (int32 i = 0; i < RecordCount; ++i)
	{
		FDAPlayerKey Key;
		FDAInfamyRecord Record;
		uint8 Tier = 0;
		int32 VictimCount = 0;
		if (!ReadKey(R, Key) || !R.ReadFloat(Record.Infamy) || !R.ReadFloat(Record.SecondsUntilDecay) || !R.ReadU8(Tier)
			|| !R.ReadCount(VictimCount, 4))
		{
			return Fail(OutError, TEXT("infamy record is damaged"));
		}
		if (!Key.IsValid() || Ledger.Records.Contains(Key))
		{
			return Fail(OutError, TEXT("infamy record has an empty or duplicated key"));
		}
		if (!FMath::IsFinite(Record.Infamy) || Record.Infamy < 0.f || !FMath::IsFinite(Record.SecondsUntilDecay) || Record.SecondsUntilDecay < 0.f
			|| Tier > static_cast<uint8>(EDAInfamyTier::Infamous) || VictimCount > FDAInfamyRecord::MaxRecentVictims)
		{
			return Fail(OutError, TEXT("infamy record has a bad value, tier or victim count"));
		}
		Record.BountyTier = static_cast<EDAInfamyTier>(Tier);
		for (int32 v = 0; v < VictimCount; ++v)
		{
			FDAPlayerKey Victim;
			if (!ReadKey(R, Victim) || !Victim.IsValid())
			{
				return Fail(OutError, TEXT("infamy record has a damaged victim"));
			}
			Record.RecentVictims.Add(Victim);
		}
		if (SavedVersion >= 3)
		{
			int32 LandCount = 0;
			if (!R.ReadCount(LandCount, 4 + 4) || LandCount > MaxEntries)
			{
				return Fail(OutError, TEXT("infamy record's land list is damaged"));
			}
			for (int32 l = 0; l < LandCount; ++l)
			{
				FString Land;
				float Share = 0.f;
				if (!R.ReadString(Land) || !R.ReadFloat(Share) || !FMath::IsFinite(Share) || Share < 0.f)
				{
					return Fail(OutError, TEXT("infamy record has a damaged land share"));
				}
				const FName LandName = Land.IsEmpty() ? NAME_None : FName(*Land);
				if (Record.InfamyByLand.Contains(LandName))
				{
					return Fail(OutError, TEXT("infamy record names a land twice"));
				}
				Record.InfamyByLand.Add(LandName, Share);
			}
		}
		else if (Record.Infamy > 0.f)
		{
			Record.InfamyByLand.Add(NAME_None, Record.Infamy);
		}
		Ledger.Records.Add(Key, Record);
	}

	// ---- Board ----
	int32 BountyCount = 0;
	if (!R.ReadI64(Ledger.Board.NextBountyId) || Ledger.Board.NextBountyId < 1
		|| !R.ReadCount(BountyCount, 8 + 4 + 1 + 4 + 8 + 8 + 1 + 8 + 1 + 8) || BountyCount > MaxEntries)
	{
		return Fail(OutError, TEXT("bounty board header is damaged"));
	}
	int64 HeldOnBoard = 0;
	TArray<int64> SeenIds;
	TArray<FDAPlayerKey> SystemTargets;
	for (int32 i = 0; i < BountyCount; ++i)
	{
		FDABounty Bounty;
		uint8 Source = 0;
		uint8 Tier = 0;
		bool bExpires = false;
		int64 ExpiresOffsetMs = 0;
		if (!R.ReadI64(Bounty.BountyId) || !ReadKey(R, Bounty.Target) || !R.ReadU8(Source) || !ReadKey(R, Bounty.Funder)
			|| !R.ReadI64(Bounty.EscrowedCoins) || !R.ReadI64(Bounty.MintedReward) || !R.ReadU8(Tier) || !ReadTime(R, Now, Bounty.PostedAt)
			|| !R.ReadBool(bExpires) || !R.ReadI64(ExpiresOffsetMs))
		{
			return Fail(OutError, TEXT("bounty is damaged"));
		}
		if (Bounty.BountyId < 1 || Bounty.BountyId >= Ledger.Board.NextBountyId || SeenIds.Contains(Bounty.BountyId))
		{
			return Fail(OutError, TEXT("bounty id is invalid, duplicated or not below NextBountyId"));
		}
		if (!Bounty.Target.IsValid() || Source > static_cast<uint8>(EDABountySource::Player) || Tier > static_cast<uint8>(EDAInfamyTier::Infamous)
			|| Bounty.EscrowedCoins < 0 || Bounty.MintedReward < 0)
		{
			return Fail(OutError, TEXT("bounty has no target, an unknown source or tier, or negative coin"));
		}
		Bounty.Source = static_cast<EDABountySource>(Source);
		Bounty.Tier = static_cast<EDAInfamyTier>(Tier);
		if (Bounty.Source == EDABountySource::Player)
		{
			if (!Bounty.Funder.IsValid() || Bounty.Funder == Bounty.Target || Bounty.EscrowedCoins <= 0 || Bounty.MintedReward != 0)
			{
				return Fail(OutError, TEXT("player bounty needs a funder other than the target, escrow and no minted reward"));
			}
		}
		else
		{
			if (Bounty.Funder.IsValid() || Bounty.EscrowedCoins != 0 || bExpires || SystemTargets.Contains(Bounty.Target))
			{
				return Fail(OutError, TEXT("automatic bounty has a funder, escrow or expiry, or its target has two"));
			}
			SystemTargets.Add(Bounty.Target);
		}
		if (bExpires)
		{
			double ExpiresAt = 0.0;
			if (!FromOffsetMs(ExpiresOffsetMs, Now, ExpiresAt))
			{
				return Fail(OutError, TEXT("bounty expiry is out of range"));
			}
			// Already past due at load: keep it just above zero (0 means "never") so the next tick refunds it.
			Bounty.ExpiresAt = FMath::Max(ExpiresAt, 1.0e-3);
		}
		else if (ExpiresOffsetMs != 0)
		{
			return Fail(OutError, TEXT("bounty that never expires has an expiry time"));
		}
		if (!CheckedAdd(HeldOnBoard, Bounty.EscrowedCoins) || !CheckedAdd(HeldOnBoard, Bounty.MintedReward))
		{
			return Fail(OutError, TEXT("bounty coin total overflows"));
		}
		SeenIds.Add(Bounty.BountyId);
		Ledger.Board.Bounties.Add(Bounty);
	}

	// ---- Anti-abuse histories ----
	int32 KillCount = 0;
	if (!R.ReadCount(KillCount, 4 + 4 + 8) || KillCount > MaxEntries)
	{
		return Fail(OutError, TEXT("kill history is damaged"));
	}
	for (int32 i = 0; i < KillCount; ++i)
	{
		FDAInfamyLedger::FKillEntry Kill;
		if (!ReadKey(R, Kill.Killer) || !ReadKey(R, Kill.Victim) || !ReadTime(R, Now, Kill.Time) || !Kill.Killer.IsValid() || !Kill.Victim.IsValid())
		{
			return Fail(OutError, TEXT("kill history entry is damaged"));
		}
		Ledger.RecentKills.Add(Kill);
	}
	int32 ClaimCount = 0;
	if (!R.ReadCount(ClaimCount, 4 + 4 + 8) || ClaimCount > MaxEntries)
	{
		return Fail(OutError, TEXT("claim history is damaged"));
	}
	for (int32 i = 0; i < ClaimCount; ++i)
	{
		FDAInfamyLedger::FClaimEntry Claim;
		if (!ReadKey(R, Claim.Hunter) || !ReadKey(R, Claim.Target) || !ReadTime(R, Now, Claim.Time) || !Claim.Hunter.IsValid() || !Claim.Target.IsValid())
		{
			return Fail(OutError, TEXT("claim history entry is damaged"));
		}
		Ledger.RecentClaims.Add(Claim);
	}

	// ---- Owed payments ----
	int32 OwedCount = 0;
	if (!R.ReadCount(OwedCount, 4 + 8 + 1) || OwedCount > MaxEntries)
	{
		return Fail(OutError, TEXT("owed payment list is damaged"));
	}
	int64 Owed = 0;
	for (int32 i = 0; i < OwedCount; ++i)
	{
		FDAOwedBountyPayment Payment;
		uint8 Reason = 0;
		if (!ReadKey(R, Payment.Player) || !R.ReadI64(Payment.Amount) || !R.ReadU8(Reason))
		{
			return Fail(OutError, TEXT("owed payment is damaged"));
		}
		if (!Payment.Player.IsValid() || Payment.Amount <= 0 || Reason > static_cast<uint8>(EDABountyCoinReason::BloodPrice))
		{
			return Fail(OutError, TEXT("owed payment has no player, no coins or an unknown reason"));
		}
		if (!CheckedAdd(Owed, Payment.Amount) || !CheckedAdd(HeldOnBoard, Payment.Amount))
		{
			return Fail(OutError, TEXT("owed coin total overflows"));
		}
		Payment.Reason = static_cast<EDABountyCoinReason>(Reason);
		Payouts.Owed.Add(Payment);
	}

	// ---- Pending crimes ----
	if (SavedVersion >= 2)
	{
		int32 CrimeCount = 0;
		if (!R.ReadI64(Ledger.NextCrimeId) || Ledger.NextCrimeId < 1
			|| !R.ReadCount(CrimeCount, 8 + 4 + 4 + 4 + 4 + 4 + 1 + 1 + 8 + 1 + 8 + 8 + 8) || CrimeCount > MaxEntries)
		{
			return Fail(OutError, TEXT("pending crime list is damaged"));
		}
		TSet<int64> SeenCrimes;
		for (int32 i = 0; i < CrimeCount; ++i)
		{
			FDAPendingCrime Crime;
			FString Region;
			FString Jurisdiction;
			bool bExpires = false;
			int64 ExpiresOffsetMs = 0;
			if (!R.ReadI64(Crime.CrimeId) || !ReadKey(R, Crime.Killer) || !ReadKey(R, Crime.Victim) || !R.ReadFloat(Crime.Infamy)
				|| !R.ReadString(Region) || !R.ReadString(Jurisdiction) || !R.ReadBool(Crime.Law.bInTown) || !R.ReadBool(Crime.Law.bMarketDay)
				|| !ReadTime(R, Now, Crime.CommittedAt) || !R.ReadBool(bExpires) || !R.ReadI64(ExpiresOffsetMs)
				|| !R.ReadI64(Crime.WitnessFactId) || !R.ReadI64(Crime.KillerPersonId))
			{
				return Fail(OutError, TEXT("pending crime is damaged"));
			}
			if (Crime.CrimeId < 1 || Crime.CrimeId >= Ledger.NextCrimeId || SeenCrimes.Contains(Crime.CrimeId))
			{
				return Fail(OutError, TEXT("pending crime id is invalid, duplicated or not below NextCrimeId"));
			}
			// Crimes against an NPC or a shop (version 4) have no player victim.
			if (!Crime.Killer.IsValid() || Crime.Killer == Crime.Victim || !FMath::IsFinite(Crime.Infamy)
				|| Crime.Infamy < 0.f || Crime.WitnessFactId < 0 || Crime.KillerPersonId < 0)
			{
				return Fail(OutError, TEXT("pending crime has a bad killer, victim, infamy or handle"));
			}
			Crime.Law.Region = Region.IsEmpty() ? NAME_None : FName(*Region);
			Crime.Law.Jurisdiction = Jurisdiction.IsEmpty() ? NAME_None : FName(*Jurisdiction);
			if (bExpires)
			{
				double ExpiresAt = 0.0;
				if (!FromOffsetMs(ExpiresOffsetMs, Now, ExpiresAt))
				{
					return Fail(OutError, TEXT("pending crime expiry is out of range"));
				}
				// Already cold at load: keep it just above zero (0 means "never") so the next tick drops it.
				Crime.ExpiresAt = FMath::Max(ExpiresAt, 1.0e-3);
			}
			else if (ExpiresOffsetMs != 0)
			{
				return Fail(OutError, TEXT("pending crime that never expires has an expiry time"));
			}
			SeenCrimes.Add(Crime.CrimeId);
			Ledger.PendingCrimes.Add(Crime);
		}
	}

	// ---- Sentences ----
	if (SavedVersion >= 3)
	{
		int32 SentenceCount = 0;
		if (!R.ReadCount(SentenceCount, 4 + 4 + 1 + 4 + 4) || SentenceCount > MaxEntries)
		{
			return Fail(OutError, TEXT("sentence list is damaged"));
		}
		for (int32 i = 0; i < SentenceCount; ++i)
		{
			FDASentence Sentence;
			FString Land;
			uint8 Kind = 0;
			if (!ReadKey(R, Sentence.Player) || !R.ReadString(Land) || !R.ReadU8(Kind) || !R.ReadFloat(Sentence.InfamyToClear)
				|| !R.ReadFloat(Sentence.SecondsLeft))
			{
				return Fail(OutError, TEXT("sentence is damaged"));
			}
			if (!Sentence.Player.IsValid() || Ledger.FindSentence(Sentence.Player) || Kind > static_cast<uint8>(EDASentenceKind::Prison)
				|| !FMath::IsFinite(Sentence.InfamyToClear) || Sentence.InfamyToClear < 0.f || !FMath::IsFinite(Sentence.SecondsLeft)
				|| Sentence.SecondsLeft < 0.f)
			{
				return Fail(OutError, TEXT("sentence has no player, a second sentence, an unknown kind or a bad number"));
			}
			Sentence.Land = Land.IsEmpty() ? NAME_None : FName(*Land);
			Sentence.Kind = static_cast<EDASentenceKind>(Kind);
			// Before version 4 the full time wasn't kept: the time left is the best stand-in for the activity cap.
			Sentence.OriginalSeconds = Sentence.SecondsLeft;
			Ledger.Sentences.Add(Sentence);
		}
	}

	// ---- Justice (version 4) ----
	TArray<FDAPlayerKey> HistoryOrder;
	if (SavedVersion >= 4)
	{
		const uint8 MaxKind = static_cast<uint8>(DALastCrimeKind);
		int32 KindRecordCount = 0;
		if (!R.ReadCount(KindRecordCount, 4 + 4) || KindRecordCount > MaxEntries)
		{
			return Fail(OutError, TEXT("crime kind list is damaged"));
		}
		for (int32 i = 0; i < KindRecordCount; ++i)
		{
			FDAPlayerKey Key;
			int32 LandCount = 0;
			if (!ReadKey(R, Key) || !R.ReadCount(LandCount, 4 + 1))
			{
				return Fail(OutError, TEXT("crime kind entry is damaged"));
			}
			FDAInfamyRecord* Record = Ledger.Records.Find(Key);
			if (!Record)
			{
				return Fail(OutError, TEXT("crime kinds name a player with no infamy record"));
			}
			for (int32 l = 0; l < LandCount; ++l)
			{
				FString Land;
				uint8 Kind = 0;
				if (!R.ReadString(Land) || !R.ReadU8(Kind) || Kind > MaxKind)
				{
					return Fail(OutError, TEXT("crime kind entry has a bad land or kind"));
				}
				const FName LandName = Land.IsEmpty() ? NAME_None : FName(*Land);
				if (Record->WorstCrimeByLand.Contains(LandName))
				{
					return Fail(OutError, TEXT("crime kind entry names a land twice"));
				}
				Record->WorstCrimeByLand.Add(LandName, static_cast<EDACrimeKind>(Kind));
			}
			Record->PruneCrimeKinds();
		}

		int32 PendingKindCount = 0;
		if (!R.ReadCount(PendingKindCount, 1) || PendingKindCount != Ledger.PendingCrimes.Num())
		{
			return Fail(OutError, TEXT("pending crime kinds don't match the pending crimes"));
		}
		for (FDAPendingCrime& Crime : Ledger.PendingCrimes)
		{
			uint8 Kind = 0;
			if (!R.ReadU8(Kind) || Kind > MaxKind)
			{
				return Fail(OutError, TEXT("pending crime has a bad kind"));
			}
			Crime.Kind = static_cast<EDACrimeKind>(Kind);
		}

		int32 SentenceDetailCount = 0;
		if (!R.ReadCount(SentenceDetailCount, 1 + 4 + 4 + 4 + 4) || SentenceDetailCount != Ledger.Sentences.Num())
		{
			return Fail(OutError, TEXT("sentence details don't match the sentences"));
		}
		for (FDASentence& Sentence : Ledger.Sentences)
		{
			uint8 Kind = 0;
			FString Activity;
			if (!R.ReadU8(Kind) || !R.ReadFloat(Sentence.OriginalSeconds) || !R.ReadFloat(Sentence.SecondsCutByActivities) || !R.ReadString(Activity)
				|| !R.ReadFloat(Sentence.UnderworldEarned))
			{
				return Fail(OutError, TEXT("sentence details are damaged"));
			}
			if (Kind > MaxKind || !FMath::IsFinite(Sentence.OriginalSeconds) || Sentence.OriginalSeconds < 0.f
				|| !FMath::IsFinite(Sentence.SecondsCutByActivities) || Sentence.SecondsCutByActivities < 0.f
				|| !FMath::IsFinite(Sentence.UnderworldEarned) || Sentence.UnderworldEarned < 0.f)
			{
				return Fail(OutError, TEXT("sentence details have a bad kind or number"));
			}
			Sentence.Crime = static_cast<EDACrimeKind>(Kind);
			Sentence.ActivityId = Activity.IsEmpty() ? NAME_None : FName(*Activity);
		}

		auto ReadCounts = [&R, MaxKind](TMap<EDACrimeKind, int32>& OutCounts)
		{
			int32 KindCount = 0;
			if (!R.ReadCount(KindCount, 1 + 4) || KindCount > MaxKind + 1)
			{
				return false;
			}
			for (int32 k = 0; k < KindCount; ++k)
			{
				uint8 Kind = 0;
				int32 Count = 0;
				if (!R.ReadU8(Kind) || !R.ReadI32(Count) || Kind > MaxKind || Count < 0 || OutCounts.Contains(static_cast<EDACrimeKind>(Kind)))
				{
					return false;
				}
				OutCounts.Add(static_cast<EDACrimeKind>(Kind), Count);
			}
			return true;
		};
		int32 HistoryCount = 0;
		if (!R.ReadCount(HistoryCount, 4 + 4 + 4 + 4 + 4 + 4 + 4) || HistoryCount > MaxEntries)
		{
			return Fail(OutError, TEXT("criminal history list is damaged"));
		}
		for (int32 i = 0; i < HistoryCount; ++i)
		{
			FDAPlayerKey Key;
			FDACriminalHistory History;
			if (!ReadKey(R, Key) || !Key.IsValid() || Ledger.Histories.Contains(Key) || !ReadCounts(History.CrimesKnown)
				|| !ReadCounts(History.SentencesServed) || !R.ReadI32(History.JailTerms) || !R.ReadI32(History.PrisonTerms)
				|| !R.ReadFloat(History.SecondsServed) || !R.ReadFloat(History.UnderworldStanding))
			{
				return Fail(OutError, TEXT("criminal history is damaged or duplicated"));
			}
			if (History.JailTerms < 0 || History.PrisonTerms < 0 || !FMath::IsFinite(History.SecondsServed) || History.SecondsServed < 0.f
				|| !FMath::IsFinite(History.UnderworldStanding) || History.UnderworldStanding < 0.f)
			{
				return Fail(OutError, TEXT("criminal history has a bad number"));
			}
			Ledger.Histories.Add(Key, History);
			HistoryOrder.Add(Key);
		}
	}

	// ---- Prison life (version 5) ----
	if (SavedVersion >= 5)
	{
		int32 PrisonCount = 0;
		if (!R.ReadCount(PrisonCount, 12) || PrisonCount != Ledger.Sentences.Num())
		{
			return Fail(OutError, TEXT("prison state doesn't match the sentences"));
		}
		for (FDASentence& Sentence : Ledger.Sentences)
		{
			if (!R.ReadFloat(Sentence.GuardAlertness) || !R.ReadFloat(Sentence.SecondsAtActivity) || !R.ReadFloat(Sentence.WinStreak)
				|| !FMath::IsFinite(Sentence.GuardAlertness) || Sentence.GuardAlertness < 0.f
				|| !FMath::IsFinite(Sentence.SecondsAtActivity) || Sentence.SecondsAtActivity < 0.f
				|| !FMath::IsFinite(Sentence.WinStreak) || Sentence.WinStreak < 0.f)
			{
				return Fail(OutError, TEXT("prison state is damaged"));
			}
		}
		int32 EscapeCount = 0;
		if (!R.ReadCount(EscapeCount, 8) || EscapeCount != HistoryOrder.Num())
		{
			return Fail(OutError, TEXT("escape counts don't match the histories"));
		}
		for (const FDAPlayerKey& Key : HistoryOrder)
		{
			FDACriminalHistory& History = Ledger.Histories[Key];
			if (!R.ReadI32(History.Escapes) || !R.ReadI32(History.FailedEscapes) || History.Escapes < 0 || History.FailedEscapes < 0)
			{
				return Fail(OutError, TEXT("escape counts are damaged"));
			}
		}
	}

	// ---- Sites and lockers (version 6) ----
	if (SavedVersion >= 6)
	{
		const auto ReadName = [&R](FName& Out)
		{
			FString Text;
			if (!R.ReadString(Text))
			{
				return false;
			}
			Out = Text.IsEmpty() ? NAME_None : FName(*Text);
			return true;
		};
		int32 SiteCount = 0;
		if (!R.ReadCount(SiteCount, 4) || SiteCount != Ledger.Sentences.Num())
		{
			return Fail(OutError, TEXT("prison sites don't match the sentences"));
		}
		for (FDASentence& Sentence : Ledger.Sentences)
		{
			if (!ReadName(Sentence.SiteId))
			{
				return Fail(OutError, TEXT("prison site is damaged"));
			}
		}
		int32 LockerCount = 0;
		if (!R.ReadCount(LockerCount, 4 * 4 + 8 + 1 + 8 + 8 + 4) || LockerCount > MaxEntries)
		{
			return Fail(OutError, TEXT("gear lockers are damaged"));
		}
		for (int32 Index = 0; Index < LockerCount; ++Index)
		{
			FDAGearLocker Locker;
			uint8 bReleased = 0;
			int64 ReleasedOffset = 0;
			if (!ReadKey(R, Locker.Player) || !Locker.Player.IsValid() || Ledger.Lockers.Contains(Locker.Player) || !ReadName(Locker.Land)
				|| !ReadName(Locker.SiteId) || !ReadName(Locker.Policy) || !ReadTime(R, Now, Locker.TakenAt) || !R.ReadU8(bReleased)
				|| bReleased > 1 || !R.ReadI64(ReleasedOffset) || !R.ReadI64(Locker.Fee) || Locker.Fee < 0)
			{
				return Fail(OutError, TEXT("gear locker is damaged"));
			}
			if (bReleased && !FromOffsetMs(ReleasedOffset, Now, Locker.ReleasedAt))
			{
				return Fail(OutError, TEXT("gear locker release time is damaged"));
			}
			int32 ItemCount = 0;
			if (!R.ReadCount(ItemCount, 4 + 4) || ItemCount > MaxEntries)
			{
				return Fail(OutError, TEXT("gear locker items are damaged"));
			}
			for (int32 ItemIndex = 0; ItemIndex < ItemCount; ++ItemIndex)
			{
				FDALockedItem Item;
				if (!ReadName(Item.ItemId) || Item.ItemId.IsNone() || !R.ReadI32(Item.Count) || Item.Count <= 0)
				{
					return Fail(OutError, TEXT("gear locker item is damaged"));
				}
				Locker.Items.Add(Item);
			}
			Ledger.Lockers.Add(Locker.Player, MoveTemp(Locker));
		}
	}

	if (R.HasFailed() || !R.IsAtEnd())
	{
		return Fail(OutError, TEXT("infamy section has trailing or missing bytes"));
	}

	OutLedger = MoveTemp(Ledger);
	OutPayouts = MoveTemp(Payouts);
	return true;
}

int64 DAInfamyPersistence::CoinsHeld(const FDAInfamyLedger& Ledger, const FDABountyPayouts& Payouts)
{
	int64 Total = Payouts.GetTotalOwed();
	for (const FDABounty& Bounty : Ledger.Board.Bounties)
	{
		Total += Bounty.EscrowedCoins;
	}
	return Total;
}

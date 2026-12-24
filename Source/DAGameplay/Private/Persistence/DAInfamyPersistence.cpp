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
			if (!Crime.Killer.IsValid() || !Crime.Victim.IsValid() || Crime.Killer == Crime.Victim || !FMath::IsFinite(Crime.Infamy)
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
			if (!Sentence.Player.IsValid() || Ledger.FindSentence(Sentence.Player) || Kind > static_cast<uint8>(EDASentenceKind::Hindered)
				|| !FMath::IsFinite(Sentence.InfamyToClear) || Sentence.InfamyToClear < 0.f || !FMath::IsFinite(Sentence.SecondsLeft)
				|| Sentence.SecondsLeft < 0.f)
			{
				return Fail(OutError, TEXT("sentence has no player, a second sentence, an unknown kind or a bad number"));
			}
			Sentence.Land = Land.IsEmpty() ? NAME_None : FName(*Land);
			Sentence.Kind = static_cast<EDASentenceKind>(Kind);
			Ledger.Sentences.Add(Sentence);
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

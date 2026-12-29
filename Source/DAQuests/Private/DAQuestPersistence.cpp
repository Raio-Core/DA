// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAQuestPersistence.h"
#include "Economy/DACoinPurse.h"
#include "Persistence/DASaveCodec.h"

namespace DAQuestPersistenceInternal
{
	uint64 DoubleBits(double Value)
	{
		uint64 Bits = 0;
		static_assert(sizeof(Bits) == sizeof(Value), "double must be 64 bits");
		FMemory::Memcpy(&Bits, &Value, sizeof(Bits));
		return Bits;
	}

	double BitsDouble(uint64 Bits)
	{
		double Value = 0.0;
		FMemory::Memcpy(&Value, &Bits, sizeof(Value));
		return Value;
	}

	void WriteDouble(FDASaveWriter& W, double V) { W.WriteU64(DoubleBits(V)); }

	bool ReadDouble(FDASaveReader& R, double& Out)
	{
		uint64 Bits = 0;
		if (!R.ReadU64(Bits))
		{
			return false;
		}
		Out = BitsDouble(Bits);
		return FMath::IsFinite(Out);
	}

	bool Fail(FString& OutError, const TCHAR* Reason)
	{
		OutError = Reason;
		return false;
	}

	/** Smallest a version 1 quest can be: every fixed field plus three empty length-prefixed names/lists. */
	constexpr int32 MinQuestBytesV1 = 79;
	/** Version 2 adds the escort fields: a name, three doubles and an NPC ID. */
	constexpr int32 MinQuestBytesV2 = MinQuestBytesV1 + 4 + 3 * 8 + 8;

	/** Version 3 adds one flag. */
	constexpr int32 MinQuestBytesV3 = MinQuestBytesV2 + 1;

	int32 MinQuestBytes(uint32 Version) { return Version >= 3 ? MinQuestBytesV3 : Version == 2 ? MinQuestBytesV2 : MinQuestBytesV1; }

	bool IsKnownVersion(uint32 Version) { return Version >= 1 && Version <= DAQuestPersistence::SectionVersion; }
	/** A length prefix: the smallest a saved name can be. */
	constexpr int32 MinNameBytes = 4;

	void WriteQuest(FDASaveWriter& W, const FDAQuest& Q)
	{
		W.WriteI64(Q.QuestId);
		W.WriteU8(static_cast<uint8>(Q.Kind));
		W.WriteU8(static_cast<uint8>(Q.Reason));
		W.WriteU8(static_cast<uint8>(Q.Status));
		W.WriteI64(Q.Giver.Value);
		W.WriteName(Q.Region);
		W.WriteName(Q.ItemId);
		W.WriteI32(Q.ItemCount);
		W.WriteU32(Q.TargetEnemyIds.Num());
		for (const FName EnemyId : Q.TargetEnemyIds)
		{
			W.WriteName(EnemyId);
		}
		W.WriteI32(Q.KillsRequired);
		W.WriteI32(Q.Progress);
		W.WriteI64(Q.RewardCoins);
		W.WriteI64(Q.SourceFactId);
		W.WriteFloat(Q.Priority);
		WriteDouble(W, Q.CreatedSimTime);
		WriteDouble(W, Q.ExpiresSimTime);
		// Version 2: escort destination.
		W.WriteName(Q.DestinationRegion);
		WriteDouble(W, Q.DestinationLocation.X);
		WriteDouble(W, Q.DestinationLocation.Y);
		WriteDouble(W, Q.DestinationLocation.Z);
		W.WriteI64(Q.DestinationNpc.Value);
		// Version 3: whether the escort has set off.
		W.WriteU8(Q.bEscortSetOff ? 1 : 0);
	}

	/** Reads the fields in exactly the order WriteQuest wrote them. Version 1 has no escort fields (and no escorts). */
	bool ReadQuest(FDASaveReader& R, FDAQuest& Q, uint32 Version)
	{
		uint8 Kind = 0, Reason = 0, Status = 0;
		int32 TargetCount = 0;
		if (!R.ReadI64(Q.QuestId) || !R.ReadU8(Kind) || !R.ReadU8(Reason) || !R.ReadU8(Status)
			|| !R.ReadI64(Q.Giver.Value) || !R.ReadName(Q.Region) || !R.ReadName(Q.ItemId) || !R.ReadI32(Q.ItemCount)
			|| !R.ReadCount(TargetCount, MinNameBytes))
		{
			return false;
		}
		for (int32 i = 0; i < TargetCount; ++i)
		{
			FName EnemyId;
			if (!R.ReadName(EnemyId))
			{
				return false;
			}
			Q.TargetEnemyIds.Add(EnemyId);
		}
		if (!R.ReadI32(Q.KillsRequired) || !R.ReadI32(Q.Progress) || !R.ReadI64(Q.RewardCoins) || !R.ReadI64(Q.SourceFactId)
			|| !R.ReadFloat(Q.Priority) || !ReadDouble(R, Q.CreatedSimTime) || !ReadDouble(R, Q.ExpiresSimTime))
		{
			return false;
		}
		if (Version >= 2)
		{
			double X = 0.0, Y = 0.0, Z = 0.0;
			if (!R.ReadName(Q.DestinationRegion) || !ReadDouble(R, X) || !ReadDouble(R, Y) || !ReadDouble(R, Z)
				|| !R.ReadI64(Q.DestinationNpc.Value))
			{
				return false;
			}
			Q.DestinationLocation = FVector(X, Y, Z);
		}
		if (Version >= 3)
		{
			uint8 SetOff = 0;
			if (!R.ReadU8(SetOff) || SetOff > 1)
			{
				return false;
			}
			Q.bEscortSetOff = SetOff == 1;
		}

		const uint8 LastKind = static_cast<uint8>(Version >= 2 ? EDAQuestKind::Escort : EDAQuestKind::Hunt);
		const uint8 LastReason = static_cast<uint8>(Version >= 4 ? EDAQuestReason::Plight : Version >= 2 ? EDAQuestReason::Refuge : EDAQuestReason::Work);
		if (Kind > LastKind || Reason > LastReason || Status > static_cast<uint8>(EDAQuestStatus::Expired))
		{
			return false;
		}
		// An escort must say where to and to whom; nothing else may.
		const bool bEscort = Kind == static_cast<uint8>(EDAQuestKind::Escort);
		if (bEscort != Q.DestinationNpc.IsValid() || Q.DestinationNpc.Value < 0 || (Q.bEscortSetOff && !bEscort))
		{
			return false;
		}
		const bool bEscortReason = Reason == static_cast<uint8>(EDAQuestReason::Kin) || Reason == static_cast<uint8>(EDAQuestReason::Refuge);
		if (bEscort != bEscortReason)
		{
			return false;
		}
		if (Q.QuestId < 1 || Q.QuestId == MAX_int64 || !Q.Giver.IsValid() || Q.ItemCount < 0 || Q.KillsRequired < 0
			|| Q.Progress < 0 || Q.Progress > Q.KillsRequired || Q.RewardCoins < 0 || Q.RewardCoins > FDACoinPurse::MaxCoins
			|| Q.SourceFactId < 0 || !FMath::IsFinite(Q.Priority) || Q.CreatedSimTime < 0.0 || Q.ExpiresSimTime < Q.CreatedSimTime)
		{
			return false;
		}
		Q.Kind = static_cast<EDAQuestKind>(Kind);
		Q.Reason = static_cast<EDAQuestReason>(Reason);
		Q.Status = static_cast<EDAQuestStatus>(Status);
		return true;
	}
}

void DAQuestPersistence::WriteWorld(const FWorldState& State, TArray<uint8>& OutData)
{
	using namespace DAQuestPersistenceInternal;
	FDASaveWriter W;
	W.WriteI64(State.NextQuestId);
	// Map order depends on insertion history: sort, so the same boards always give the same bytes.
	TArray<FName> Regions;
	State.Boards.GetKeys(Regions);
	Regions.Sort([](FName A, FName B) { return A.LexicalLess(B); });
	W.WriteU32(Regions.Num());
	for (const FName Region : Regions)
	{
		const TArray<FDAQuest>& Board = State.Boards[Region];
		W.WriteName(Region);
		W.WriteU32(Board.Num());
		for (const FDAQuest& Q : Board)
		{
			WriteQuest(W, Q);
		}
	}
	OutData = W.GetBuffer();
}

bool DAQuestPersistence::ReadWorld(uint32 SavedVersion, const TArray<uint8>& Data, FWorldState& OutState, FString& OutError)
{
	using namespace DAQuestPersistenceInternal;
	if (!IsKnownVersion(SavedVersion))
	{
		return Fail(OutError, TEXT("Quest world section is a version this build does not know"));
	}

	FDASaveReader R(Data);
	FWorldState S;
	int32 BoardCount = 0;
	if (!R.ReadI64(S.NextQuestId) || !R.ReadCount(BoardCount, MinNameBytes + 4) || BoardCount > MaxRegions || S.NextQuestId < 1)
	{
		return Fail(OutError, TEXT("Quest world header is damaged"));
	}

	// IDs are handed out across all regions, so boards interleave: unique overall, not increasing from board to board.
	TSet<int64> SeenIds;
	for (int32 b = 0; b < BoardCount; ++b)
	{
		FName Region;
		int32 QuestCount = 0;
		if (!R.ReadName(Region) || !R.ReadCount(QuestCount, MinQuestBytes(SavedVersion)) || QuestCount > MaxQuestsPerRegion
			|| S.Boards.Contains(Region))
		{
			return Fail(OutError, TEXT("a quest board is damaged"));
		}
		TArray<FDAQuest>& Board = S.Boards.Add(Region);
		for (int32 q = 0; q < QuestCount; ++q)
		{
			FDAQuest Quest;
			if (!ReadQuest(R, Quest, SavedVersion))
			{
				return Fail(OutError, TEXT("a quest is damaged"));
			}
			bool bRepeated = false;
			SeenIds.Add(Quest.QuestId, &bRepeated);
			if (bRepeated || Quest.QuestId >= S.NextQuestId)
			{
				return Fail(OutError, TEXT("a quest id on a board is repeated or not below NextQuestId"));
			}
			if (Quest.Status != EDAQuestStatus::Offered)
			{
				return Fail(OutError, TEXT("a quest on a board is not an open offer"));
			}
			Board.Add(MoveTemp(Quest));
		}
	}

	if (R.HasFailed() || !R.IsAtEnd())
	{
		return Fail(OutError, TEXT("Quest world section has bytes left over or is cut short"));
	}
	OutState = MoveTemp(S);
	return true;
}

void DAQuestPersistence::WritePlayer(const FPlayerState& State, TArray<uint8>& OutData)
{
	using namespace DAQuestPersistenceInternal;
	FDASaveWriter W;
	W.WriteU32(State.Quests.Num());
	for (const FDAQuest& Q : State.Quests)
	{
		WriteQuest(W, Q);
	}
	OutData = W.GetBuffer();
}

bool DAQuestPersistence::ReadPlayer(uint32 SavedVersion, const TArray<uint8>& Data, FPlayerState& OutState, FString& OutError)
{
	using namespace DAQuestPersistenceInternal;
	if (!IsKnownVersion(SavedVersion))
	{
		return Fail(OutError, TEXT("Quest player section is a version this build does not know"));
	}

	FDASaveReader R(Data);
	FPlayerState S;
	int32 QuestCount = 0;
	if (!R.ReadCount(QuestCount, MinQuestBytes(SavedVersion)) || QuestCount > MaxQuestsPerPlayer)
	{
		return Fail(OutError, TEXT("Quest player header is damaged"));
	}

	// The log is in the order the player accepted, which need not be ID order.
	TSet<int64> SeenIds;
	for (int32 q = 0; q < QuestCount; ++q)
	{
		FDAQuest Quest;
		if (!ReadQuest(R, Quest, SavedVersion))
		{
			return Fail(OutError, TEXT("a quest is damaged"));
		}
		bool bRepeated = false;
		SeenIds.Add(Quest.QuestId, &bRepeated);
		if (bRepeated)
		{
			return Fail(OutError, TEXT("a player holds the same quest twice"));
		}
		if (Quest.Status != EDAQuestStatus::Active && Quest.Status != EDAQuestStatus::ReadyToTurnIn)
		{
			return Fail(OutError, TEXT("a quest in a player's log is neither active nor ready to turn in"));
		}
		S.Quests.Add(MoveTemp(Quest));
	}

	if (R.HasFailed() || !R.IsAtEnd())
	{
		return Fail(OutError, TEXT("Quest player section has bytes left over or is cut short"));
	}
	OutState = MoveTemp(S);
	return true;
}

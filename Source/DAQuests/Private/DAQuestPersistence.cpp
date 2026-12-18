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

	/** Smallest a saved quest can be: every fixed field plus three empty length-prefixed names/lists. */
	constexpr int32 MinQuestBytes = 79;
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
	}

	/** Reads the fields in exactly the order WriteQuest wrote them. */
	bool ReadQuest(FDASaveReader& R, FDAQuest& Q)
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

		if (Kind > static_cast<uint8>(EDAQuestKind::Hunt)
			|| Reason > static_cast<uint8>(EDAQuestReason::Work)
			|| Status > static_cast<uint8>(EDAQuestStatus::Expired))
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
	if (SavedVersion != SectionVersion)
	{
		return Fail(OutError, TEXT("Quest world section is a different version and no migration exists"));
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
		if (!R.ReadName(Region) || !R.ReadCount(QuestCount, MinQuestBytes) || QuestCount > MaxQuestsPerRegion
			|| S.Boards.Contains(Region))
		{
			return Fail(OutError, TEXT("a quest board is damaged"));
		}
		TArray<FDAQuest>& Board = S.Boards.Add(Region);
		for (int32 q = 0; q < QuestCount; ++q)
		{
			FDAQuest Quest;
			if (!ReadQuest(R, Quest))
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
	if (SavedVersion != SectionVersion)
	{
		return Fail(OutError, TEXT("Quest player section is a different version and no migration exists"));
	}

	FDASaveReader R(Data);
	FPlayerState S;
	int32 QuestCount = 0;
	if (!R.ReadCount(QuestCount, MinQuestBytes) || QuestCount > MaxQuestsPerPlayer)
	{
		return Fail(OutError, TEXT("Quest player header is damaged"));
	}

	// The log is in the order the player accepted, which need not be ID order.
	TSet<int64> SeenIds;
	for (int32 q = 0; q < QuestCount; ++q)
	{
		FDAQuest Quest;
		if (!ReadQuest(R, Quest))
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

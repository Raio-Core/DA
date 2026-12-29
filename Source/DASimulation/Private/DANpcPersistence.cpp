// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DANpcPersistence.h"
#include "Economy/DACoinPurse.h"
#include "Items/DAItemProvenancePersistence.h"
#include "Persistence/DASaveCodec.h"

namespace DANpcPersistenceInternal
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

	bool Fail(FString& OutError, const TCHAR* Reason)
	{
		OutError = Reason;
		return false;
	}

	bool FiniteUnit(float Value) { return FMath::IsFinite(Value) && Value >= 0.f && Value <= 1.f; }
	bool Finite(double Value) { return FMath::IsFinite(Value); }
	bool FiniteNonNegative(double Value) { return FMath::IsFinite(Value) && Value >= 0.0; }

	void WriteIds(FDASaveWriter& W, const TArray<FDANpcId>& Ids)
	{
		W.WriteU32(Ids.Num());
		for (const FDANpcId Id : Ids)
		{
			W.WriteI64(Id.Value);
		}
	}

	bool ReadIds(FDASaveReader& R, TArray<FDANpcId>& Out)
	{
		int32 Count = 0;
		if (!R.ReadCount(Count, 8) || Count > DANpcPersistence::MaxRelativesPerList)
		{
			return false;
		}
		for (int32 i = 0; i < Count; ++i)
		{
			int64 Value = 0;
			if (!R.ReadI64(Value))
			{
				return false;
			}
			Out.Add(FDANpcId(Value));
		}
		return true;
	}

	void WritePerson(FDASaveWriter& W, const FDAPersonRef& P)
	{
		W.WriteU8(static_cast<uint8>(P.Kind));
		W.WriteI64(P.Id);
	}

	bool ReadPerson(FDASaveReader& R, FDAPersonRef& Out)
	{
		uint8 Kind = 0;
		int64 Id = 0;
		if (!R.ReadU8(Kind) || !R.ReadI64(Id) || Kind > static_cast<uint8>(EDAPersonKind::Player))
		{
			return false;
		}
		// Kind None must have Id 0 and a real kind a positive Id, or the reference is damaged.
		if ((Kind == 0) != (Id == 0) || Id < 0)
		{
			return false;
		}
		Out = FDAPersonRef(static_cast<EDAPersonKind>(Kind), Id);
		return true;
	}

	void WriteVector(FDASaveWriter& W, const FVector& V)
	{
		W.WriteU64(DoubleBits(V.X));
		W.WriteU64(DoubleBits(V.Y));
		W.WriteU64(DoubleBits(V.Z));
	}

	bool ReadVector(FDASaveReader& R, FVector& Out)
	{
		uint64 X = 0, Y = 0, Z = 0;
		if (!R.ReadU64(X) || !R.ReadU64(Y) || !R.ReadU64(Z))
		{
			return false;
		}
		Out = FVector(BitsDouble(X), BitsDouble(Y), BitsDouble(Z));
		return FMath::IsFinite(Out.X) && FMath::IsFinite(Out.Y) && FMath::IsFinite(Out.Z);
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

	void WriteMemory(FDASaveWriter& W, const FDANpcMemory& M)
	{
		const FDANpcFact& F = M.Fact;
		W.WriteI64(F.FactId);
		W.WriteU8(static_cast<uint8>(F.Kind));
		WritePerson(W, F.Actor);
		WritePerson(W, F.Target);
		W.WriteName(F.Region);
		WriteVector(W, F.Location);
		WriteDouble(W, F.SimTime);
		W.WriteFloat(F.Severity);
		W.WriteU8(static_cast<uint8>(M.Source));
		W.WriteI32(M.Hops);
		W.WriteI64(M.ToldBy.Value);
		W.WriteFloat(M.Confidence);
		W.WriteFloat(M.Salience);
		WriteDouble(W, M.LearnedSimTime);
		WriteDouble(W, M.NextRetellSimTime);
		WriteDouble(W, M.TimeUncertaintySeconds);
		uint8 Flags = 0;
		Flags |= M.bKnowsActor ? 1 : 0;
		Flags |= M.bKnowsTarget ? 2 : 0;
		Flags |= M.bKnowsRegion ? 4 : 0;
		Flags |= M.bKnowsLocation ? 8 : 0;
		Flags |= M.bKnowsSeverity ? 16 : 0;
		Flags |= M.bDistorted ? 32 : 0;
		W.WriteU8(Flags);
	}

	bool ReadMemory(FDASaveReader& R, FDANpcMemory& M)
	{
		FDANpcFact& F = M.Fact;
		uint8 FactKind = 0, Source = 0, Flags = 0;
		if (!R.ReadI64(F.FactId) || !R.ReadU8(FactKind) || !ReadPerson(R, F.Actor) || !ReadPerson(R, F.Target) || !R.ReadName(F.Region)
			|| !ReadVector(R, F.Location) || !ReadDouble(R, F.SimTime) || !R.ReadFloat(F.Severity) || !R.ReadU8(Source) || !R.ReadI32(M.Hops)
			|| !R.ReadI64(M.ToldBy.Value) || !R.ReadFloat(M.Confidence) || !R.ReadFloat(M.Salience) || !ReadDouble(R, M.LearnedSimTime)
			|| !ReadDouble(R, M.NextRetellSimTime) || !ReadDouble(R, M.TimeUncertaintySeconds) || !R.ReadU8(Flags))
		{
			return false;
		}
		if (F.FactId < 1 || FactKind > static_cast<uint8>(EDAFactKind::Profiteered) || Source > static_cast<uint8>(EDAMemorySource::Rumour)
			|| !FMath::IsFinite(F.Severity) || F.Severity < 0.f || M.Hops < 0 || M.ToldBy.Value < 0 || !FiniteUnit(M.Confidence)
			|| !FiniteUnit(M.Salience) || !FiniteNonNegative(M.TimeUncertaintySeconds) || Flags > 63)
		{
			return false;
		}
		F.Kind = static_cast<EDAFactKind>(FactKind);
		M.Source = static_cast<EDAMemorySource>(Source);
		M.bKnowsActor = (Flags & 1) != 0;
		M.bKnowsTarget = (Flags & 2) != 0;
		M.bKnowsRegion = (Flags & 4) != 0;
		M.bKnowsLocation = (Flags & 8) != 0;
		M.bKnowsSeverity = (Flags & 16) != 0;
		M.bDistorted = (Flags & 32) != 0;
		return true;
	}
}

void DANpcPersistence::Write(const FWorldState& State, TArray<uint8>& OutData)
{
	using namespace DANpcPersistenceInternal;
	FDASaveWriter W;
	WriteDouble(W, State.SimTimeSeconds);
	W.WriteI64(State.NextNpcId);
	W.WriteI64(State.NextFactId);
	WriteDouble(W, State.PendingGossipSeconds);
	W.WriteI64(State.GossipTicks);
	W.WriteI64(State.LastSpeakerId);

	W.WriteU32(State.Npcs.Num());
	for (const FDANpcRecord& N : State.Npcs)
	{
		W.WriteI64(N.Id.Value);
		W.WriteName(N.ArchetypeId);
		W.WriteString(N.DisplayName);
		W.WriteName(N.HomeRegion);
		WriteVector(W, N.HomeLocation);
		W.WriteFloat(N.Needs.Hunger);
		W.WriteFloat(N.Needs.Rest);
		W.WriteFloat(N.Needs.Safety);
		W.WriteI64(N.Coins);
		WriteDouble(W, N.NextTradeSimTime);

		W.WriteFloat(N.Inventory.MaxWeight);
		W.WriteU32(N.Inventory.Slots.Num());
		for (const FDAInventorySlot& Slot : N.Inventory.Slots)
		{
			const bool bEmpty = Slot.IsEmpty();
			W.WriteName(bEmpty ? FName() : Slot.ItemId);
			W.WriteI32(bEmpty ? 0 : Slot.Count);
		}

		W.WriteU8(static_cast<uint8>(N.Action));
		W.WriteName(N.CurrentRecipeId);
		WriteDouble(W, N.ActionRemainingSeconds);
		WriteDouble(W, N.StarvingSeconds);
		W.WriteBool(N.bAlive);
		W.WriteU8(static_cast<uint8>(N.DeathCause));
		WriteDouble(W, N.DeathSimTime);

		WriteIds(W, N.Family.Parents);
		W.WriteI64(N.Family.Spouse.Value);
		WriteIds(W, N.Family.FormerSpouses);
		WriteIds(W, N.Family.Children);
		WriteIds(W, N.Family.Siblings);

		W.WriteU32(N.Memories.Num());
		for (const FDANpcMemory& M : N.Memories)
		{
			WriteMemory(W, M);
		}
	}

	// Maker's marks, by NPC and slot. Few NPCs carry any, so they are listed apart from the slots.
	uint32 MarkCount = 0;
	FDASaveWriter Marks;
	for (int32 NpcIndex = 0; NpcIndex < State.Npcs.Num(); ++NpcIndex)
	{
		const TArray<FDAInventorySlot>& Slots = State.Npcs[NpcIndex].Inventory.Slots;
		for (int32 SlotIndex = 0; SlotIndex < Slots.Num(); ++SlotIndex)
		{
			if (Slots[SlotIndex].Count == 1 && !Slots[SlotIndex].IsEmpty() && Slots[SlotIndex].HasProvenance())
			{
				Marks.WriteI32(NpcIndex);
				Marks.WriteI32(SlotIndex);
				DAItemProvenancePersistence::Write(Marks, Slots[SlotIndex].Provenance);
				++MarkCount;
			}
		}
	}
	W.WriteU32(MarkCount);
	OutData = W.GetBuffer();
	OutData.Append(Marks.GetBuffer());
}

bool DANpcPersistence::ValidateRelations(const TArray<FDANpcRecord>& Npcs, FString& OutError)
{
	using namespace DANpcPersistenceInternal;
	TMap<int64, const FDANpcRecord*> ById;
	for (const FDANpcRecord& N : Npcs)
	{
		ById.Add(N.Id.Value, &N);
	}
	auto Find = [&ById](FDANpcId Id) -> const FDANpcRecord* { const FDANpcRecord* const* P = ById.Find(Id.Value); return P ? *P : nullptr; };
	auto Has = [](const TArray<FDANpcId>& List, FDANpcId Id) { return List.Contains(Id); };

	for (const FDANpcRecord& N : Npcs)
	{
		const FDANpcFamily& F = N.Family;
		if (F.Parents.Num() > FDANpcFamily::MaxParents)
		{
			return Fail(OutError, TEXT("an NPC has more than two parents"));
		}
		for (const FDANpcId P : F.Parents)
		{
			const FDANpcRecord* Parent = Find(P);
			if (!Parent || P == N.Id || !Has(Parent->Family.Children, N.Id))
			{
				return Fail(OutError, TEXT("a parent link is missing its twin or points at no NPC"));
			}
		}
		for (const FDANpcId C : F.Children)
		{
			const FDANpcRecord* Child = Find(C);
			if (!Child || C == N.Id || !Has(Child->Family.Parents, N.Id))
			{
				return Fail(OutError, TEXT("a child link is missing its twin or points at no NPC"));
			}
		}
		if (F.Spouse.Value != 0)
		{
			const FDANpcRecord* Spouse = Find(F.Spouse);
			if (!Spouse || F.Spouse == N.Id || Spouse->Family.Spouse != N.Id)
			{
				return Fail(OutError, TEXT("a marriage is not mutual or points at no NPC"));
			}
		}
		for (const FDANpcId S : F.FormerSpouses)
		{
			const FDANpcRecord* Former = Find(S);
			if (!Former || S == N.Id)
			{
				return Fail(OutError, TEXT("a former spouse is no NPC"));
			}
		}
		for (const FDANpcId S : F.Siblings)
		{
			const FDANpcRecord* Sibling = Find(S);
			if (!Sibling || S == N.Id || !Has(Sibling->Family.Siblings, N.Id))
			{
				return Fail(OutError, TEXT("a sibling link is missing its twin or points at no NPC"));
			}
		}
		for (const FDANpcMemory& M : N.Memories)
		{
			if (M.ToldBy.Value != 0 && !Find(M.ToldBy))
			{
				return Fail(OutError, TEXT("a rumour was told by an NPC that does not exist"));
			}
		}
	}
	return true;
}

bool DANpcPersistence::Read(uint32 SavedVersion, const TArray<uint8>& Data, FWorldState& OutState, FString& OutError)
{
	using namespace DANpcPersistenceInternal;
	// Versions 1 and 2 have the same layout, without the marks at the end (see SectionVersion).
	if (SavedVersion < 1 || SavedVersion > SectionVersion)
	{
		return Fail(OutError, TEXT("NPC section is a different version and no migration exists"));
	}

	FDASaveReader R(Data);
	FWorldState S;
	S.bFromBeforeStarterItems = SavedVersion < 2;
	int32 NpcCount = 0;
	if (!ReadDouble(R, S.SimTimeSeconds) || !R.ReadI64(S.NextNpcId) || !R.ReadI64(S.NextFactId) || !ReadDouble(R, S.PendingGossipSeconds)
		|| !R.ReadI64(S.GossipTicks) || !R.ReadI64(S.LastSpeakerId) || !R.ReadCount(NpcCount, 8 + 4 + 4 + 4 + 24 + 12 + 8 + 8)
		|| NpcCount > MaxNpcs)
	{
		return Fail(OutError, TEXT("NPC header is damaged"));
	}
	if (S.SimTimeSeconds < 0.0 || S.PendingGossipSeconds < 0.0 || S.NextNpcId < 1 || S.NextFactId < 1 || S.GossipTicks < 0 || S.LastSpeakerId < 0)
	{
		return Fail(OutError, TEXT("NPC clocks or counters are out of range"));
	}

	int64 PreviousId = 0;
	for (int32 i = 0; i < NpcCount; ++i)
	{
		FDANpcRecord N;
		uint8 Action = 0, Cause = 0;
		int32 SlotCount = 0, MemoryCount = 0;
		if (!R.ReadI64(N.Id.Value) || !R.ReadName(N.ArchetypeId) || !R.ReadString(N.DisplayName) || !R.ReadName(N.HomeRegion)
			|| !ReadVector(R, N.HomeLocation) || !R.ReadFloat(N.Needs.Hunger) || !R.ReadFloat(N.Needs.Rest) || !R.ReadFloat(N.Needs.Safety)
			|| !R.ReadI64(N.Coins) || !ReadDouble(R, N.NextTradeSimTime) || !R.ReadFloat(N.Inventory.MaxWeight) || !R.ReadCount(SlotCount, 8))
		{
			return Fail(OutError, TEXT("an NPC record is damaged"));
		}
		if (N.Id.Value <= PreviousId || N.Id.Value >= S.NextNpcId)
		{
			return Fail(OutError, TEXT("NPC ids are not strictly increasing and below NextNpcId"));
		}
		PreviousId = N.Id.Value;
		if (N.ArchetypeId.IsNone() || !FiniteUnit(N.Needs.Hunger) || !FiniteUnit(N.Needs.Rest) || !FiniteUnit(N.Needs.Safety)
			|| N.Coins < 0 || N.Coins > FDACoinPurse::MaxCoins || !FiniteNonNegative(N.NextTradeSimTime)
			|| !FMath::IsFinite(N.Inventory.MaxWeight) || N.Inventory.MaxWeight < 0.f || SlotCount > FDAInventory::MaxSlotCount)
		{
			return Fail(OutError, TEXT("an NPC has a value out of range"));
		}
		for (int32 s = 0; s < SlotCount; ++s)
		{
			FDAInventorySlot Slot;
			if (!R.ReadName(Slot.ItemId) || !R.ReadI32(Slot.Count) || Slot.Count < 0 || (Slot.ItemId.IsNone() != (Slot.Count == 0)))
			{
				return Fail(OutError, TEXT("an NPC inventory slot is damaged"));
			}
			N.Inventory.Slots.Add(Slot);
		}

		if (!R.ReadU8(Action) || !R.ReadName(N.CurrentRecipeId) || !ReadDouble(R, N.ActionRemainingSeconds) || !ReadDouble(R, N.StarvingSeconds)
			|| !R.ReadBool(N.bAlive) || !R.ReadU8(Cause) || !ReadDouble(R, N.DeathSimTime)
			|| Action > static_cast<uint8>(EDANpcAction::Working) || Cause > static_cast<uint8>(EDANpcDeathCause::OldAge)
			|| N.ActionRemainingSeconds < 0.0 || N.StarvingSeconds < 0.0 || N.DeathSimTime < 0.0)
		{
			return Fail(OutError, TEXT("an NPC action or life state is damaged"));
		}
		N.Action = static_cast<EDANpcAction>(Action);
		N.DeathCause = static_cast<EDANpcDeathCause>(Cause);
		if (!N.bAlive && (N.DeathCause == EDANpcDeathCause::None || N.Action != EDANpcAction::Idle))
		{
			return Fail(OutError, TEXT("a dead NPC has no cause of death, or is still acting"));
		}
		if (N.bAlive && N.DeathCause != EDANpcDeathCause::None)
		{
			return Fail(OutError, TEXT("a living NPC has a cause of death"));
		}

		if (!ReadIds(R, N.Family.Parents) || !R.ReadI64(N.Family.Spouse.Value) || !ReadIds(R, N.Family.FormerSpouses)
			|| !ReadIds(R, N.Family.Children) || !ReadIds(R, N.Family.Siblings) || N.Family.Spouse.Value < 0)
		{
			return Fail(OutError, TEXT("an NPC family list is damaged"));
		}

		if (!R.ReadCount(MemoryCount, 100) || MemoryCount > MaxMemoriesPerNpc)
		{
			return Fail(OutError, TEXT("an NPC memory list is damaged"));
		}
		for (int32 m = 0; m < MemoryCount; ++m)
		{
			FDANpcMemory Memory;
			if (!ReadMemory(R, Memory))
			{
				return Fail(OutError, TEXT("an NPC memory is damaged or out of range"));
			}
			N.Memories.Add(MoveTemp(Memory));
		}
		S.Npcs.Add(MoveTemp(N));
	}

	if (SavedVersion >= 3)
	{
		int32 MarkCount = 0;
		if (!R.ReadCount(MarkCount, 4 + 4 + DAItemProvenancePersistence::MinBytes))
		{
			return Fail(OutError, TEXT("the list of maker's marks is damaged"));
		}
		for (int32 m = 0; m < MarkCount; ++m)
		{
			int32 NpcIndex = INDEX_NONE;
			int32 SlotIndex = INDEX_NONE;
			FDAItemProvenance Mark;
			if (!R.ReadI32(NpcIndex) || !R.ReadI32(SlotIndex) || !DAItemProvenancePersistence::Read(R, Mark)
				|| !S.Npcs.IsValidIndex(NpcIndex) || !S.Npcs[NpcIndex].Inventory.Slots.IsValidIndex(SlotIndex)
				|| S.Npcs[NpcIndex].Inventory.Slots[SlotIndex].Count != 1 || S.Npcs[NpcIndex].Inventory.Slots[SlotIndex].HasProvenance())
			{
				return Fail(OutError, TEXT("a maker's mark is damaged or belongs to no item"));
			}
			S.Npcs[NpcIndex].Inventory.Slots[SlotIndex].Provenance = MoveTemp(Mark);
		}
	}

	if (R.HasFailed() || !R.IsAtEnd())
	{
		return Fail(OutError, TEXT("NPC section has bytes left over or is cut short"));
	}
	if (!ValidateRelations(S.Npcs, OutError))
	{
		return false;
	}
	OutState = MoveTemp(S);
	return true;
}

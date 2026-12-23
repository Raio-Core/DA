// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAStructurePersistence.h"
#include "Persistence/DASaveCodec.h"

namespace DAStructurePersistencePrivate
{
	/** Id, eleven one-byte-or-more fields and the fixed numbers: no real structure is smaller. */
	constexpr int32 MinStructureBytes = 64;
	constexpr int32 PartBytes = 9;
	constexpr int32 MinItemBytes = 5;

	bool Refuse(FString& OutError, const TCHAR* Reason)
	{
		OutError = Reason;
		return false;
	}

	/** Bit for bit, so a position or time never drifts over many saves. */
	void WriteDouble(FDASaveWriter& W, double Value)
	{
		uint64 Bits = 0;
		FMemory::Memcpy(&Bits, &Value, sizeof(Bits));
		W.WriteU64(Bits);
	}

	bool ReadDouble(FDASaveReader& R, double& Out)
	{
		uint64 Bits = 0;
		if (!R.ReadU64(Bits))
		{
			return false;
		}
		FMemory::Memcpy(&Out, &Bits, sizeof(Out));
		return FMath::IsFinite(Out);
	}

	void WriteItems(FDASaveWriter& W, const TArray<FDAItemAmount>& Items)
	{
		W.WriteI32(Items.Num());
		for (const FDAItemAmount& Item : Items)
		{
			W.WriteName(Item.GetItemId());
			W.WriteI32(Item.Count);
		}
	}

	bool ReadItems(FDASaveReader& R, TArray<FDAItemAmount>& Out)
	{
		int32 Num = 0;
		if (!R.ReadCount(Num, MinItemBytes) || Num > FDAStructureLedger::MaxBillLines)
		{
			return false;
		}
		for (int32 Index = 0; Index < Num; ++Index)
		{
			FName Item;
			int32 Count = 0;
			if (!R.ReadName(Item) || !R.ReadI32(Count))
			{
				return false;
			}
			Out.Emplace(Item, Count);
		}
		return true;
	}

	/** Every delivered line is on the bill, once, and not above it. */
	bool FitsBill(const TArray<FDAItemAmount>& Delivered, const TArray<FDAItemAmount>& Bill)
	{
		TSet<FName> Seen;
		for (const FDAItemAmount& Line : Delivered)
		{
			const FDAItemAmount* Wanted = Bill.FindByPredicate([&Line](const FDAItemAmount& Entry) { return Entry.GetItemId() == Line.GetItemId(); });
			bool bTwice = false;
			Seen.Add(Line.GetItemId(), &bTwice);
			if (!Wanted || bTwice || Line.Count <= 0 || Line.Count > Wanted->Count)
			{
				return false;
			}
		}
		return true;
	}

	/** Does the progress fit the state? */
	bool FitsState(EDAStructureState State, float Progress)
	{
		switch (State)
		{
		case EDAStructureState::Staked: return Progress == 0.f;
		case EDAStructureState::Building: return Progress > 0.f && Progress < 1.f;
		case EDAStructureState::Standing: return Progress == 1.f;
		default: return Progress > 0.f && Progress <= 1.f;
		}
	}

	bool ReadPart(FDASaveReader& R, FDAStructurePart& Out)
	{
		uint8 Kind = 0, Material = 0, X = 0, Y = 0, Z = 0;
		if (!R.ReadU8(Kind) || !R.ReadU8(Material) || !R.ReadU8(Out.Turn) || !R.ReadU8(X) || !R.ReadU8(Y) || !R.ReadU8(Z) || !R.ReadU8(Out.Health)
			|| !R.ReadU16(Out.BuildOrder))
		{
			return false;
		}
		Out.Kind = static_cast<EDAPartKind>(Kind);
		Out.Material = static_cast<EDAPartMaterial>(Material);
		Out.X = static_cast<int8>(X);
		Out.Y = static_cast<int8>(Y);
		Out.Z = static_cast<int8>(Z);
		return Out.Kind < EDAPartKind::Count && Out.Material < EDAPartMaterial::Count && Out.Turn <= 3 && Out.Health <= 100 && Out.Z >= 0;
	}
}

void DAStructurePersistence::Write(const FDAStructureLedger& Ledger, TArray<uint8>& OutData)
{
	using namespace DAStructurePersistencePrivate;
	TArray<const FDAStructureRecord*> Records;
	Ledger.GetAll(Records);

	FDASaveWriter W;
	W.WriteI64(Ledger.GetNextId());
	W.WriteI64(Ledger.GetUpkeepClock());
	W.WriteI32(Records.Num());
	for (const FDAStructureRecord* Record : Records)
	{
		const FDAStructureView& View = Record->View;
		const FDAStructureRequest& Request = View.Request;
		W.WriteI64(View.Id.Value);
		W.WriteName(Request.CallerKey);
		W.WriteName(Request.Purpose);
		W.WriteName(Request.Region);
		W.WriteName(Request.TerritoryId);
		W.WriteU8(static_cast<uint8>(Request.OwnerKind));
		W.WriteString(Request.OwnerKey);
		const FVector Location = Request.Transform.GetLocation();
		WriteDouble(W, Location.X);
		WriteDouble(W, Location.Y);
		WriteDouble(W, Location.Z);
		// Yaw as the rotation itself: going through degrees would drift a little with every save.
		const FQuat Rotation = Request.Transform.GetRotation();
		WriteDouble(W, Rotation.Z);
		WriteDouble(W, Rotation.W);
		WriteDouble(W, Request.PlotHalfExtent.X);
		WriteDouble(W, Request.PlotHalfExtent.Y);
		W.WriteName(Request.Style);
		W.WriteI64(Request.Seed);
		WriteItems(W, Request.Bill);
		W.WriteBool(Request.bProtected);
		W.WriteBool(Request.bStartStanding);
		W.WriteU8(static_cast<uint8>(View.State));
		W.WriteFloat(View.Progress);
		W.WriteFloat(View.Integrity);
		WriteItems(W, View.Delivered);
		WriteDouble(W, View.StakedAt);
		WriteDouble(W, View.StateChangedAt);
		W.WriteI64(View.UpkeepPaidUntil);
		W.WriteI32(Record->Parts.Num());
		for (const FDAStructurePart& Part : Record->Parts)
		{
			W.WriteU8(static_cast<uint8>(Part.Kind));
			W.WriteU8(static_cast<uint8>(Part.Material));
			W.WriteU8(Part.Turn);
			W.WriteU8(static_cast<uint8>(Part.X));
			W.WriteU8(static_cast<uint8>(Part.Y));
			W.WriteU8(static_cast<uint8>(Part.Z));
			W.WriteU8(Part.Health);
			W.WriteU16(Part.BuildOrder);
		}
	}
	OutData = MoveTemp(W.GetBuffer());
}

bool DAStructurePersistence::Read(uint32 SavedVersion, const TArray<uint8>& Data, TArray<FDAStructureRecord>& OutRecords, int64& OutNextId, FString& OutError,
	int64* OutUpkeepClock)
{
	using namespace DAStructurePersistencePrivate;
	if (SavedVersion < 1 || SavedVersion > SectionVersion)
	{
		return Refuse(OutError, TEXT("structure section is from an unknown version"));
	}
	FDASaveReader R(Data);
	// Version 1 had no upkeep.
	const bool bHasUpkeep = SavedVersion >= 2;
	int64 NextId = 0;
	int64 UpkeepClock = 0;
	int32 NumRecords = 0;
	if (!R.ReadI64(NextId) || NextId < 1 || (bHasUpkeep && !R.ReadI64(UpkeepClock)) || UpkeepClock < 0
		|| !R.ReadCount(NumRecords, MinStructureBytes) || NumRecords > MaxStructures)
	{
		return Refuse(OutError, TEXT("structure section has a bad count"));
	}

	TArray<FDAStructureRecord> Records;
	Records.Reserve(NumRecords);
	TSet<FName> Keys;
	int64 LastId = 0;
	for (int32 Index = 0; Index < NumRecords; ++Index)
	{
		FDAStructureRecord Record;
		FDAStructureView& View = Record.View;
		FDAStructureRequest& Request = View.Request;
		uint8 OwnerKind = 0, State = 0;
		double X = 0.0, Y = 0.0, Z = 0.0, RotationZ = 0.0, RotationW = 0.0;
		int32 NumParts = 0;
		if (!R.ReadI64(View.Id.Value) || !R.ReadName(Request.CallerKey) || !R.ReadName(Request.Purpose) || !R.ReadName(Request.Region)
			|| !R.ReadName(Request.TerritoryId) || !R.ReadU8(OwnerKind) || !R.ReadString(Request.OwnerKey) || !ReadDouble(R, X) || !ReadDouble(R, Y)
			|| !ReadDouble(R, Z) || !ReadDouble(R, RotationZ) || !ReadDouble(R, RotationW) || !ReadDouble(R, Request.PlotHalfExtent.X) || !ReadDouble(R, Request.PlotHalfExtent.Y)
			|| !R.ReadName(Request.Style) || !R.ReadI64(Request.Seed) || !ReadItems(R, Request.Bill) || !R.ReadBool(Request.bProtected)
			|| !R.ReadBool(Request.bStartStanding) || !R.ReadU8(State) || !R.ReadFloat(View.Progress) || !R.ReadFloat(View.Integrity)
			|| !ReadItems(R, View.Delivered) || !ReadDouble(R, View.StakedAt) || !ReadDouble(R, View.StateChangedAt)
			|| (bHasUpkeep && !R.ReadI64(View.UpkeepPaidUntil)) || View.UpkeepPaidUntil < 0 || !R.ReadCount(NumParts, PartBytes) || NumParts > MaxPartsPerStructure)
		{
			return Refuse(OutError, TEXT("structure section is too short or has a bad number"));
		}
		Request.OwnerKind = static_cast<EDAStructureOwnerKind>(OwnerKind);
		if (FMath::Abs(RotationZ * RotationZ + RotationW * RotationW - 1.0) > 0.001)
		{
			return Refuse(OutError, TEXT("structure section has a bad rotation"));
		}
		Request.Transform = FTransform(FQuat(0.0, 0.0, RotationZ, RotationW), FVector(X, Y, Z));
		View.State = static_cast<EDAStructureState>(State);

		// Written in id order, so a repeated id shows up as one that does not grow.
		bool bKeyTwice = false;
		Keys.Add(Request.CallerKey, &bKeyTwice);
		if (View.Id.Value <= LastId || View.Id.Value >= NextId || bKeyTwice)
		{
			return Refuse(OutError, TEXT("structure section has a repeated structure"));
		}
		LastId = View.Id.Value;
		if (!FDAStructureLedger::IsSound(Request) || View.State > EDAStructureState::Ruined || !FMath::IsFinite(View.Progress)
			|| !FitsState(View.State, View.Progress) || !FMath::IsFinite(View.Integrity) || View.Integrity < 0.f || View.Integrity > 100.f
			|| !FitsBill(View.Delivered, Request.Bill))
		{
			return Refuse(OutError, TEXT("structure section has a bad structure"));
		}

		Record.Parts.Reserve(NumParts);
		for (int32 PartIndex = 0; PartIndex < NumParts; ++PartIndex)
		{
			FDAStructurePart Part;
			if (!ReadPart(R, Part))
			{
				return Refuse(OutError, TEXT("structure section has a bad piece"));
			}
			Record.Parts.Add(Part);
		}
		Records.Add(MoveTemp(Record));
	}
	if (!R.IsAtEnd())
	{
		return Refuse(OutError, TEXT("structure section has extra bytes"));
	}
	OutRecords = MoveTemp(Records);
	OutNextId = NextId;
	if (OutUpkeepClock)
	{
		*OutUpkeepClock = UpkeepClock;
	}
	return true;
}

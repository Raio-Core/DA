// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Persistence/DASaveCodec.h"
#include "Items/DAItemProvenancePersistence.h"
#include "Misc/Crc.h"

const TCHAR* const FDASaveCodec::PlayerRecordType = TEXT("Player");
const TCHAR* const FDASaveCodec::WorldRecordType = TEXT("World");

namespace DASaveCodecPrivate
{
	const uint8 Magic[4] = { 'D', 'A', 'S', 'V' };

	/** Smallest possible encodings, used to reject damaged counts before allocating. */
	constexpr int32 MinNameBytes = 4;
	constexpr int32 MinTraderBytes = 1 + MinNameBytes;
	constexpr int32 MinClaimItemBytes = MinNameBytes + 8;
	constexpr int32 MinOrderBytes = 8 + MinTraderBytes + MinNameBytes + 1 + 8 + 4 + 4 + 8;
	constexpr int32 MinClaimsEntryBytes = MinTraderBytes + 8 + 4;
	constexpr int32 MinItemStatsBytes = MinNameBytes + 8 + 8;
	constexpr int32 MinSlotBytes = MinNameBytes + 4;
	constexpr int32 MinSectionBytes = MinNameBytes + 4 + 4;
	constexpr int32 MinMarketBytes = MinNameBytes + 8 * 4 + 4 * 3 + 4 + 8 + 4 + 8 + 4;
	constexpr int32 MinPlayerBytes = 4 + 8 + 8 + 4 + 8 + 4;

	void WriteTrader(FDASaveWriter& Writer, const FDATraderId& Trader)
	{
		Writer.WriteU8(static_cast<uint8>(Trader.Kind));
		Writer.WriteName(Trader.Key);
	}

	bool ReadTrader(FDASaveReader& Reader, FDATraderId& Out)
	{
		uint8 Kind = 0;
		if (!Reader.ReadU8(Kind) || Kind > static_cast<uint8>(EDATraderKind::Npc))
		{
			return false;
		}
		Out.Kind = static_cast<EDATraderKind>(Kind);
		return Reader.ReadName(Out.Key);
	}

	void WriteItemCounts(FDASaveWriter& Writer, const TArray<FDAMarketClaimItem>& Items)
	{
		Writer.WriteI32(Items.Num());
		for (const FDAMarketClaimItem& Item : Items)
		{
			Writer.WriteName(Item.ItemId);
			Writer.WriteI64(Item.Count);
		}
	}

	bool ReadItemCounts(FDASaveReader& Reader, TArray<FDAMarketClaimItem>& Out)
	{
		int32 Count = 0;
		if (!Reader.ReadCount(Count, MinClaimItemBytes))
		{
			return false;
		}
		Out.Reset(Count);
		for (int32 Index = 0; Index < Count; ++Index)
		{
			FDAMarketClaimItem& Item = Out.AddDefaulted_GetRef();
			if (!Reader.ReadName(Item.ItemId) || !Reader.ReadI64(Item.Count))
			{
				return false;
			}
		}
		return true;
	}

	/**
	 * Wear on the items in a player's bags. Kept as a section of its own beside the slots, so records from before items
	 * had wear still load (as unworn) and the player schema version did not have to change.
	 */
	const FName WearSectionId(TEXT("DAItemWear"));
	constexpr uint32 WearSectionVersion = 1;
	constexpr int32 MinWearEntryBytes = 4 + MinNameBytes + 4;

	/** False (nothing to write) when no item is worn. */
	bool MakeWearSection(const FDAPlayerSaveRecord& Record, FDASaveSection& Out)
	{
		TArray<int32> WornSlots;
		for (int32 Index = 0; Index < Record.Slots.Num(); ++Index)
		{
			if (!Record.Slots[Index].IsEmpty() && Record.Slots[Index].Wear > 0)
			{
				WornSlots.Add(Index);
			}
		}
		// A section already here came from a newer build and was carried through unread. Two of one ID would not load.
		if (WornSlots.IsEmpty() || Record.Sections.ContainsByPredicate([](const FDASaveSection& Section) { return Section.Id == WearSectionId; }))
		{
			return false;
		}

		FDASaveWriter Writer;
		Writer.WriteI32(WornSlots.Num());
		for (const int32 Index : WornSlots)
		{
			Writer.WriteI32(Index);
			Writer.WriteName(Record.Slots[Index].ItemId);
			Writer.WriteI32(Record.Slots[Index].Wear);
		}
		Out.Id = WearSectionId;
		Out.Version = WearSectionVersion;
		Out.Data = Writer.GetBuffer();
		return true;
	}

	/** Moves the wear section, if there is one, onto the slots. False when it is damaged. */
	bool TakeWearSection(FDAPlayerSaveRecord& Record)
	{
		const int32 SectionIndex = Record.Sections.IndexOfByPredicate([](const FDASaveSection& Section) { return Section.Id == WearSectionId; });
		if (SectionIndex == INDEX_NONE || Record.Sections[SectionIndex].Version != WearSectionVersion)
		{
			return true;
		}

		FDASaveReader Reader(Record.Sections[SectionIndex].Data);
		int32 Count = 0;
		if (!Reader.ReadCount(Count, MinWearEntryBytes))
		{
			return false;
		}
		for (int32 Entry = 0; Entry < Count; ++Entry)
		{
			int32 SlotIndex = INDEX_NONE;
			FName ItemId;
			int32 Wear = 0;
			if (!Reader.ReadI32(SlotIndex) || !Reader.ReadName(ItemId) || !Reader.ReadI32(Wear) || Wear <= 0
				|| !Record.Slots.IsValidIndex(SlotIndex) || ItemId.IsNone() || Record.Slots[SlotIndex].ItemId != ItemId)
			{
				return false;
			}
			Record.Slots[SlotIndex].Wear = Wear;
		}
		if (!Reader.IsAtEnd())
		{
			return false;
		}
		Record.Sections.RemoveAt(SectionIndex);
		return true;
	}

	/** Maker's marks on the items in a player's bags, a section beside the slots for the same reason. */
	const FName MarkSectionId(TEXT("DAItemMarks"));
	constexpr uint32 MarkSectionVersion = 1;
	constexpr int32 MinMarkEntryBytes = 4 + MinNameBytes + DAItemProvenancePersistence::MinBytes;

	/** False (nothing to write) when no item is marked. */
	bool MakeMarkSection(const FDAPlayerSaveRecord& Record, FDASaveSection& Out)
	{
		TArray<int32> MarkedSlots;
		for (int32 Index = 0; Index < Record.Slots.Num(); ++Index)
		{
			if (!Record.Slots[Index].IsEmpty() && Record.Slots[Index].Count == 1 && Record.Slots[Index].HasProvenance())
			{
				MarkedSlots.Add(Index);
			}
		}
		if (MarkedSlots.IsEmpty() || Record.Sections.ContainsByPredicate([](const FDASaveSection& Section) { return Section.Id == MarkSectionId; }))
		{
			return false;
		}

		FDASaveWriter Writer;
		Writer.WriteI32(MarkedSlots.Num());
		for (const int32 Index : MarkedSlots)
		{
			Writer.WriteI32(Index);
			Writer.WriteName(Record.Slots[Index].ItemId);
			DAItemProvenancePersistence::Write(Writer, Record.Slots[Index].Provenance);
		}
		Out.Id = MarkSectionId;
		Out.Version = MarkSectionVersion;
		Out.Data = Writer.GetBuffer();
		return true;
	}

	/** Moves the marks section, if there is one, onto the slots. False when it is damaged. */
	bool TakeMarkSection(FDAPlayerSaveRecord& Record)
	{
		const int32 SectionIndex = Record.Sections.IndexOfByPredicate([](const FDASaveSection& Section) { return Section.Id == MarkSectionId; });
		if (SectionIndex == INDEX_NONE || Record.Sections[SectionIndex].Version != MarkSectionVersion)
		{
			return true;
		}

		FDASaveReader Reader(Record.Sections[SectionIndex].Data);
		int32 Count = 0;
		if (!Reader.ReadCount(Count, MinMarkEntryBytes))
		{
			return false;
		}
		for (int32 Entry = 0; Entry < Count; ++Entry)
		{
			int32 SlotIndex = INDEX_NONE;
			FName ItemId;
			FDAItemProvenance Mark;
			if (!Reader.ReadI32(SlotIndex) || !Reader.ReadName(ItemId) || !DAItemProvenancePersistence::Read(Reader, Mark)
				|| !Record.Slots.IsValidIndex(SlotIndex) || ItemId.IsNone() || Record.Slots[SlotIndex].ItemId != ItemId
				|| Record.Slots[SlotIndex].Count != 1 || Record.Slots[SlotIndex].HasProvenance())
			{
				return false;
			}
			Record.Slots[SlotIndex].Provenance = MoveTemp(Mark);
		}
		if (!Reader.IsAtEnd())
		{
			return false;
		}
		Record.Sections.RemoveAt(SectionIndex);
		return true;
	}

	/**
	 * Maker's marks on items held by the markets (open sell orders and claims), a world section beside the market records
	 * so their schema version did not have to change.
	 */
	const FName MarketMarkSectionId(TEXT("DAMarketMarks"));
	constexpr uint32 MarketMarkSectionVersion = 1;

	/** Region, whether it is an order, order ID or trader and item, mark count. */
	constexpr int32 MinMarketMarkEntryBytes = MinNameBytes + 1 + 8 + 4;

	void WriteMarks(FDASaveWriter& Writer, const TArray<FDAItemProvenance>& Marks)
	{
		Writer.WriteI32(Marks.Num());
		for (const FDAItemProvenance& Mark : Marks)
		{
			DAItemProvenancePersistence::Write(Writer, Mark);
		}
	}

	bool ReadMarks(FDASaveReader& Reader, TArray<FDAItemProvenance>& Out)
	{
		int32 Count = 0;
		if (!Reader.ReadCount(Count, DAItemProvenancePersistence::MinBytes))
		{
			return false;
		}
		for (int32 Index = 0; Index < Count; ++Index)
		{
			if (!DAItemProvenancePersistence::Read(Reader, Out.AddDefaulted_GetRef()))
			{
				return false;
			}
		}
		return true;
	}

	/** False (nothing to write) when the markets hold no marked item. */
	bool MakeMarketMarkSection(const FDAWorldSaveRecord& Record, FDASaveSection& Out)
	{
		if (Record.Sections.ContainsByPredicate([](const FDASaveSection& Section) { return Section.Id == MarketMarkSectionId; }))
		{
			return false;
		}
		int32 Count = 0;
		FDASaveWriter Entries;
		for (const FDAMarketSaveRecord& Market : Record.Markets)
		{
			for (const FDAMarketOrder& Order : Market.Orders)
			{
				if (!Order.Marks.IsEmpty())
				{
					Entries.WriteName(Market.RegionId);
					Entries.WriteBool(true);
					Entries.WriteI64(Order.OrderId);
					WriteMarks(Entries, Order.Marks);
					++Count;
				}
			}
			for (const FDAMarketClaimsEntry& Entry : Market.Claims)
			{
				for (const FDAMarketClaimItem& Item : Entry.Claims.Items)
				{
					if (!Item.Marks.IsEmpty())
					{
						Entries.WriteName(Market.RegionId);
						Entries.WriteBool(false);
						WriteTrader(Entries, Entry.Trader);
						Entries.WriteName(Item.ItemId);
						WriteMarks(Entries, Item.Marks);
						++Count;
					}
				}
			}
		}
		if (Count == 0)
		{
			return false;
		}
		FDASaveWriter Writer;
		Writer.WriteI32(Count);
		Out.Id = MarketMarkSectionId;
		Out.Version = MarketMarkSectionVersion;
		Out.Data = Writer.GetBuffer();
		Out.Data.Append(Entries.GetBuffer());
		return true;
	}

	/**
	 * Moves the market marks section, if there is one, onto the orders and claims. False when its bytes are damaged.
	 * Marks for an order or claim that is no longer there are dropped, not refused: a build from before this section
	 * carries it along unread while its markets go on trading, and those goods must still load.
	 */
	bool TakeMarketMarkSection(FDAWorldSaveRecord& Record)
	{
		const int32 SectionIndex = Record.Sections.IndexOfByPredicate([](const FDASaveSection& Section) { return Section.Id == MarketMarkSectionId; });
		if (SectionIndex == INDEX_NONE || Record.Sections[SectionIndex].Version != MarketMarkSectionVersion)
		{
			return true;
		}

		FDASaveReader Reader(Record.Sections[SectionIndex].Data);
		int32 Count = 0;
		if (!Reader.ReadCount(Count, MinMarketMarkEntryBytes))
		{
			return false;
		}
		for (int32 Index = 0; Index < Count; ++Index)
		{
			FName RegionId;
			bool bOrder = false;
			int64 OrderId = 0;
			FDATraderId Trader;
			FName ItemId;
			TArray<FDAItemProvenance> Marks;
			if (!Reader.ReadName(RegionId) || !Reader.ReadBool(bOrder)
				|| !(bOrder ? Reader.ReadI64(OrderId) : ReadTrader(Reader, Trader) && Reader.ReadName(ItemId))
				|| !ReadMarks(Reader, Marks))
			{
				return false;
			}

			FDAMarketSaveRecord* Market = Record.Markets.FindByPredicate([RegionId](const FDAMarketSaveRecord& Candidate) { return Candidate.RegionId == RegionId; });
			if (!Market)
			{
				continue;
			}
			if (bOrder)
			{
				FDAMarketOrder* Order = Market->Orders.FindByPredicate([OrderId](const FDAMarketOrder& Candidate) { return Candidate.OrderId == OrderId; });
				if (Order && Order->Side == EDAMarketSide::Sell && Marks.Num() <= Order->Remaining)
				{
					Order->Marks = MoveTemp(Marks);
				}
				continue;
			}
			FDAMarketClaimsEntry* Entry = Market->Claims.FindByPredicate([&Trader](const FDAMarketClaimsEntry& Candidate) { return Candidate.Trader == Trader; });
			FDAMarketClaimItem* Item = Entry ? Entry->Claims.Items.FindByPredicate([ItemId](const FDAMarketClaimItem& Candidate) { return Candidate.ItemId == ItemId; }) : nullptr;
			if (Item && Marks.Num() <= Item->Count)
			{
				Item->Marks = MoveTemp(Marks);
			}
		}
		if (!Reader.IsAtEnd())
		{
			return false;
		}
		Record.Sections.RemoveAt(SectionIndex);
		return true;
	}
}

const TCHAR* LexToString(EDASaveLoadResult Result)
{
	switch (Result)
	{
	case EDASaveLoadResult::Success: return TEXT("Success");
	case EDASaveLoadResult::NotFound: return TEXT("NotFound");
	case EDASaveLoadResult::Corrupt: return TEXT("Corrupt");
	case EDASaveLoadResult::WrongType: return TEXT("WrongType");
	case EDASaveLoadResult::VersionTooNew: return TEXT("VersionTooNew");
	case EDASaveLoadResult::NoMigration: return TEXT("NoMigration");
	case EDASaveLoadResult::BadData: return TEXT("BadData");
	case EDASaveLoadResult::IoError: return TEXT("IoError");
	}
	return TEXT("Unknown");
}

// ---- Writer ----

void FDASaveWriter::WriteU8(uint8 Value)
{
	Buffer.Add(Value);
}

void FDASaveWriter::WriteU16(uint16 Value)
{
	WriteU8(static_cast<uint8>(Value & 0xFF));
	WriteU8(static_cast<uint8>((Value >> 8) & 0xFF));
}

void FDASaveWriter::WriteU32(uint32 Value)
{
	for (int32 Shift = 0; Shift < 32; Shift += 8)
	{
		WriteU8(static_cast<uint8>((Value >> Shift) & 0xFF));
	}
}

void FDASaveWriter::WriteU64(uint64 Value)
{
	for (int32 Shift = 0; Shift < 64; Shift += 8)
	{
		WriteU8(static_cast<uint8>((Value >> Shift) & 0xFF));
	}
}

void FDASaveWriter::WriteFloat(float Value)
{
	uint32 Bits = 0;
	static_assert(sizeof(Bits) == sizeof(Value), "float must be 32 bits");
	FMemory::Memcpy(&Bits, &Value, sizeof(Bits));
	WriteU32(Bits);
}

void FDASaveWriter::WriteString(const FString& Value)
{
	const FTCHARToUTF8 Utf8(*Value);
	WriteU32(static_cast<uint32>(Utf8.Length()));
	WriteRaw(reinterpret_cast<const uint8*>(Utf8.Get()), Utf8.Length());
}

void FDASaveWriter::WriteName(FName Value)
{
	WriteString(Value.IsNone() ? FString() : Value.ToString());
}

void FDASaveWriter::WriteBytes(TConstArrayView<uint8> Bytes)
{
	WriteU32(static_cast<uint32>(Bytes.Num()));
	WriteRaw(Bytes.GetData(), Bytes.Num());
}

void FDASaveWriter::WriteRaw(const uint8* Data, int32 Num)
{
	if (Num > 0)
	{
		Buffer.Append(Data, Num);
	}
}

// ---- Reader ----

bool FDASaveReader::Take(int32 Num, const uint8*& OutPtr)
{
	if (bFailed || Num < 0 || Num > Remaining())
	{
		return Fail();
	}
	OutPtr = Data.GetData() + Offset;
	Offset += Num;
	return true;
}

bool FDASaveReader::ReadU8(uint8& Out)
{
	const uint8* Ptr = nullptr;
	if (!Take(1, Ptr))
	{
		return false;
	}
	Out = Ptr[0];
	return true;
}

bool FDASaveReader::ReadU16(uint16& Out)
{
	const uint8* Ptr = nullptr;
	if (!Take(2, Ptr))
	{
		return false;
	}
	Out = static_cast<uint16>(Ptr[0] | (Ptr[1] << 8));
	return true;
}

bool FDASaveReader::ReadU32(uint32& Out)
{
	const uint8* Ptr = nullptr;
	if (!Take(4, Ptr))
	{
		return false;
	}
	Out = 0;
	for (int32 Index = 0; Index < 4; ++Index)
	{
		Out |= static_cast<uint32>(Ptr[Index]) << (8 * Index);
	}
	return true;
}

bool FDASaveReader::ReadU64(uint64& Out)
{
	const uint8* Ptr = nullptr;
	if (!Take(8, Ptr))
	{
		return false;
	}
	Out = 0;
	for (int32 Index = 0; Index < 8; ++Index)
	{
		Out |= static_cast<uint64>(Ptr[Index]) << (8 * Index);
	}
	return true;
}

bool FDASaveReader::ReadI32(int32& Out)
{
	uint32 Value = 0;
	if (!ReadU32(Value))
	{
		return false;
	}
	Out = static_cast<int32>(Value);
	return true;
}

bool FDASaveReader::ReadI64(int64& Out)
{
	uint64 Value = 0;
	if (!ReadU64(Value))
	{
		return false;
	}
	Out = static_cast<int64>(Value);
	return true;
}

bool FDASaveReader::ReadBool(bool& bOut)
{
	uint8 Value = 0;
	if (!ReadU8(Value) || Value > 1)
	{
		return Fail();
	}
	bOut = Value == 1;
	return true;
}

bool FDASaveReader::ReadFloat(float& Out)
{
	uint32 Bits = 0;
	if (!ReadU32(Bits))
	{
		return false;
	}
	FMemory::Memcpy(&Out, &Bits, sizeof(Out));
	return true;
}

bool FDASaveReader::ReadString(FString& Out)
{
	uint32 Length = 0;
	if (!ReadU32(Length) || Length > static_cast<uint32>(MaxStringBytes))
	{
		return Fail();
	}
	const uint8* Ptr = nullptr;
	if (!Take(static_cast<int32>(Length), Ptr))
	{
		return false;
	}
	if (Length == 0)
	{
		Out.Reset();
		return true;
	}
	const FUTF8ToTCHAR Converted(reinterpret_cast<const ANSICHAR*>(Ptr), static_cast<int32>(Length));
	Out = FString(Converted.Length(), Converted.Get());
	return true;
}

bool FDASaveReader::ReadName(FName& Out)
{
	FString Text;
	if (!ReadString(Text))
	{
		return false;
	}
	if (Text.Len() >= NAME_SIZE)
	{
		return Fail();
	}
	Out = Text.IsEmpty() ? FName() : FName(*Text);
	return true;
}

bool FDASaveReader::ReadBytes(TArray<uint8>& Out)
{
	uint32 Length = 0;
	if (!ReadU32(Length) || Length > static_cast<uint32>(Remaining()))
	{
		return Fail();
	}
	const uint8* Ptr = nullptr;
	if (!Take(static_cast<int32>(Length), Ptr))
	{
		return false;
	}
	Out.Reset(static_cast<int32>(Length));
	Out.Append(Ptr, static_cast<int32>(Length));
	return true;
}

bool FDASaveReader::ReadRaw(uint8* Out, int32 Num)
{
	const uint8* Ptr = nullptr;
	if (!Take(Num, Ptr))
	{
		return false;
	}
	if (Num > 0)
	{
		FMemory::Memcpy(Out, Ptr, Num);
	}
	return true;
}

bool FDASaveReader::ReadCount(int32& OutCount, int32 MinBytesPerElement)
{
	int32 Count = 0;
	if (!ReadI32(Count) || Count < 0)
	{
		return Fail();
	}
	if (MinBytesPerElement > 0 && static_cast<int64>(Count) * MinBytesPerElement > Remaining())
	{
		return Fail();
	}
	OutCount = Count;
	return true;
}

// ---- Migrations ----

void FDASaveMigrations::Register(const FString& RecordType, uint32 FromVersion, FDASaveMigrationStep Step)
{
	Steps.FindOrAdd(RecordType).Add(FromVersion, MoveTemp(Step));
}

bool FDASaveMigrations::HasStep(const FString& RecordType, uint32 FromVersion) const
{
	const TMap<uint32, FDASaveMigrationStep>* TypeSteps = Steps.Find(RecordType);
	return TypeSteps && TypeSteps->Contains(FromVersion);
}

EDASaveLoadResult FDASaveMigrations::Upgrade(const FString& RecordType, uint32& InOutVersion, uint32 TargetVersion, TArray<uint8>& Payload, FString& OutError) const
{
	if (InOutVersion > TargetVersion)
	{
		OutError = FString::Printf(TEXT("%s record is version %u, newer than this build's %u"), *RecordType, InOutVersion, TargetVersion);
		return EDASaveLoadResult::VersionTooNew;
	}
	const TMap<uint32, FDASaveMigrationStep>* TypeSteps = Steps.Find(RecordType);
	while (InOutVersion < TargetVersion)
	{
		const FDASaveMigrationStep* Step = TypeSteps ? TypeSteps->Find(InOutVersion) : nullptr;
		if (!Step || !*Step)
		{
			OutError = FString::Printf(TEXT("no migration for %s record from version %u"), *RecordType, InOutVersion);
			return EDASaveLoadResult::NoMigration;
		}
		FString StepError;
		if (!(*Step)(Payload, StepError))
		{
			OutError = FString::Printf(TEXT("migration of %s record from version %u failed: %s"), *RecordType, InOutVersion, *StepError);
			return EDASaveLoadResult::BadData;
		}
		++InOutVersion;
	}
	return EDASaveLoadResult::Success;
}

// ---- Envelope ----

TArray<uint8> FDASaveCodec::Wrap(const FString& RecordType, uint32 SchemaVersion, TConstArrayView<uint8> Payload)
{
	FDASaveWriter Writer;
	Writer.WriteRaw(DASaveCodecPrivate::Magic, 4);
	Writer.WriteU16(EnvelopeVersion);
	Writer.WriteString(RecordType);
	Writer.WriteU32(SchemaVersion);
	Writer.WriteU64(static_cast<uint64>(Payload.Num()));
	Writer.WriteU32(FCrc::MemCrc32(Payload.GetData(), Payload.Num()));
	Writer.WriteRaw(Payload.GetData(), Payload.Num());
	return MoveTemp(Writer.GetBuffer());
}

EDASaveLoadResult FDASaveCodec::Unwrap(TConstArrayView<uint8> Bytes, FString& OutRecordType, uint32& OutSchemaVersion, TArray<uint8>& OutPayload, FString& OutError)
{
	FDASaveReader Reader(Bytes);

	uint8 FoundMagic[4] = { 0, 0, 0, 0 };
	if (!Reader.ReadRaw(FoundMagic, 4) || FMemory::Memcmp(FoundMagic, DASaveCodecPrivate::Magic, 4) != 0)
	{
		OutError = TEXT("not a DarkAge save (bad magic)");
		return EDASaveLoadResult::Corrupt;
	}
	uint16 FoundEnvelope = 0;
	if (!Reader.ReadU16(FoundEnvelope))
	{
		OutError = TEXT("truncated envelope");
		return EDASaveLoadResult::Corrupt;
	}
	if (FoundEnvelope > EnvelopeVersion)
	{
		OutError = FString::Printf(TEXT("envelope version %u is newer than this build's %u"), FoundEnvelope, EnvelopeVersion);
		return EDASaveLoadResult::VersionTooNew;
	}
	if (FoundEnvelope != EnvelopeVersion)
	{
		OutError = FString::Printf(TEXT("unknown envelope version %u"), FoundEnvelope);
		return EDASaveLoadResult::Corrupt;
	}

	uint64 PayloadSize = 0;
	uint32 Crc = 0;
	if (!Reader.ReadString(OutRecordType) || !Reader.ReadU32(OutSchemaVersion) || !Reader.ReadU64(PayloadSize) || !Reader.ReadU32(Crc))
	{
		OutError = TEXT("truncated envelope");
		return EDASaveLoadResult::Corrupt;
	}
	if (PayloadSize != static_cast<uint64>(Reader.Remaining()))
	{
		OutError = FString::Printf(TEXT("payload is %d bytes, envelope says %llu"), Reader.Remaining(), PayloadSize);
		return EDASaveLoadResult::Corrupt;
	}
	OutPayload.Reset(static_cast<int32>(PayloadSize));
	OutPayload.AddUninitialized(static_cast<int32>(PayloadSize));
	if (!Reader.ReadRaw(OutPayload.GetData(), static_cast<int32>(PayloadSize)))
	{
		OutError = TEXT("truncated payload");
		return EDASaveLoadResult::Corrupt;
	}
	if (FCrc::MemCrc32(OutPayload.GetData(), OutPayload.Num()) != Crc)
	{
		OutError = TEXT("checksum mismatch");
		return EDASaveLoadResult::Corrupt;
	}
	return EDASaveLoadResult::Success;
}

EDASaveLoadResult FDASaveCodec::UnwrapCurrent(TConstArrayView<uint8> Bytes, const FString& ExpectedType, uint32 CurrentVersion, TArray<uint8>& OutPayload, FString& OutError) const
{
	FString RecordType;
	uint32 Version = 0;
	const EDASaveLoadResult Result = Unwrap(Bytes, RecordType, Version, OutPayload, OutError);
	if (Result != EDASaveLoadResult::Success)
	{
		return Result;
	}
	if (RecordType != ExpectedType)
	{
		OutError = FString::Printf(TEXT("expected a %s record, found %s"), *ExpectedType, *RecordType);
		return EDASaveLoadResult::WrongType;
	}
	return Migrations.Upgrade(RecordType, Version, CurrentVersion, OutPayload, OutError);
}

// ---- Bodies ----

void FDASaveCodec::WriteSections(FDASaveWriter& Writer, const TArray<FDASaveSection>& Sections)
{
	Writer.WriteI32(Sections.Num());
	for (const FDASaveSection& Section : Sections)
	{
		Writer.WriteName(Section.Id);
		Writer.WriteU32(Section.Version);
		Writer.WriteBytes(Section.Data);
	}
}

bool FDASaveCodec::ReadSections(FDASaveReader& Reader, TArray<FDASaveSection>& OutSections)
{
	int32 Count = 0;
	if (!Reader.ReadCount(Count, DASaveCodecPrivate::MinSectionBytes))
	{
		return false;
	}
	OutSections.Reset(Count);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FDASaveSection& Section = OutSections.AddDefaulted_GetRef();
		if (!Reader.ReadName(Section.Id) || !Reader.ReadU32(Section.Version) || !Reader.ReadBytes(Section.Data) || Section.Id.IsNone())
		{
			return false;
		}
	}
	return true;
}

void FDASaveCodec::WritePlayerBody(FDASaveWriter& Writer, const FDAPlayerSaveRecord& Record)
{
	Writer.WriteString(Record.PlayerKey);
	Writer.WriteI64(Record.Revision);
	Writer.WriteI64(Record.SavedAtUnixSeconds);
	Writer.WriteI32(Record.Slots.Num());
	for (const FDAInventorySlot& Slot : Record.Slots)
	{
		const bool bEmpty = Slot.IsEmpty();
		Writer.WriteName(bEmpty ? FName() : Slot.ItemId);
		Writer.WriteI32(bEmpty ? 0 : Slot.Count);
	}
	Writer.WriteI64(Record.Coins);

	TArray<FDASaveSection> Sections = Record.Sections;
	FDASaveSection Wear;
	if (DASaveCodecPrivate::MakeWearSection(Record, Wear))
	{
		Sections.Add(MoveTemp(Wear));
	}
	FDASaveSection Marks;
	if (DASaveCodecPrivate::MakeMarkSection(Record, Marks))
	{
		Sections.Add(MoveTemp(Marks));
	}
	WriteSections(Writer, Sections);
}

bool FDASaveCodec::ReadPlayerBody(FDASaveReader& Reader, FDAPlayerSaveRecord& OutRecord)
{
	using namespace DASaveCodecPrivate;

	OutRecord = FDAPlayerSaveRecord();
	int32 SlotCount = 0;
	if (!Reader.ReadString(OutRecord.PlayerKey) || !Reader.ReadI64(OutRecord.Revision) || !Reader.ReadI64(OutRecord.SavedAtUnixSeconds)
		|| !Reader.ReadCount(SlotCount, MinSlotBytes) || SlotCount > FDAInventory::MaxSlotCount)
	{
		return false;
	}
	OutRecord.Slots.Reset(SlotCount);
	for (int32 Index = 0; Index < SlotCount; ++Index)
	{
		FDAInventorySlot& Slot = OutRecord.Slots.AddDefaulted_GetRef();
		if (!Reader.ReadName(Slot.ItemId) || !Reader.ReadI32(Slot.Count))
		{
			return false;
		}
		// An empty slot is written as (None, 0); anything else must be a real item with a sane count.
		const bool bEmpty = Slot.ItemId.IsNone() && Slot.Count == 0;
		const bool bFilled = !Slot.ItemId.IsNone() && Slot.Count > 0 && Slot.Count <= FDAInventory::MaxRequestCount;
		if (!bEmpty && !bFilled)
		{
			return false;
		}
	}
	return Reader.ReadI64(OutRecord.Coins) && ReadSections(Reader, OutRecord.Sections) && TakeWearSection(OutRecord) && TakeMarkSection(OutRecord);
}

void FDASaveCodec::WriteMarketBody(FDASaveWriter& Writer, const FDAMarketSaveRecord& Record)
{
	using namespace DASaveCodecPrivate;

	Writer.WriteName(Record.RegionId);
	Writer.WriteI64(Record.NextOrderId);
	Writer.WriteI64(Record.NextSequence);
	Writer.WriteI64(Record.ListingFeesCollected);
	Writer.WriteI64(Record.SalesTaxCollected);

	Writer.WriteI32(Record.Orders.Num());
	for (const FDAMarketOrder& Order : Record.Orders)
	{
		Writer.WriteI64(Order.OrderId);
		WriteTrader(Writer, Order.Owner);
		Writer.WriteName(Order.ItemId);
		Writer.WriteU8(static_cast<uint8>(Order.Side));
		Writer.WriteI64(Order.UnitPrice);
		Writer.WriteI32(Order.Quantity);
		Writer.WriteI32(Order.Remaining);
		Writer.WriteI64(Order.Sequence);
	}

	Writer.WriteI32(Record.Claims.Num());
	for (const FDAMarketClaimsEntry& Entry : Record.Claims)
	{
		WriteTrader(Writer, Entry.Trader);
		Writer.WriteI64(Entry.Claims.Coins);
		WriteItemCounts(Writer, Entry.Claims.Items);
	}

	Writer.WriteI32(Record.ItemStats.Num());
	for (const FDAMarketItemStats& Stats : Record.ItemStats)
	{
		Writer.WriteName(Stats.ItemId);
		Writer.WriteI64(Stats.LastTradePrice);
		Writer.WriteI64(Stats.TradedQuantity);
	}

	Writer.WriteI32(Record.Ledger.OrderCount);
	Writer.WriteI64(Record.Ledger.EscrowedCoins);
	WriteItemCounts(Writer, Record.Ledger.EscrowedItems);
	Writer.WriteI64(Record.Ledger.ClaimCoins);
	WriteItemCounts(Writer, Record.Ledger.ClaimItems);
}

bool FDASaveCodec::ReadMarketBody(FDASaveReader& Reader, FDAMarketSaveRecord& OutRecord)
{
	using namespace DASaveCodecPrivate;

	OutRecord = FDAMarketSaveRecord();
	if (!Reader.ReadName(OutRecord.RegionId) || !Reader.ReadI64(OutRecord.NextOrderId) || !Reader.ReadI64(OutRecord.NextSequence)
		|| !Reader.ReadI64(OutRecord.ListingFeesCollected) || !Reader.ReadI64(OutRecord.SalesTaxCollected))
	{
		return false;
	}

	int32 OrderCount = 0;
	if (!Reader.ReadCount(OrderCount, MinOrderBytes))
	{
		return false;
	}
	OutRecord.Orders.Reset(OrderCount);
	for (int32 Index = 0; Index < OrderCount; ++Index)
	{
		FDAMarketOrder& Order = OutRecord.Orders.AddDefaulted_GetRef();
		uint8 Side = 0;
		if (!Reader.ReadI64(Order.OrderId) || !ReadTrader(Reader, Order.Owner) || !Reader.ReadName(Order.ItemId) || !Reader.ReadU8(Side)
			|| Side > static_cast<uint8>(EDAMarketSide::Sell) || !Reader.ReadI64(Order.UnitPrice) || !Reader.ReadI32(Order.Quantity)
			|| !Reader.ReadI32(Order.Remaining) || !Reader.ReadI64(Order.Sequence))
		{
			return false;
		}
		Order.Side = static_cast<EDAMarketSide>(Side);
	}

	int32 ClaimCount = 0;
	if (!Reader.ReadCount(ClaimCount, MinClaimsEntryBytes))
	{
		return false;
	}
	OutRecord.Claims.Reset(ClaimCount);
	for (int32 Index = 0; Index < ClaimCount; ++Index)
	{
		FDAMarketClaimsEntry& Entry = OutRecord.Claims.AddDefaulted_GetRef();
		if (!ReadTrader(Reader, Entry.Trader) || !Reader.ReadI64(Entry.Claims.Coins) || !ReadItemCounts(Reader, Entry.Claims.Items))
		{
			return false;
		}
	}

	int32 StatsCount = 0;
	if (!Reader.ReadCount(StatsCount, MinItemStatsBytes))
	{
		return false;
	}
	OutRecord.ItemStats.Reset(StatsCount);
	for (int32 Index = 0; Index < StatsCount; ++Index)
	{
		FDAMarketItemStats& Stats = OutRecord.ItemStats.AddDefaulted_GetRef();
		if (!Reader.ReadName(Stats.ItemId) || !Reader.ReadI64(Stats.LastTradePrice) || !Reader.ReadI64(Stats.TradedQuantity))
		{
			return false;
		}
	}

	return Reader.ReadI32(OutRecord.Ledger.OrderCount) && Reader.ReadI64(OutRecord.Ledger.EscrowedCoins)
		&& ReadItemCounts(Reader, OutRecord.Ledger.EscrowedItems) && Reader.ReadI64(OutRecord.Ledger.ClaimCoins)
		&& ReadItemCounts(Reader, OutRecord.Ledger.ClaimItems);
}

// ---- Records ----

TArray<uint8> FDASaveCodec::EncodePlayer(const FDAPlayerSaveRecord& Record) const
{
	FDASaveWriter Writer;
	WritePlayerBody(Writer, Record);
	return Wrap(PlayerRecordType, PlayerSchemaVersion, Writer.GetBuffer());
}

EDASaveLoadResult FDASaveCodec::DecodePlayer(TConstArrayView<uint8> Bytes, FDAPlayerSaveRecord& OutRecord, FString& OutError) const
{
	TArray<uint8> Payload;
	const EDASaveLoadResult Result = UnwrapCurrent(Bytes, PlayerRecordType, PlayerSchemaVersion, Payload, OutError);
	if (Result != EDASaveLoadResult::Success)
	{
		return Result;
	}
	FDASaveReader Reader(Payload);
	if (!ReadPlayerBody(Reader, OutRecord) || !Reader.IsAtEnd())
	{
		OutError = TEXT("player record body does not parse");
		return EDASaveLoadResult::BadData;
	}
	return EDASaveLoadResult::Success;
}

TArray<uint8> FDASaveCodec::EncodeWorld(const FDAWorldSaveRecord& Record) const
{
	FDASaveWriter Writer;
	Writer.WriteI64(Record.Revision);
	Writer.WriteI64(Record.SavedAtUnixSeconds);
	Writer.WriteI32(Record.Markets.Num());
	for (const FDAMarketSaveRecord& Market : Record.Markets)
	{
		WriteMarketBody(Writer, Market);
	}
	Writer.WriteI32(Record.Players.Num());
	for (const FDAPlayerSaveRecord& Player : Record.Players)
	{
		WritePlayerBody(Writer, Player);
	}
	TArray<FDASaveSection> Sections = Record.Sections;
	FDASaveSection MarketMarks;
	if (DASaveCodecPrivate::MakeMarketMarkSection(Record, MarketMarks))
	{
		Sections.Add(MoveTemp(MarketMarks));
	}
	WriteSections(Writer, Sections);
	return Wrap(WorldRecordType, WorldSchemaVersion, Writer.GetBuffer());
}

EDASaveLoadResult FDASaveCodec::DecodeWorld(TConstArrayView<uint8> Bytes, FDAWorldSaveRecord& OutRecord, FString& OutError) const
{
	using namespace DASaveCodecPrivate;

	TArray<uint8> Payload;
	const EDASaveLoadResult Result = UnwrapCurrent(Bytes, WorldRecordType, WorldSchemaVersion, Payload, OutError);
	if (Result != EDASaveLoadResult::Success)
	{
		return Result;
	}

	OutRecord = FDAWorldSaveRecord();
	FDASaveReader Reader(Payload);
	int32 MarketCount = 0;
	int32 PlayerCount = 0;
	bool bOk = Reader.ReadI64(OutRecord.Revision) && Reader.ReadI64(OutRecord.SavedAtUnixSeconds) && Reader.ReadCount(MarketCount, MinMarketBytes);
	for (int32 Index = 0; bOk && Index < MarketCount; ++Index)
	{
		bOk = ReadMarketBody(Reader, OutRecord.Markets.AddDefaulted_GetRef());
	}
	bOk = bOk && Reader.ReadCount(PlayerCount, MinPlayerBytes);
	for (int32 Index = 0; bOk && Index < PlayerCount; ++Index)
	{
		bOk = ReadPlayerBody(Reader, OutRecord.Players.AddDefaulted_GetRef());
	}
	bOk = bOk && ReadSections(Reader, OutRecord.Sections) && Reader.IsAtEnd() && TakeMarketMarkSection(OutRecord);
	if (!bOk)
	{
		OutError = TEXT("world record body does not parse");
		return EDASaveLoadResult::BadData;
	}
	return EDASaveLoadResult::Success;
}

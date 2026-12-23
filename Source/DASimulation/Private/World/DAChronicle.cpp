// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "World/DAChronicle.h"

#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "World/DAWorldNames.h"

namespace DAChroniclePrivate
{
	FString CleanLabel(const FString& In, int32 MaxLen)
	{
		FString Trimmed = In.TrimStartAndEnd();
		if (Trimmed.Len() > MaxLen)
		{
			Trimmed.LeftInline(MaxLen);
		}
		return Trimmed;
	}

	FString DisplayRegion(FName RegionId)
	{
		if (RegionId.IsNone())
		{
			return TEXT("the Reach");
		}
		return FDAWorldNames::Get().RegionName(RegionId);
	}
}

FDAChronicleLog::FDAChronicleLog(int32 InMaxEntries)
	: MaxEntries(FMath::Max(1, InMaxEntries))
{
}

void FDAChronicleLog::Reset()
{
	NextEntryId = 1;
	Entries.Reset();
}

int64 FDAChronicleLog::Record(EDAChronicleKind Kind, const FString& ActorName, const FString& SubjectName,
	FName Region, FName FactionId, double SimTimeSeconds, bool bMilestone)
{
	const FString CleanActor = DAChroniclePrivate::CleanLabel(ActorName, 64);
	const FString CleanSubject = DAChroniclePrivate::CleanLabel(SubjectName, 96);
	if (CleanActor.IsEmpty() || CleanSubject.IsEmpty() || !FMath::IsFinite(SimTimeSeconds) || SimTimeSeconds < 0.0)
	{
		return 0;
	}

	// Kept aside: when every other entry is a milestone, the new one is the first to be evicted.
	const int64 NewId = NextEntryId++;
	FDAChronicleEntry Entry;
	Entry.EntryId = NewId;
	Entry.Kind = Kind;
	Entry.ActorName = CleanActor;
	Entry.SubjectName = CleanSubject;
	Entry.Region = Region;
	Entry.FactionId = FactionId;
	Entry.SimTimeSeconds = SimTimeSeconds;
	Entry.bMilestone = bMilestone;
	Entries.Add(MoveTemp(Entry));

	EvictIfNeeded();
	return NewId;
}

void FDAChronicleLog::EvictIfNeeded()
{
	while (Entries.Num() > MaxEntries)
	{
		int32 EvictIdx = INDEX_NONE;
		for (int32 i = 0; i < Entries.Num(); ++i)
		{
			if (!Entries[i].bMilestone)
			{
				EvictIdx = i;
				break;
			}
		}
		if (EvictIdx == INDEX_NONE)
		{
			EvictIdx = 0;
		}
		Entries.RemoveAt(EvictIdx);
	}
}

TArray<FDAChronicleEntry> FDAChronicleLog::QueryRecent(FName Region, FName FactionId, int32 MaxCount) const
{
	TArray<FDAChronicleEntry> Out;
	if (MaxCount <= 0 || Entries.IsEmpty())
	{
		return Out;
	}

	auto Score = [Region, FactionId](const FDAChronicleEntry& E) -> int32
	{
		int32 S = 0;
		if (!Region.IsNone() && E.Region == Region)
		{
			S += 4;
		}
		if (!FactionId.IsNone() && E.FactionId == FactionId)
		{
			S += 2;
		}
		if (E.bMilestone)
		{
			S += 1;
		}
		return S;
	};

	TArray<int32> Indices;
	Indices.Reserve(Entries.Num());
	for (int32 i = 0; i < Entries.Num(); ++i)
	{
		Indices.Add(i);
	}

	Indices.Sort([this, &Score](int32 A, int32 B)
	{
		const int32 SA = Score(Entries[A]);
		const int32 SB = Score(Entries[B]);
		if (SA != SB)
		{
			return SA > SB;
		}
		return Entries[A].EntryId > Entries[B].EntryId;
	});

	const int32 Count = FMath::Min(MaxCount, Indices.Num());
	Out.Reserve(Count);
	for (int32 i = 0; i < Count; ++i)
	{
		Out.Add(Entries[Indices[i]]);
	}
	return Out;
}

FString FDAChronicleLog::FormatStoryLine(const FDAChronicleEntry& Entry)
{
	const FString Place = DAChroniclePrivate::DisplayRegion(Entry.Region);
	switch (Entry.Kind)
	{
	case EDAChronicleKind::BossSlain:
		return FString::Printf(TEXT("Folk still speak of %s bringing down %s in %s."), *Entry.ActorName, *Entry.SubjectName, *Place);
	case EDAChronicleKind::KeepClaimed:
		return FString::Printf(TEXT("%s raised their banner over %s in %s."), *Entry.ActorName, *Entry.SubjectName, *Place);
	case EDAChronicleKind::KeepFallen:
		return FString::Printf(TEXT("Word came from %s that %s fell to %s."), *Place, *Entry.SubjectName, *Entry.ActorName);
	case EDAChronicleKind::MasterworkForged:
		return FString::Printf(TEXT("The forges of %s rang when %s stamped %s."), *Place, *Entry.ActorName, *Entry.SubjectName);
	case EDAChronicleKind::BountyClaimed:
		return FString::Printf(TEXT("%s collected the price on %s's head near %s."), *Entry.ActorName, *Entry.SubjectName, *Place);
	case EDAChronicleKind::TownFallen:
		return FString::Printf(TEXT("Dark news: %s in %s was lost to %s."), *Entry.SubjectName, *Place, *Entry.ActorName);
	case EDAChronicleKind::TownReclaimed:
		return FString::Printf(TEXT("%s cleared %s and relit the hearths of %s."), *Entry.ActorName, *Entry.SubjectName, *Place);
	case EDAChronicleKind::WarWon:
		return FString::Printf(TEXT("At %s, %s carried the field against %s."), *Place, *Entry.ActorName, *Entry.SubjectName);
	case EDAChronicleKind::HeroicFeat:
	default:
		return FString::Printf(TEXT("Travellers tell of %s and %s in %s."), *Entry.ActorName, *Entry.SubjectName, *Place);
	}
}

void FDAChronicleLog::WriteBytes(TArray<uint8>& OutBytes) const
{
	OutBytes.Reset();
	FMemoryWriter Ar(OutBytes, /*bIsPersistent=*/ true);

	int64 SavedNextId = NextEntryId;
	int32 Count = Entries.Num();
	Ar << SavedNextId;
	Ar << Count;

	for (const FDAChronicleEntry& Entry : Entries)
	{
		int64 Id = Entry.EntryId;
		uint8 KindByte = static_cast<uint8>(Entry.Kind);
		FString Actor = Entry.ActorName;
		FString Subject = Entry.SubjectName;
		FString RegionStr = Entry.Region.IsNone() ? FString() : Entry.Region.ToString();
		FString FactionStr = Entry.FactionId.IsNone() ? FString() : Entry.FactionId.ToString();
		double TimeSec = Entry.SimTimeSeconds;
		uint8 Milestone = Entry.bMilestone ? 1 : 0;

		Ar << Id;
		Ar << KindByte;
		Ar << Actor;
		Ar << Subject;
		Ar << RegionStr;
		Ar << FactionStr;
		Ar << TimeSec;
		Ar << Milestone;
	}
}

bool FDAChronicleLog::ReadBytes(uint32 SavedVersion, const TArray<uint8>& InBytes, FString& OutError)
{
	if (SavedVersion != SectionVersion)
	{
		OutError = FString::Printf(TEXT("Unsupported DAChronicle version %u"), SavedVersion);
		return false;
	}

	FMemoryReader Ar(InBytes, /*bIsPersistent=*/ true);
	Ar.SetLimitSize(16 * 1024 * 1024);

	int64 LoadedNextId = 0;
	int32 Count = 0;
	Ar << LoadedNextId;
	Ar << Count;
	if (Ar.IsError() || LoadedNextId < 1 || Count < 0 || Count > 4096)
	{
		OutError = TEXT("Invalid DAChronicle header");
		return false;
	}

	TArray<FDAChronicleEntry> Loaded;
	Loaded.Reserve(Count);
	int64 PrevId = 0;

	for (int32 i = 0; i < Count; ++i)
	{
		FDAChronicleEntry Entry;
		uint8 KindByte = 0;
		FString RegionStr;
		FString FactionStr;
		uint8 Milestone = 0;

		Ar << Entry.EntryId;
		Ar << KindByte;
		Ar << Entry.ActorName;
		Ar << Entry.SubjectName;
		Ar << RegionStr;
		Ar << FactionStr;
		Ar << Entry.SimTimeSeconds;
		Ar << Milestone;

		if (Ar.IsError()
			|| Entry.EntryId <= PrevId
			|| Entry.EntryId >= LoadedNextId
			|| KindByte > static_cast<uint8>(EDAChronicleKind::HeroicFeat)
			|| Entry.ActorName.IsEmpty()
			|| Entry.SubjectName.IsEmpty()
			|| !FMath::IsFinite(Entry.SimTimeSeconds)
			|| Entry.SimTimeSeconds < 0.0)
		{
			OutError = TEXT("Corrupt DAChronicle entry");
			return false;
		}

		Entry.Kind = static_cast<EDAChronicleKind>(KindByte);
		Entry.Region = RegionStr.IsEmpty() ? NAME_None : FName(*RegionStr);
		Entry.FactionId = FactionStr.IsEmpty() ? NAME_None : FName(*FactionStr);
		Entry.bMilestone = (Milestone != 0);
		PrevId = Entry.EntryId;
		Loaded.Add(MoveTemp(Entry));
	}

	if (!Ar.AtEnd())
	{
		OutError = TEXT("Trailing bytes in DAChronicle section");
		return false;
	}

	NextEntryId = LoadedNextId;
	Entries = MoveTemp(Loaded);
	EvictIfNeeded();
	return true;
}

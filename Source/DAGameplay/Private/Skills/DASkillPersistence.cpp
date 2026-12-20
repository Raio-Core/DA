// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Skills/DASkillPersistence.h"
#include "Persistence/DASaveCodec.h"

namespace DASkillPersistencePrivate
{
	/** Name (at least a 4-byte length), i64, u8. */
	constexpr int32 MinEntryBytes = 4 + 8 + 1;
}

void DASkillPersistence::Write(const FDASkillSet& Set, TArray<uint8>& OutData)
{
	FDASaveWriter Writer;
	Writer.WriteU32(static_cast<uint32>(Set.Skills.Num()));
	for (const FDASkillProgress& P : Set.Skills)
	{
		Writer.WriteName(P.SkillId);
		Writer.WriteI64(P.Xp);
		Writer.WriteU8(static_cast<uint8>(P.Lock));
	}
	OutData = MoveTemp(Writer.GetBuffer());
}

bool DASkillPersistence::Read(uint32 SavedVersion, const TArray<uint8>& Data, FDASkillSet& OutSet, FString& OutError)
{
	if (SavedVersion != SectionVersion)
	{
		OutError = FString::Printf(TEXT("skills section version %u is not %u"), SavedVersion, SectionVersion);
		return false;
	}
	FDASaveReader Reader(Data);
	int32 Count = 0;
	if (!Reader.ReadCount(Count, DASkillPersistencePrivate::MinEntryBytes) || Count > MaxSkills)
	{
		OutError = TEXT("skills: bad count");
		return false;
	}
	FDASkillSet Loaded;
	Loaded.Skills.Reserve(Count);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FDASkillProgress P;
		uint8 Lock = 0;
		Reader.ReadName(P.SkillId);
		Reader.ReadI64(P.Xp);
		Reader.ReadU8(Lock);
		if (Reader.HasFailed())
		{
			OutError = TEXT("skills: truncated");
			return false;
		}
		if (P.SkillId.IsNone() || P.Xp < 0 || Lock > static_cast<uint8>(EDASkillLock::Lower))
		{
			OutError = FString::Printf(TEXT("skills: bad entry %d"), Index);
			return false;
		}
		if (Loaded.Find(P.SkillId))
		{
			OutError = FString::Printf(TEXT("skills: %s listed twice"), *P.SkillId.ToString());
			return false;
		}
		P.Lock = static_cast<EDASkillLock>(Lock);
		Loaded.Skills.Add(P);
	}
	if (!Reader.IsAtEnd())
	{
		OutError = TEXT("skills: trailing bytes");
		return false;
	}
	OutSet = MoveTemp(Loaded);
	return true;
}

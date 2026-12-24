// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Character/DACharacterPersistence.h"
#include "Character/DACharacterCreation.h"
#include "Persistence/DASaveCodec.h"

namespace DACharacterPersistencePrivate
{
	/** Two length-prefixed strings. */
	constexpr int32 MinPairBytes = 4 + 4;

	bool CheckVersion(const TCHAR* What, uint32 SavedVersion, FString& OutError)
	{
		if (SavedVersion != DACharacterPersistence::SectionVersion)
		{
			OutError = FString::Printf(TEXT("%s section version %u is not %u"), What, SavedVersion, DACharacterPersistence::SectionVersion);
			return false;
		}
		return true;
	}
}

void DACharacterPersistence::Write(const FDACharacterProfile& Profile, TArray<uint8>& OutData)
{
	FDASaveWriter Writer;
	Writer.WriteU32(Profile.CharacterId.A);
	Writer.WriteU32(Profile.CharacterId.B);
	Writer.WriteU32(Profile.CharacterId.C);
	Writer.WriteU32(Profile.CharacterId.D);
	Writer.WriteI64(Profile.CreatedAt);
	Writer.WriteString(Profile.CharacterName);
	Writer.WriteName(Profile.Homeland);
	Writer.WriteU8(static_cast<uint8>(Profile.Look.Sex));
	Writer.WriteU8(Profile.Look.HeightPercent);
	Writer.WriteU32(static_cast<uint32>(Profile.Look.Choices.Num()));
	for (const FDALookChoice& Choice : Profile.Look.Choices)
	{
		Writer.WriteName(Choice.Slot);
		Writer.WriteName(Choice.Option);
	}
	OutData = MoveTemp(Writer.GetBuffer());
}

bool DACharacterPersistence::Read(uint32 SavedVersion, const TArray<uint8>& Data, FDACharacterProfile& OutProfile, FString& OutError)
{
	if (!DACharacterPersistencePrivate::CheckVersion(TEXT("character"), SavedVersion, OutError))
	{
		return false;
	}
	FDASaveReader Reader(Data);
	FDACharacterProfile Loaded;
	uint8 Sex = 0;
	int32 Count = 0;
	Reader.ReadU32(Loaded.CharacterId.A);
	Reader.ReadU32(Loaded.CharacterId.B);
	Reader.ReadU32(Loaded.CharacterId.C);
	Reader.ReadU32(Loaded.CharacterId.D);
	Reader.ReadI64(Loaded.CreatedAt);
	Reader.ReadString(Loaded.CharacterName);
	Reader.ReadName(Loaded.Homeland);
	Reader.ReadU8(Sex);
	Reader.ReadU8(Loaded.Look.HeightPercent);
	if (!Reader.ReadCount(Count, DACharacterPersistencePrivate::MinPairBytes) || Reader.HasFailed() || Count > FDACharacterCreation::MaxChoices)
	{
		OutError = TEXT("character: truncated or bad count");
		return false;
	}
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FDALookChoice& Choice = Loaded.Look.Choices.AddDefaulted_GetRef();
		Reader.ReadName(Choice.Slot);
		Reader.ReadName(Choice.Option);
	}
	if (Reader.HasFailed() || !Reader.IsAtEnd())
	{
		OutError = TEXT("character: truncated or trailing bytes");
		return false;
	}
	if (!Loaded.CharacterId.IsValid() || Loaded.CharacterName.IsEmpty() || Sex > static_cast<uint8>(EDACharacterSex::Male))
	{
		OutError = TEXT("character: bad ID, name or sex");
		return false;
	}
	Loaded.Look.Sex = static_cast<EDACharacterSex>(Sex);
	OutProfile = MoveTemp(Loaded);
	return true;
}

void DACharacterPersistence::WriteNames(const FDACharacterNames& Names, TArray<uint8>& OutData)
{
	// Sorted, so the same names always give the same bytes.
	TArray<FString> Keys;
	for (const TPair<FString, FDACharacterNames::FClaim>& Pair : Names.GetClaims())
	{
		if (Pair.Value.bSaved)
		{
			Keys.Add(Pair.Key);
		}
	}
	Keys.Sort();

	FDASaveWriter Writer;
	Writer.WriteU32(static_cast<uint32>(Keys.Num()));
	for (const FString& Key : Keys)
	{
		Writer.WriteString(Key);
		Writer.WriteString(Names.GetClaims().FindChecked(Key).PlayerKey);
	}
	OutData = MoveTemp(Writer.GetBuffer());
}

bool DACharacterPersistence::ReadNames(uint32 SavedVersion, const TArray<uint8>& Data, FDACharacterNames& OutNames, FString& OutError)
{
	if (!DACharacterPersistencePrivate::CheckVersion(TEXT("character names"), SavedVersion, OutError))
	{
		return false;
	}
	FDASaveReader Reader(Data);
	int32 Count = 0;
	if (!Reader.ReadCount(Count, DACharacterPersistencePrivate::MinPairBytes))
	{
		OutError = TEXT("character names: bad count");
		return false;
	}
	FDACharacterNames Loaded;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FString Key;
		FString PlayerKey;
		Reader.ReadString(Key);
		Reader.ReadString(PlayerKey);
		if (Reader.HasFailed() || !Loaded.Claim(Key, PlayerKey, /*bSaved*/ true))
		{
			OutError = FString::Printf(TEXT("character names: bad entry %d"), Index);
			return false;
		}
	}
	if (!Reader.IsAtEnd())
	{
		OutError = TEXT("character names: trailing bytes");
		return false;
	}
	OutNames = MoveTemp(Loaded);
	return true;
}

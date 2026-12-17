// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Persistence/DASaveStore.h"

namespace DASaveStorePrivate
{
	const TCHAR* const KeyPrefix = TEXT("k-");

	bool IsPlainKeyChar(ANSICHAR Char)
	{
		return (Char >= 'a' && Char <= 'z') || (Char >= '0' && Char <= '9') || Char == '_' || Char == '-';
	}

	int32 HexValue(TCHAR Char)
	{
		if (Char >= TEXT('0') && Char <= TEXT('9'))
		{
			return Char - TEXT('0');
		}
		if (Char >= TEXT('A') && Char <= TEXT('F'))
		{
			return Char - TEXT('A') + 10;
		}
		return -1;
	}

	FString CopySuffix(EDASaveCopy Copy)
	{
		switch (Copy)
		{
		case EDASaveCopy::Temp: return FString(FDAFileSaveStore::Extension) + FDAFileSaveStore::TempSuffix;
		case EDASaveCopy::Backup: return FString(FDAFileSaveStore::Extension) + FDAFileSaveStore::BackupSuffix;
		case EDASaveCopy::Primary:
		default: return FDAFileSaveStore::Extension;
		}
	}
}

FDAFileSaveStore::FDAFileSaveStore(TSharedRef<IDASaveFileSystem> InFileSystem, const FString& InRootDirectory)
	: FileSystem(MoveTemp(InFileSystem))
	, RootDirectory(InRootDirectory)
{
}

FString FDAFileSaveStore::EncodeKey(const FString& Key)
{
	using namespace DASaveStorePrivate;

	if (Key.IsEmpty())
	{
		return FString();
	}
	static const TCHAR* const Hex = TEXT("0123456789ABCDEF");
	const FTCHARToUTF8 Utf8(*Key);
	FString Out(KeyPrefix);
	for (int32 Index = 0; Index < Utf8.Length(); ++Index)
	{
		const ANSICHAR Char = Utf8.Get()[Index];
		if (IsPlainKeyChar(Char))
		{
			Out.AppendChar(static_cast<TCHAR>(Char));
		}
		else
		{
			const uint8 Byte = static_cast<uint8>(Char);
			Out.AppendChar(TEXT('~'));
			Out.AppendChar(Hex[Byte >> 4]);
			Out.AppendChar(Hex[Byte & 0xF]);
		}
	}
	return Out.Len() <= MaxEncodedKeyLength ? Out : FString();
}

bool FDAFileSaveStore::DecodeKey(const FString& FileStem, FString& OutKey)
{
	using namespace DASaveStorePrivate;

	if (!FileStem.StartsWith(KeyPrefix, ESearchCase::CaseSensitive) || FileStem.Len() <= 2 || FileStem.Len() > MaxEncodedKeyLength)
	{
		return false;
	}
	TArray<uint8> Bytes;
	for (int32 Index = 2; Index < FileStem.Len(); ++Index)
	{
		const TCHAR Char = FileStem[Index];
		if (Char == TEXT('~'))
		{
			if (Index + 2 >= FileStem.Len())
			{
				return false;
			}
			const int32 High = HexValue(FileStem[Index + 1]);
			const int32 Low = HexValue(FileStem[Index + 2]);
			if (High < 0 || Low < 0)
			{
				return false;
			}
			const uint8 Byte = static_cast<uint8>((High << 4) | Low);
			if (IsPlainKeyChar(static_cast<ANSICHAR>(Byte)))
			{
				return false; // EncodeKey never escapes these, so this name isn't one of ours.
			}
			Bytes.Add(Byte);
			Index += 2;
		}
		else if (Char < 128 && IsPlainKeyChar(static_cast<ANSICHAR>(Char)))
		{
			Bytes.Add(static_cast<uint8>(Char));
		}
		else
		{
			return false;
		}
	}
	const FUTF8ToTCHAR Converted(reinterpret_cast<const ANSICHAR*>(Bytes.GetData()), Bytes.Num());
	OutKey = FString(Converted.Length(), Converted.Get());
	// Reject names that are not exactly what EncodeKey produces for the decoded key (bad UTF-8, for example).
	return EncodeKey(OutKey) == FileStem;
}

bool FDAFileSaveStore::IsValidCategory(const FString& Category)
{
	if (Category.IsEmpty() || Category.Len() > 32)
	{
		return false;
	}
	for (const TCHAR Char : Category)
	{
		const bool bOk = (Char >= TEXT('A') && Char <= TEXT('Z')) || (Char >= TEXT('a') && Char <= TEXT('z')) || (Char >= TEXT('0') && Char <= TEXT('9'));
		if (!bOk)
		{
			return false;
		}
	}
	return true;
}

FString FDAFileSaveStore::GetPath(const FString& Category, const FString& Key, EDASaveCopy Copy) const
{
	const FString Stem = EncodeKey(Key);
	if (Stem.IsEmpty() || !IsValidCategory(Category))
	{
		return FString();
	}
	return RootDirectory / Category / (Stem + DASaveStorePrivate::CopySuffix(Copy));
}

EDASaveLoadResult FDAFileSaveStore::Write(const FString& Category, const FString& Key, TConstArrayView<uint8> Bytes, FString& OutError)
{
	const FString Final = GetPath(Category, Key, EDASaveCopy::Primary);
	if (Final.IsEmpty())
	{
		OutError = FString::Printf(TEXT("'%s/%s' is not a valid save key"), *Category, *Key);
		return EDASaveLoadResult::BadData;
	}
	const FString Temp = GetPath(Category, Key, EDASaveCopy::Temp);
	const FString Backup = GetPath(Category, Key, EDASaveCopy::Backup);

	if (!FileSystem->MakeDirectory(RootDirectory / Category))
	{
		OutError = FString::Printf(TEXT("could not create %s"), *(RootDirectory / Category));
		return EDASaveLoadResult::IoError;
	}
	if (!FileSystem->WriteFileDurable(Temp, Bytes))
	{
		OutError = FString::Printf(TEXT("could not write %s"), *Temp);
		return EDASaveLoadResult::IoError;
	}

	// Read back what reached the disk before trusting it.
	TArray<uint8> Check;
	if (!FileSystem->ReadFile(Temp, Check) || Check.Num() != Bytes.Num() || FMemory::Memcmp(Check.GetData(), Bytes.GetData(), Bytes.Num()) != 0)
	{
		OutError = FString::Printf(TEXT("%s did not read back as written"), *Temp);
		return EDASaveLoadResult::IoError;
	}

	// Keep the previous version. Not atomic, but only ever a fallback, and each copy carries its own checksum.
	if (FileSystem->FileExists(Final) && !FileSystem->CopyFile(Final, Backup))
	{
		OutError = FString::Printf(TEXT("could not back up %s (continuing)"), *Final);
	}

	if (!FileSystem->ReplaceFileAtomic(Temp, Final))
	{
		OutError = FString::Printf(TEXT("could not move %s into place"), *Temp);
		return EDASaveLoadResult::IoError;
	}
	return EDASaveLoadResult::Success;
}

EDASaveLoadResult FDAFileSaveStore::Read(const FString& Category, const FString& Key, EDASaveCopy Copy, TArray<uint8>& OutBytes, FString& OutError) const
{
	const FString Path = GetPath(Category, Key, Copy);
	if (Path.IsEmpty())
	{
		OutError = FString::Printf(TEXT("'%s/%s' is not a valid save key"), *Category, *Key);
		return EDASaveLoadResult::BadData;
	}
	if (!FileSystem->FileExists(Path))
	{
		return EDASaveLoadResult::NotFound;
	}
	if (!FileSystem->ReadFile(Path, OutBytes))
	{
		OutError = FString::Printf(TEXT("could not read %s"), *Path);
		return EDASaveLoadResult::IoError;
	}
	return EDASaveLoadResult::Success;
}

bool FDAFileSaveStore::ListKeys(const FString& Category, TArray<FString>& OutKeys) const
{
	OutKeys.Reset();
	if (!IsValidCategory(Category))
	{
		return false;
	}
	TArray<FString> Names;
	if (!FileSystem->ListFiles(RootDirectory / Category, Names))
	{
		return false;
	}
	const FString Suffixes[] = {
		DASaveStorePrivate::CopySuffix(EDASaveCopy::Temp),
		DASaveStorePrivate::CopySuffix(EDASaveCopy::Backup),
		DASaveStorePrivate::CopySuffix(EDASaveCopy::Primary),
	};
	TSet<FString> Seen;
	for (const FString& Name : Names)
	{
		for (const FString& Suffix : Suffixes)
		{
			if (Name.EndsWith(Suffix, ESearchCase::CaseSensitive))
			{
				FString Key;
				if (DecodeKey(Name.LeftChop(Suffix.Len()), Key) && !Seen.Contains(Key))
				{
					Seen.Add(Key);
					OutKeys.Add(Key);
				}
				break;
			}
		}
	}
	OutKeys.Sort([](const FString& A, const FString& B) { return A.Compare(B, ESearchCase::CaseSensitive) < 0; });
	return true;
}

FString FDAFileSaveStore::Describe() const
{
	return FString::Printf(TEXT("files under %s"), *RootDirectory);
}

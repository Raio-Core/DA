// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Persistence/DASaveStore.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformFileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#elif PLATFORM_UNIX || PLATFORM_MAC
#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#endif

namespace DASavePlatformFileSystemPrivate
{
	/** Absolute path in the form the OS calls below expect. */
	FString ToOsPath(const FString& Path)
	{
		return IFileManager::Get().ConvertToAbsolutePathForExternalAppForWrite(*Path);
	}

	/**
	 * IFileManager::Move with replace deletes the target before moving, which leaves a moment with no file at all.
	 * These calls swap the file in one step instead.
	 */
	bool AtomicReplace(const FString& From, const FString& To)
	{
#if PLATFORM_WINDOWS
		const FString OsFrom = ToOsPath(From);
		const FString OsTo = ToOsPath(To);
		return ::MoveFileExW(*OsFrom, *OsTo, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#elif PLATFORM_UNIX || PLATFORM_MAC
		const FString OsFrom = ToOsPath(From);
		const FString OsTo = ToOsPath(To);
		if (::rename(TCHAR_TO_UTF8(*OsFrom), TCHAR_TO_UTF8(*OsTo)) != 0)
		{
			return false;
		}
		// Make the rename itself durable: flush the directory entry.
		const int Dir = ::open(TCHAR_TO_UTF8(*FPaths::GetPath(OsTo)), O_RDONLY);
		if (Dir >= 0)
		{
			::fsync(Dir);
			::close(Dir);
		}
		return true;
#else
		// No known atomic replace on this platform. Fall back to the engine's move; readers still have .tmp/.bak.
		return IFileManager::Get().Move(*To, *From, /*bReplace*/ true, /*bEvenIfReadOnly*/ false, /*bAttributes*/ false, /*bDoNotRetryOrError*/ true);
#endif
	}

	class FPlatformSaveFileSystem final : public IDASaveFileSystem
	{
	public:
		virtual bool FileExists(const FString& Path) const override
		{
			return Platform().FileExists(*Path);
		}

		virtual bool ReadFile(const FString& Path, TArray<uint8>& OutBytes) const override
		{
			return FFileHelper::LoadFileToArray(OutBytes, *Path, FILEREAD_Silent);
		}

		virtual bool WriteFileDurable(const FString& Path, TConstArrayView<uint8> Bytes) override
		{
			TUniquePtr<IFileHandle> Handle(Platform().OpenWrite(*Path, /*bAppend*/ false, /*bAllowRead*/ false));
			if (!Handle)
			{
				return false;
			}
			if (Bytes.Num() > 0 && !Handle->Write(Bytes.GetData(), Bytes.Num()))
			{
				return false;
			}
			// bFullFlush asks the OS to put the bytes on the disk, not just in its cache.
			return Handle->Flush(/*bFullFlush*/ true);
		}

		virtual bool ReplaceFileAtomic(const FString& From, const FString& To) override
		{
			return AtomicReplace(From, To);
		}

		virtual bool CopyFile(const FString& From, const FString& To) override
		{
			return Platform().CopyFile(*To, *From);
		}

		virtual bool DeleteFile(const FString& Path) override
		{
			return !Platform().FileExists(*Path) || Platform().DeleteFile(*Path);
		}

		virtual bool MakeDirectory(const FString& Path) override
		{
			return Platform().DirectoryExists(*Path) || Platform().CreateDirectoryTree(*Path);
		}

		virtual bool ListFiles(const FString& Directory, TArray<FString>& OutFileNames) const override
		{
			OutFileNames.Reset();
			if (!Platform().DirectoryExists(*Directory))
			{
				return true;
			}
			return Platform().IterateDirectory(*Directory, [&OutFileNames](const TCHAR* Path, bool bIsDirectory)
			{
				if (!bIsDirectory)
				{
					OutFileNames.Add(FPaths::GetCleanFilename(Path));
				}
				return true;
			});
		}

	private:
		static IPlatformFile& Platform()
		{
			return FPlatformFileManager::Get().GetPlatformFile();
		}
	};
}

TSharedRef<IDASaveFileSystem> FDASaveFileSystems::CreatePlatform()
{
	return MakeShared<DASavePlatformFileSystemPrivate::FPlatformSaveFileSystem>();
}

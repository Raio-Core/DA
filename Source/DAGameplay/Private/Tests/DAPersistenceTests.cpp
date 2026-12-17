// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for server saving: the save format, atomic file writes, market save and load with the
// conservation check, inventory restore rules, checkpoint recovery, and the rule that per-session IDs are
// never saved. Everything runs on plain data and an in-memory file system, so no world or disk is needed.
// Run: Window > Test Automation, filter "DA.Gameplay.Persistence", or
//   UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.Gameplay.Persistence;Quit" -unattended -nullrhi -nosound

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Economy/DACoinPurse.h"
#include "Items/DAInventory.h"
#include "Items/DAItemDefinition.h"
#include "Market/DAMarketAccount.h"
#include "Market/DARegionalMarket.h"
#include "Misc/Guid.h"
#include "Persistence/DAMarketConservation.h"
#include "Persistence/DAPersistenceCore.h"
#include "Persistence/DAPersistenceRules.h"
#include "Persistence/DASaveCodec.h"
#include "Persistence/DASaveStore.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

namespace DAPersistenceTests
{
	constexpr EAutomationTestFlags PersistenceTestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	/** Serves transient item definitions, standing in for UDAItemCatalogSubsystem. */
	class FTestCatalog : public FDAItemCatalog
	{
	public:
		FTestCatalog()
		{
			const FString PackageName = FString::Printf(TEXT("/Temp/DAPersistenceTest_%s"), *FGuid::NewGuid().ToString(EGuidFormats::Digits));
			Package.Reset(CreatePackage(*PackageName));
			Package->SetFlags(RF_Transient);
		}

		void AddItem(FName ItemId, int32 MaxStack, float Weight = 0.f)
		{
			UDAItemDefinition* Def = NewObject<UDAItemDefinition>(Package.Get(), ItemId, RF_Transient);
			Def->MaxStack = MaxStack;
			Def->Weight = Weight;
			Items.Add(ItemId, TStrongObjectPtr<UDAItemDefinition>(Def));
		}

		void SetMaxStack(FName ItemId, int32 MaxStack)
		{
			if (TStrongObjectPtr<UDAItemDefinition>* Found = Items.Find(ItemId))
			{
				(*Found)->MaxStack = MaxStack;
			}
		}

		virtual const UDAItemDefinition* FindItemDefinition(FName ItemId) const override
		{
			const TStrongObjectPtr<UDAItemDefinition>* Found = Items.Find(ItemId);
			return Found ? Found->Get() : nullptr;
		}

		virtual const UDARecipeDefinition* FindRecipeDefinition(FName RecipeId) const override
		{
			return nullptr;
		}

	private:
		TStrongObjectPtr<UPackage> Package;
		TMap<FName, TStrongObjectPtr<UDAItemDefinition>> Items;
	};

	const FName ItemGrain(TEXT("Item_Grain"));
	const FName ItemOre(TEXT("Item_IronOre"));
	const FName ItemSword(TEXT("Item_Sword"));
	const FName ItemRetired(TEXT("Item_Retired"));
	const FName TestRegion(TEXT("MarketRegion_Test"));

	void MakeCatalog(FTestCatalog& Catalog)
	{
		Catalog.AddItem(ItemGrain, 100, 0.1f);
		Catalog.AddItem(ItemOre, 50, 1.f);
		Catalog.AddItem(ItemSword, 1, 5.f);
	}

	/**
	 * Files in memory, with faults on demand. A path containing FailWritesContaining fails WriteFileDurable after
	 * writing only half the bytes (a torn write); FailReplace fails the atomic move; CorruptNextWrite flips a
	 * byte after a write so the read-back check sees it.
	 */
	class FFakeFileSystem : public IDASaveFileSystem
	{
	public:
		TMap<FString, TArray<uint8>> Files;
		FString FailWritesContaining;
		bool bFailReplace = false;
		bool bCorruptNextWrite = false;
		int32 ReplaceCalls = 0;

		virtual bool FileExists(const FString& Path) const override { return Files.Contains(Path); }

		virtual bool ReadFile(const FString& Path, TArray<uint8>& OutBytes) const override
		{
			const TArray<uint8>* Found = Files.Find(Path);
			if (!Found)
			{
				return false;
			}
			OutBytes = *Found;
			return true;
		}

		virtual bool WriteFileDurable(const FString& Path, TConstArrayView<uint8> Bytes) override
		{
			if (!FailWritesContaining.IsEmpty() && Path.Contains(FailWritesContaining))
			{
				TArray<uint8>& Torn = Files.FindOrAdd(Path);
				Torn = TArray<uint8>(Bytes.GetData(), Bytes.Num() / 2);
				return false;
			}
			TArray<uint8>& File = Files.FindOrAdd(Path);
			File = TArray<uint8>(Bytes.GetData(), Bytes.Num());
			if (bCorruptNextWrite && File.Num() > 0)
			{
				File[File.Num() - 1] ^= 0xFF;
				bCorruptNextWrite = false;
			}
			return true;
		}

		virtual bool ReplaceFileAtomic(const FString& From, const FString& To) override
		{
			++ReplaceCalls;
			if (bFailReplace || !Files.Contains(From))
			{
				return false;
			}
			TArray<uint8> Moved = Files.FindAndRemoveChecked(From);
			Files.Add(To, MoveTemp(Moved));
			return true;
		}

		virtual bool CopyFile(const FString& From, const FString& To) override
		{
			const TArray<uint8>* Found = Files.Find(From);
			if (!Found)
			{
				return false;
			}
			const TArray<uint8> Copy = *Found;
			Files.Add(To, Copy);
			return true;
		}

		virtual bool DeleteFile(const FString& Path) override
		{
			Files.Remove(Path);
			return true;
		}

		virtual bool MakeDirectory(const FString& Path) override { return true; }

		virtual bool ListFiles(const FString& Directory, TArray<FString>& OutFileNames) const override
		{
			OutFileNames.Reset();
			const FString Prefix = Directory + TEXT("/");
			for (const TPair<FString, TArray<uint8>>& Pair : Files)
			{
				if (Pair.Key.StartsWith(Prefix, ESearchCase::CaseSensitive) && !Pair.Key.RightChop(Prefix.Len()).Contains(TEXT("/")))
				{
					OutFileNames.Add(Pair.Key.RightChop(Prefix.Len()));
				}
			}
			return true;
		}

		/** A file's bytes, or none if it does not exist. */
		TArray<uint8> Bytes(const FString& Path) const
		{
			const TArray<uint8>* Found = Files.Find(Path);
			return Found ? *Found : TArray<uint8>();
		}

		void FlipByte(const FString& Path, int32 Index)
		{
			TArray<uint8>* File = Files.Find(Path);
			if (File && File->IsValidIndex(Index))
			{
				(*File)[Index] ^= 0x5A;
			}
		}
	};

	const FString TestRoot(TEXT("SaveRoot"));

	struct FTestEnv
	{
		TSharedRef<FFakeFileSystem> Fs = MakeShared<FFakeFileSystem>();
		TSharedRef<FDAFileSaveStore> Store = MakeShared<FDAFileSaveStore>(Fs, TestRoot);
		int64 Clock = 1000;

		TUniquePtr<FDAPersistenceCore> MakeCore()
		{
			TUniquePtr<FDAPersistenceCore> Core = MakeUnique<FDAPersistenceCore>(Store);
			Core->SetClock([this]() { return Clock++; });
			return Core;
		}

		FString PlayerPath(const FString& Key, EDASaveCopy Copy = EDASaveCopy::Primary) const
		{
			return Store->GetPath(FDAPersistenceCore::PlayerCategory, Key, Copy);
		}

		FString CheckpointPath(EDASaveCopy Copy = EDASaveCopy::Primary) const
		{
			return Store->GetPath(FDAPersistenceCore::WorldCategory, FDAPersistenceCore::CheckpointKey, Copy);
		}
	};

	/** A trader as plain data, how the NPC simulation trades. */
	struct FTrader
	{
		FTrader(const FDAItemCatalog& InCatalog, FDATraderId InId, int64 Coins, int32 Slots = 10)
			: Catalog(InCatalog), Id(InId), Purse(Coins)
		{
			Inventory.Initialize(Slots);
		}

		FDAMarketPlaceResult Place(FDARegionalMarket& Market, FName ItemId, EDAMarketSide Side, int64 UnitPrice, int32 Quantity)
		{
			FDAMarketOrderRequest Request;
			Request.ItemId = ItemId;
			Request.Side = Side;
			Request.UnitPrice = UnitPrice;
			Request.Quantity = Quantity;
			FDAInventoryMarketAccount Account(Id, Inventory, Purse, Catalog);
			return Market.PlaceOrder(Catalog, Account, Request);
		}

		const FDAItemCatalog& Catalog;
		FDATraderId Id;
		FDAInventory Inventory;
		FDACoinPurse Purse;
	};

	FDAMarketTuning TestTuning()
	{
		FDAMarketTuning Tuning;
		Tuning.ListingFeeBasisPoints = 100;
		Tuning.MinListingFee = 1;
		Tuning.SalesTaxBasisPoints = 200;
		return Tuning;
	}

	/**
	 * A market with resting buys and sells, partial fills, a cancel (refund claim) and sale proceeds waiting,
	 * plus one order and claim from a per-session player that must never be saved.
	 */
	struct FBusyMarket
	{
		FTestCatalog Catalog;
		FDARegionalMarket Market;
		FTrader Farmer;
		FTrader Smith;
		FTrader Alice;
		FTrader Guest;

		FBusyMarket()
			: Farmer(Catalog, FDATraderId::Npc(TEXT("Npc_Farmer_7")), 500)
			, Smith(Catalog, FDATraderId::Npc(TEXT("Npc_Smith_2")), 5000)
			, Alice(Catalog, FDATraderId::Player(TEXT("steam_76561198000000001")), 10000)
			, Guest(Catalog, FDATraderId::SessionFallback(3), 1000)
		{
			MakeCatalog(Catalog);
			Market.Initialize(TestRegion, TestTuning());
			Farmer.Inventory.AddItem(Catalog, ItemGrain, 300);
			Smith.Inventory.AddItem(Catalog, ItemSword, 3);
			Guest.Inventory.AddItem(Catalog, ItemOre, 20);

			Farmer.Place(Market, ItemGrain, EDAMarketSide::Sell, 12, 100);  // rests
			Farmer.Place(Market, ItemGrain, EDAMarketSide::Sell, 15, 50);   // rests behind
			Alice.Place(Market, ItemGrain, EDAMarketSide::Buy, 12, 30);     // fills 30 from the first sell: proceeds to Farmer, grain to Alice
			Alice.Place(Market, ItemOre, EDAMarketSide::Buy, 40, 10);       // rests, holds 400 coin
			Smith.Place(Market, ItemSword, EDAMarketSide::Sell, 900, 2);    // rests
			const int64 ToCancel = Alice.Place(Market, ItemSword, EDAMarketSide::Buy, 500, 1).OrderId;
			Market.CancelOrder(Alice.Id, ToCancel);                         // refund claim for Alice
			Guest.Place(Market, ItemOre, EDAMarketSide::Sell, 40, 5);       // fills 5 of Alice's buy: Guest gets a claim
			Guest.Place(Market, ItemOre, EDAMarketSide::Sell, 60, 10);      // rests: a session-owned order
		}
	};

	void ExpectResult(FAutomationTestBase& Test, const TCHAR* What, EDASaveLoadResult Actual, EDASaveLoadResult Expected)
	{
		Test.TestEqual(What, FString(LexToString(Actual)), FString(LexToString(Expected)));
	}

	FDAPlayerSaveRecord MakePlayer(const FString& Key, int64 Coins)
	{
		FDAPlayerSaveRecord Record;
		Record.PlayerKey = Key;
		Record.Coins = Coins;
		Record.Slots.Add(FDAInventorySlot(ItemGrain, 42));
		Record.Slots.Add(FDAInventorySlot());
		Record.Slots.Add(FDAInventorySlot(ItemSword, 1));
		FDASaveSection Equipment;
		Equipment.Id = TEXT("Equipment");
		Equipment.Version = 3;
		Equipment.Data = { 1, 2, 3, 250 };
		Record.Sections.Add(Equipment);
		return Record;
	}

	bool SamePlayer(const FDAPlayerSaveRecord& A, const FDAPlayerSaveRecord& B)
	{
		return A.PlayerKey == B.PlayerKey && A.Coins == B.Coins && A.Slots == B.Slots && A.Sections == B.Sections && A.Revision == B.Revision;
	}

	bool SameOrders(const TArray<FDAMarketOrder>& A, const TArray<FDAMarketOrder>& B)
	{
		if (A.Num() != B.Num())
		{
			return false;
		}
		for (int32 Index = 0; Index < A.Num(); ++Index)
		{
			const FDAMarketOrder& X = A[Index];
			const FDAMarketOrder& Y = B[Index];
			if (X.OrderId != Y.OrderId || X.Owner != Y.Owner || X.ItemId != Y.ItemId || X.Side != Y.Side || X.UnitPrice != Y.UnitPrice
				|| X.Quantity != Y.Quantity || X.Remaining != Y.Remaining || X.Sequence != Y.Sequence)
			{
				return false;
			}
		}
		return true;
	}
}

// The tests sit inside the namespace rather than behind a using-directive: in a unity build this file shares a
// translation unit with DAMarketTests.cpp, whose helpers have the same names.
namespace DAPersistenceTests
{

// ---- Save format ----

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPersistenceCodecPlayerTest, "DA.Gameplay.Persistence.Codec.PlayerRoundTrip", PersistenceTestFlags)
bool FDAPersistenceCodecPlayerTest::RunTest(const FString& Parameters)
{
	FDASaveCodec Codec;
	FDAPlayerSaveRecord Saved = MakePlayer(TEXT("eos|Ælfrida_ÿ"), FDACoinPurse::MaxCoins);
	Saved.Revision = 1234567890123LL;
	Saved.SavedAtUnixSeconds = 1700000000;

	FDAPlayerSaveRecord Loaded;
	FString Error;
	ExpectResult(*this, TEXT("Decode"), Codec.DecodePlayer(Codec.EncodePlayer(Saved), Loaded, Error), EDASaveLoadResult::Success);
	TestTrue(TEXT("Every field survives, including non-ASCII keys and opaque sections"), SamePlayer(Saved, Loaded));
	TestEqual(TEXT("Saved time"), Loaded.SavedAtUnixSeconds, int64(1700000000));
	TestTrue(TEXT("Same bytes every time"), Codec.EncodePlayer(Saved) == Codec.EncodePlayer(Loaded));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPersistenceCodecDamageTest, "DA.Gameplay.Persistence.Codec.RejectsDamage", PersistenceTestFlags)
bool FDAPersistenceCodecDamageTest::RunTest(const FString& Parameters)
{
	FDASaveCodec Codec;
	const TArray<uint8> Good = Codec.EncodePlayer(MakePlayer(TEXT("steam_1"), 77));

	// Every truncation fails cleanly.
	int32 Accepted = 0;
	for (int32 Length = 0; Length < Good.Num(); ++Length)
	{
		FDAPlayerSaveRecord Loaded;
		FString Error;
		if (Codec.DecodePlayer(TArrayView<const uint8>(Good.GetData(), Length), Loaded, Error) == EDASaveLoadResult::Success)
		{
			++Accepted;
		}
	}
	TestEqual(TEXT("No truncated file decodes"), Accepted, 0);

	// Every single-byte flip fails cleanly (header fields, checksum or payload).
	Accepted = 0;
	for (int32 Index = 0; Index < Good.Num(); ++Index)
	{
		TArray<uint8> Bad = Good;
		Bad[Index] ^= 0x01;
		FDAPlayerSaveRecord Loaded;
		FString Error;
		if (Codec.DecodePlayer(Bad, Loaded, Error) == EDASaveLoadResult::Success)
		{
			++Accepted;
		}
	}
	TestEqual(TEXT("No flipped file decodes"), Accepted, 0);

	TArray<uint8> Longer = Good;
	Longer.Add(0);
	FDAPlayerSaveRecord Loaded;
	FString Error;
	ExpectResult(*this, TEXT("Trailing bytes"), Codec.DecodePlayer(Longer, Loaded, Error), EDASaveLoadResult::Corrupt);

	FDAWorldSaveRecord World;
	ExpectResult(*this, TEXT("A player file read as the world"), Codec.DecodeWorld(Good, World, Error), EDASaveLoadResult::WrongType);

	// A well-formed envelope around a body that does not parse.
	const TArray<uint8> Junk = FDASaveCodec::Wrap(FDASaveCodec::PlayerRecordType, FDASaveCodec::PlayerSchemaVersion, TArray<uint8>({ 1, 2, 3 }));
	ExpectResult(*this, TEXT("Bad body"), Codec.DecodePlayer(Junk, Loaded, Error), EDASaveLoadResult::BadData);

	// A huge element count with no bytes behind it must not allocate or read out of bounds.
	FDASaveWriter Writer;
	Writer.WriteString(TEXT("steam_1"));
	Writer.WriteI64(1);
	Writer.WriteI64(1);
	Writer.WriteI32(MAX_int32);
	const TArray<uint8> HugeCount = FDASaveCodec::Wrap(FDASaveCodec::PlayerRecordType, FDASaveCodec::PlayerSchemaVersion, Writer.GetBuffer());
	ExpectResult(*this, TEXT("Absurd slot count"), Codec.DecodePlayer(HugeCount, Loaded, Error), EDASaveLoadResult::BadData);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPersistenceCodecVersionTest, "DA.Gameplay.Persistence.Codec.VersionMismatch", PersistenceTestFlags)
bool FDAPersistenceCodecVersionTest::RunTest(const FString& Parameters)
{
	FDASaveCodec Codec;
	FDASaveWriter Body;
	FDASaveCodec::WritePlayerBody(Body, MakePlayer(TEXT("steam_1"), 5));

	FDAPlayerSaveRecord Loaded;
	FString Error;
	const TArray<uint8> FromNewerBuild = FDASaveCodec::Wrap(FDASaveCodec::PlayerRecordType, FDASaveCodec::PlayerSchemaVersion + 1, Body.GetBuffer());
	ExpectResult(*this, TEXT("Newer schema is refused"), Codec.DecodePlayer(FromNewerBuild, Loaded, Error), EDASaveLoadResult::VersionTooNew);

	TArray<uint8> NewerEnvelope = Codec.EncodePlayer(MakePlayer(TEXT("steam_1"), 5));
	NewerEnvelope[4] = static_cast<uint8>(FDASaveCodec::EnvelopeVersion + 1); // u16 envelope version follows the 4-byte magic
	ExpectResult(*this, TEXT("Newer envelope is refused"), Codec.DecodePlayer(NewerEnvelope, Loaded, Error), EDASaveLoadResult::VersionTooNew);

	// Version 0 is older than this build and nothing upgrades it.
	const TArray<uint8> FromOlderBuild = FDASaveCodec::Wrap(FDASaveCodec::PlayerRecordType, 0, Body.GetBuffer());
	ExpectResult(*this, TEXT("Older schema without a migration"), Codec.DecodePlayer(FromOlderBuild, Loaded, Error), EDASaveLoadResult::NoMigration);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPersistenceCodecMigrationTest, "DA.Gameplay.Persistence.Codec.MigrationHook", PersistenceTestFlags)
bool FDAPersistenceCodecMigrationTest::RunTest(const FString& Parameters)
{
	// Pretend version 0 had no sections at the end; the 0 -> 1 step appends an empty section list.
	FDAPlayerSaveRecord Original = MakePlayer(TEXT("steam_9"), 321);
	Original.Sections.Reset();
	FDASaveWriter Body;
	FDASaveCodec::WritePlayerBody(Body, Original);
	TArray<uint8> OldPayload = Body.GetBuffer();
	OldPayload.SetNum(OldPayload.Num() - 4); // the old layout ends before the section count
	const TArray<uint8> OldFile = FDASaveCodec::Wrap(FDASaveCodec::PlayerRecordType, 0, OldPayload);

	FDASaveCodec Codec;
	int32 StepsRun = 0;
	Codec.GetMigrations().Register(FDASaveCodec::PlayerRecordType, 0, [&StepsRun](TArray<uint8>& Payload, FString& OutError)
	{
		++StepsRun;
		FDASaveWriter Tail;
		Tail.WriteI32(0);
		Payload.Append(Tail.GetBuffer());
		return true;
	});
	TestTrue(TEXT("Step registered"), Codec.GetMigrations().HasStep(FDASaveCodec::PlayerRecordType, 0));

	FDAPlayerSaveRecord Loaded;
	FString Error;
	ExpectResult(*this, TEXT("Old file loads through the step"), Codec.DecodePlayer(OldFile, Loaded, Error), EDASaveLoadResult::Success);
	TestEqual(TEXT("Step ran once"), StepsRun, 1);
	TestEqual(TEXT("Coin kept"), Loaded.Coins, int64(321));
	TestTrue(TEXT("Slots kept"), Loaded.Slots == Original.Slots);
	TestEqual(TEXT("No sections in the old layout"), Loaded.Sections.Num(), 0);

	FDASaveCodec Refusing;
	Refusing.GetMigrations().Register(FDASaveCodec::PlayerRecordType, 0, [](TArray<uint8>&, FString& OutError)
	{
		OutError = TEXT("cannot convert");
		return false;
	});
	ExpectResult(*this, TEXT("A step that refuses"), Refusing.DecodePlayer(OldFile, Loaded, Error), EDASaveLoadResult::BadData);
	return true;
}

// ---- Atomic file store ----

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPersistenceStoreKeysTest, "DA.Gameplay.Persistence.Store.KeyEncoding", PersistenceTestFlags)
bool FDAPersistenceStoreKeysTest::RunTest(const FString& Parameters)
{
	const TCHAR* Keys[] = { TEXT("steam_76561198000000001"), TEXT("ABCdef"), TEXT("con"), TEXT("a/b\\c:d*e?f"), TEXT("eos|0002abc"), TEXT("Ælfrida ÿ ~"), TEXT("..") };
	TSet<FString> Stems;
	for (const TCHAR* Key : Keys)
	{
		const FString Stem = FDAFileSaveStore::EncodeKey(Key);
		FString Decoded;
		TestTrue(*FString::Printf(TEXT("'%s' round-trips"), Key), FDAFileSaveStore::DecodeKey(Stem, Decoded) && Decoded == Key);
		TestTrue(*FString::Printf(TEXT("'%s' is a safe file name"), Key), Stem.StartsWith(TEXT("k-"), ESearchCase::CaseSensitive) && !Stem.Contains(TEXT("/")) && !Stem.Contains(TEXT("\\")) && !Stem.Contains(TEXT(".")));
		Stems.Add(Stem.ToLower());
	}
	TestEqual(TEXT("Distinct even on a case-insensitive disk"), Stems.Num(), static_cast<int32>(UE_ARRAY_COUNT(Keys)));
	TestTrue(TEXT("Upper and lower case differ"), FDAFileSaveStore::EncodeKey(TEXT("Ab")).ToLower() != FDAFileSaveStore::EncodeKey(TEXT("ab")).ToLower());
	TestTrue(TEXT("Empty key refused"), FDAFileSaveStore::EncodeKey(TEXT("")).IsEmpty());
	TestTrue(TEXT("Over-long key refused"), FDAFileSaveStore::EncodeKey(FString::ChrN(200, TEXT('x'))).IsEmpty());
	FString Decoded;
	TestFalse(TEXT("Foreign file name"), FDAFileSaveStore::DecodeKey(TEXT("notes"), Decoded));
	TestFalse(TEXT("Needless escape"), FDAFileSaveStore::DecodeKey(TEXT("k-~61"), Decoded));
	TestFalse(TEXT("Cut escape"), FDAFileSaveStore::DecodeKey(TEXT("k-~4"), Decoded));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPersistenceStoreAtomicTest, "DA.Gameplay.Persistence.Store.AtomicWrites", PersistenceTestFlags)
bool FDAPersistenceStoreAtomicTest::RunTest(const FString& Parameters)
{
	FTestEnv Env;
	FDASaveCodec Codec;
	const FString Key(TEXT("steam_1"));
	const TArray<uint8> Old = Codec.EncodePlayer(MakePlayer(Key, 100));
	const TArray<uint8> New = Codec.EncodePlayer(MakePlayer(Key, 200));
	FString Error;
	TArray<uint8> Read;

	ExpectResult(*this, TEXT("First write"), Env.Store->Write(FDAPersistenceCore::PlayerCategory, Key, Old, Error), EDASaveLoadResult::Success);
	TestFalse(TEXT("No temp file left"), Env.Fs->FileExists(Env.PlayerPath(Key, EDASaveCopy::Temp)));

	// A torn write: half the bytes reach the temp file, then the write fails. The committed file is untouched.
	Env.Fs->FailWritesContaining = TEXT(".tmp");
	ExpectResult(*this, TEXT("Torn write fails"), Env.Store->Write(FDAPersistenceCore::PlayerCategory, Key, New, Error), EDASaveLoadResult::IoError);
	Env.Store->Read(FDAPersistenceCore::PlayerCategory, Key, EDASaveCopy::Primary, Read, Error);
	TestTrue(TEXT("Old record intact after a torn write"), Read == Old);
	Env.Fs->FailWritesContaining.Reset();

	// The bytes on disk differ from what was written: caught by the read-back, nothing replaced.
	const int32 ReplacesBefore = Env.Fs->ReplaceCalls;
	Env.Fs->bCorruptNextWrite = true;
	ExpectResult(*this, TEXT("Bad read-back fails"), Env.Store->Write(FDAPersistenceCore::PlayerCategory, Key, New, Error), EDASaveLoadResult::IoError);
	TestEqual(TEXT("Never moved into place"), Env.Fs->ReplaceCalls, ReplacesBefore);
	Env.Store->Read(FDAPersistenceCore::PlayerCategory, Key, EDASaveCopy::Primary, Read, Error);
	TestTrue(TEXT("Old record intact after a bad read-back"), Read == Old);

	// Crash between the temp write and the move: the committed file is the old one, the temp holds the new one.
	Env.Fs->bFailReplace = true;
	ExpectResult(*this, TEXT("Failed move"), Env.Store->Write(FDAPersistenceCore::PlayerCategory, Key, New, Error), EDASaveLoadResult::IoError);
	Env.Store->Read(FDAPersistenceCore::PlayerCategory, Key, EDASaveCopy::Primary, Read, Error);
	TestTrue(TEXT("Old record still committed"), Read == Old);
	Env.Store->Read(FDAPersistenceCore::PlayerCategory, Key, EDASaveCopy::Temp, Read, Error);
	TestTrue(TEXT("New record waiting in the temp file"), Read == New);
	Env.Fs->bFailReplace = false;

	ExpectResult(*this, TEXT("Write succeeds"), Env.Store->Write(FDAPersistenceCore::PlayerCategory, Key, New, Error), EDASaveLoadResult::Success);
	Env.Store->Read(FDAPersistenceCore::PlayerCategory, Key, EDASaveCopy::Primary, Read, Error);
	TestTrue(TEXT("New record committed"), Read == New);
	Env.Store->Read(FDAPersistenceCore::PlayerCategory, Key, EDASaveCopy::Backup, Read, Error);
	TestTrue(TEXT("Previous record kept as backup"), Read == Old);

	TArray<FString> Keys;
	TestTrue(TEXT("List keys"), Env.Store->ListKeys(FDAPersistenceCore::PlayerCategory, Keys));
	TestTrue(TEXT("One key, decoded"), Keys.Num() == 1 && Keys[0] == Key);
	ExpectResult(*this, TEXT("Missing record"), Env.Store->Read(FDAPersistenceCore::PlayerCategory, TEXT("steam_2"), EDASaveCopy::Primary, Read, Error), EDASaveLoadResult::NotFound);
	ExpectResult(*this, TEXT("Bad category"), Env.Store->Write(TEXT("../x"), Key, New, Error), EDASaveLoadResult::BadData);
	return true;
}

// ---- Markets ----

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPersistenceMarketRoundTripTest, "DA.Gameplay.Persistence.Market.ConservedAfterReload", PersistenceTestFlags)
bool FDAPersistenceMarketRoundTripTest::RunTest(const FString& Parameters)
{
	FBusyMarket Busy;
	FString Error;
	TestTrue(*FString::Printf(TEXT("Live market is consistent (%s)"), *Error), Busy.Market.CheckInvariants(&Error));

	FDAMarketSaveRecord Saved;
	int32 SkippedOrders = 0;
	int32 SkippedClaims = 0;
	TestTrue(TEXT("Export"), Busy.Market.ExportSaveRecord(Saved, &SkippedOrders, &SkippedClaims, &Error));
	TestEqual(TEXT("The session player's resting order is left out"), SkippedOrders, 1);
	TestEqual(TEXT("The session player's claim is left out"), SkippedClaims, 1);
	TestFalse(TEXT("No session-owned order saved"), Saved.Orders.ContainsByPredicate([](const FDAMarketOrder& Order) { return Order.Owner.IsSessionFallback(); }));
	TestFalse(TEXT("No session-owned claim saved"), Saved.Claims.ContainsByPredicate([](const FDAMarketClaimsEntry& Entry) { return Entry.Trader.IsSessionFallback(); }));

	// Through the full file format, the way a restart reads it.
	FDASaveCodec Codec;
	FDAWorldSaveRecord World;
	World.Markets.Add(Saved);
	FDAWorldSaveRecord LoadedWorld;
	ExpectResult(*this, TEXT("World decodes"), Codec.DecodeWorld(Codec.EncodeWorld(World), LoadedWorld, Error), EDASaveLoadResult::Success);
	const FDAMarketSaveRecord* LoadedRecord = LoadedWorld.FindMarket(TestRegion);
	if (!TestNotNull(TEXT("Market in the world"), LoadedRecord))
	{
		return false;
	}
	TestTrue(TEXT("Orders survive the file format"), SameOrders(Saved.Orders, LoadedRecord->Orders));

	FDARegionalMarket Reloaded;
	TestTrue(*FString::Printf(TEXT("Import (%s)"), *Error), FDARegionalMarket::ImportSaveRecord(*LoadedRecord, TestTuning(), Reloaded, &Error));
	TestTrue(*FString::Printf(TEXT("Reloaded market is consistent (%s)"), *Error), Reloaded.CheckInvariants(&Error));

	// Conservation: every coin and item held for saved traders is still held, exactly.
	const int64 SessionEscrowItems = 10; // the Guest's resting sell, intentionally not saved
	TestEqual(TEXT("Escrowed coin"), Reloaded.GetEscrowedCoins(), Busy.Market.GetEscrowedCoins());
	TestEqual(TEXT("Escrowed grain"), Reloaded.GetEscrowedItems(ItemGrain), Busy.Market.GetEscrowedItems(ItemGrain));
	TestEqual(TEXT("Escrowed swords"), Reloaded.GetEscrowedItems(ItemSword), Busy.Market.GetEscrowedItems(ItemSword));
	TestEqual(TEXT("Escrowed ore (minus the unsaved guest order)"), Reloaded.GetEscrowedItems(ItemOre), Busy.Market.GetEscrowedItems(ItemOre) - SessionEscrowItems);
	for (const FTrader* Trader : { &Busy.Farmer, &Busy.Smith, &Busy.Alice })
	{
		const FDAMarketClaims* Before = Busy.Market.FindClaims(Trader->Id);
		const FDAMarketClaims* After = Reloaded.FindClaims(Trader->Id);
		const int64 CoinsBefore = Before ? Before->Coins : 0;
		const int64 CoinsAfter = After ? After->Coins : 0;
		TestEqual(*FString::Printf(TEXT("Claim coin of %s"), *Trader->Id.ToString()), CoinsAfter, CoinsBefore);
		for (const FName ItemId : { ItemGrain, ItemOre, ItemSword })
		{
			TestEqual(*FString::Printf(TEXT("Claim %s of %s"), *ItemId.ToString(), *Trader->Id.ToString()), After ? After->CountItem(ItemId) : 0, Before ? Before->CountItem(ItemId) : 0);
		}
		TestEqual(*FString::Printf(TEXT("Open orders of %s"), *Trader->Id.ToString()), Reloaded.NumOrdersOf(Trader->Id), Busy.Market.NumOrdersOf(Trader->Id));
	}
	TestEqual(TEXT("Listing fees"), Reloaded.GetListingFeesCollected(), Busy.Market.GetListingFeesCollected());
	TestEqual(TEXT("Sales tax"), Reloaded.GetSalesTaxCollected(), Busy.Market.GetSalesTaxCollected());
	TestEqual(TEXT("Last trade price"), Reloaded.GetItemSummary(ItemGrain, 1).LastTradePrice, Busy.Market.GetItemSummary(ItemGrain, 1).LastTradePrice);
	TestTrue(TEXT("Ledger matches the reloaded market"), FDAMarketConservation::VerifyMarketAgainstRecord(Reloaded, *LoadedRecord, &Error));

	// The reloaded book trades exactly like the original: same priority, same new order IDs.
	FTrader Buyer(Busy.Catalog, FDATraderId::Player(TEXT("steam_2")), 100000);
	FTrader BuyerCopy(Busy.Catalog, FDATraderId::Player(TEXT("steam_2")), 100000);
	const FDAMarketPlaceResult Original = Buyer.Place(Busy.Market, ItemGrain, EDAMarketSide::Buy, 15, 100);
	const FDAMarketPlaceResult AfterReload = BuyerCopy.Place(Reloaded, ItemGrain, EDAMarketSide::Buy, 15, 100);
	TestEqual(TEXT("Same fill"), AfterReload.FilledQuantity, Original.FilledQuantity);
	TestEqual(TEXT("Same resting quantity"), AfterReload.RestingQuantity, Original.RestingQuantity);
	TestEqual(TEXT("Same new order ID"), AfterReload.OrderId, Original.OrderId);
	TestEqual(TEXT("Same coin spent"), BuyerCopy.Purse.GetCoins(), Buyer.Purse.GetCoins());
	TestTrue(TEXT("Reloaded market still consistent"), Reloaded.CheckInvariants(&Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPersistenceMarketTamperTest, "DA.Gameplay.Persistence.Market.RefusesBadData", PersistenceTestFlags)
bool FDAPersistenceMarketTamperTest::RunTest(const FString& Parameters)
{
	FBusyMarket Busy;
	FDAMarketSaveRecord Good;
	FString Error;
	Busy.Market.ExportSaveRecord(Good, nullptr, nullptr, &Error);
	TestTrue(TEXT("Saved record balances"), FDAMarketConservation::VerifyRecord(Good, &Error));

	auto ExpectRefused = [this, &Good](const TCHAR* What, TFunctionRef<void(FDAMarketSaveRecord&)> Change)
	{
		FDAMarketSaveRecord Bad = Good;
		Change(Bad);
		FDARegionalMarket Out;
		FString Reason;
		const bool bImported = FDARegionalMarket::ImportSaveRecord(Bad, TestTuning(), Out, &Reason);
		TestFalse(*FString::Printf(TEXT("%s is refused"), What), bImported);
		TestFalse(*FString::Printf(TEXT("%s gives a reason"), What), Reason.IsEmpty());
		TestEqual(*FString::Printf(TEXT("%s leaves the output empty"), What), Out.NumOpenOrders(), 0);
	};

	ExpectRefused(TEXT("More items in escrow than the ledger"), [](FDAMarketSaveRecord& R)
	{
		for (FDAMarketOrder& Order : R.Orders) { if (Order.Side == EDAMarketSide::Sell) { ++Order.Remaining; ++Order.Quantity; break; } }
	});
	ExpectRefused(TEXT("Higher buy price than the ledger"), [](FDAMarketSaveRecord& R)
	{
		for (FDAMarketOrder& Order : R.Orders) { if (Order.Side == EDAMarketSide::Buy) { ++Order.UnitPrice; break; } }
	});
	ExpectRefused(TEXT("Extra claim coin"), [](FDAMarketSaveRecord& R) { R.Claims[0].Claims.Coins += 1; });
	ExpectRefused(TEXT("A dropped order"), [](FDAMarketSaveRecord& R) { R.Orders.Pop(); });
	ExpectRefused(TEXT("Ledger edited to match nothing"), [](FDAMarketSaveRecord& R) { R.Ledger.EscrowedCoins = 0; });
	ExpectRefused(TEXT("Ledger order count edited"), [](FDAMarketSaveRecord& R) { R.Ledger.OrderCount += 1; });

	// Balanced but structurally wrong: the ledger is recomputed so only the structure check can catch these.
	auto Rebalanced = [](TFunctionRef<void(FDAMarketSaveRecord&)> Change)
	{
		return [Change](FDAMarketSaveRecord& R)
		{
			Change(R);
			FDAMarketConservation::ComputeLedger(R.Orders, R.Claims, R.Ledger);
		};
	};
	ExpectRefused(TEXT("Duplicate order ID"), Rebalanced([](FDAMarketSaveRecord& R) { FDAMarketOrder Copy = R.Orders[0]; Copy.Sequence = R.NextSequence++; R.Orders.Add(Copy); }));
	ExpectRefused(TEXT("Order ID past the counter"), Rebalanced([](FDAMarketSaveRecord& R) { R.NextOrderId = 1; }));
	ExpectRefused(TEXT("Crossed book"), Rebalanced([](FDAMarketSaveRecord& R)
	{
		for (FDAMarketOrder& Order : R.Orders) { if (Order.Side == EDAMarketSide::Buy && Order.ItemId == ItemOre) { Order.UnitPrice = 1000; } }
		FDAMarketOrder Ask;
		Ask.OrderId = R.NextOrderId++;
		Ask.Owner = FDATraderId::Npc(TEXT("Npc_Miner"));
		Ask.ItemId = ItemOre;
		Ask.Side = EDAMarketSide::Sell;
		Ask.UnitPrice = 999;
		Ask.Quantity = Ask.Remaining = 1;
		Ask.Sequence = R.NextSequence++;
		R.Orders.Add(Ask);
	}));
	ExpectRefused(TEXT("Order owned by a session ID"), Rebalanced([](FDAMarketSaveRecord& R) { R.Orders[0].Owner = FDATraderId::SessionFallback(1); }));
	ExpectRefused(TEXT("Remaining above quantity"), Rebalanced([](FDAMarketSaveRecord& R) { R.Orders[0].Remaining = R.Orders[0].Quantity + 1; }));
	ExpectRefused(TEXT("Negative claim"), Rebalanced([](FDAMarketSaveRecord& R) { R.Claims[0].Claims.Coins = -5; }));
	ExpectRefused(TEXT("Same trader's claims twice"), Rebalanced([](FDAMarketSaveRecord& R) { const FDAMarketClaimsEntry Copy = R.Claims[0]; R.Claims.Add(Copy); }));

	// Overflowing totals are refused rather than wrapped.
	FDAMarketSaveRecord Huge = Good;
	for (int32 Index = 0; Index < 20000; ++Index)
	{
		FDAMarketOrder Order;
		Order.OrderId = Huge.NextOrderId++;
		Order.Owner = FDATraderId::Npc(TEXT("Npc_Whale"));
		Order.ItemId = ItemOre;
		Order.Side = EDAMarketSide::Buy;
		Order.UnitPrice = FDARegionalMarket::HardMaxUnitPrice;
		Order.Quantity = Order.Remaining = FDARegionalMarket::HardMaxQuantity;
		Order.Sequence = Huge.NextSequence++;
		Huge.Orders.Add(Order);
	}
	FDAMarketLedger Ledger;
	TestFalse(TEXT("Overflowing escrow total is refused"), FDAMarketConservation::ComputeLedger(Huge.Orders, Huge.Claims, Ledger, &Error));
	return true;
}

// ---- Inventory restore ----

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPersistenceRestoreTest, "DA.Gameplay.Persistence.Rules.RestoreInventory", PersistenceTestFlags)
bool FDAPersistenceRestoreTest::RunTest(const FString& Parameters)
{
	FTestCatalog Catalog;
	MakeCatalog(Catalog);

	TArray<FDAInventorySlot> Saved;
	Saved.Add(FDAInventorySlot(ItemOre, 30));
	Saved.Add(FDAInventorySlot());
	Saved.Add(FDAInventorySlot(ItemRetired, 7)); // definition no longer exists
	Saved.Add(FDAInventorySlot(ItemGrain, 80));

	// Same layout: back in the same slots, unknown item kept by ID.
	FDAInventory Inventory;
	Inventory.Initialize(6, 50.f);
	Inventory.AddItem(Catalog, ItemSword, 1); // starting gear is replaced by the save
	TestTrue(TEXT("Restore"), FDAPersistenceRules::RestoreInventory(Inventory, Saved, Catalog) == EDAInventoryResult::Success);
	TestTrue(TEXT("Slot 0"), Inventory.Slots[0] == FDAInventorySlot(ItemOre, 30));
	TestTrue(TEXT("Slot 1 empty"), Inventory.Slots[1].IsEmpty());
	TestTrue(TEXT("Unknown item kept in place"), Inventory.Slots[2] == FDAInventorySlot(ItemRetired, 7));
	TestTrue(TEXT("Slot 3"), Inventory.Slots[3] == FDAInventorySlot(ItemGrain, 80));
	TestEqual(TEXT("Starting gear replaced"), Inventory.CountItem(ItemSword), 0);
	TestEqual(TEXT("Slot count kept"), Inventory.NumSlots(), 6);
	TestEqual(TEXT("Weight limit kept"), Inventory.MaxWeight, 50.f);

	// Stack size lowered and slot count cut: extra goes through normal stacking, nothing lost.
	Catalog.SetMaxStack(ItemOre, 20);
	FDAInventory Smaller;
	Smaller.Initialize(4, 1.f); // a weight limit far below what is held: restore must not drop anything
	TestTrue(TEXT("Restore into less room, over the weight limit"), FDAPersistenceRules::RestoreInventory(Smaller, Saved, Catalog) == EDAInventoryResult::Success);
	TestEqual(TEXT("All ore kept"), Smaller.CountItem(ItemOre), 30);
	TestEqual(TEXT("All grain kept"), Smaller.CountItem(ItemGrain), 80);
	TestEqual(TEXT("Unknown item kept"), Smaller.CountItem(ItemRetired), 7);
	TestTrue(TEXT("Ore capped at the new stack size"), Smaller.Slots[0] == FDAInventorySlot(ItemOre, 20));

	// Not enough room even with stacking: refused, inventory untouched.
	FDAInventory Tiny;
	Tiny.Initialize(2);
	Tiny.AddItem(Catalog, ItemSword, 1);
	const TArray<FDAInventorySlot> Before = Tiny.Slots;
	TestTrue(TEXT("Refused when it can't all fit"), FDAPersistenceRules::RestoreInventory(Tiny, Saved, Catalog) == EDAInventoryResult::NotEnoughSpace);
	TestTrue(TEXT("Untouched after refusal"), Tiny.Slots == Before);

	// Record checks.
	FString Error;
	FDAPlayerSaveRecord Record = MakePlayer(TEXT("steam_1"), 10);
	TestTrue(TEXT("Valid record"), FDAPersistenceRules::ValidatePlayerRecord(Record, TEXT("steam_1"), &Error));
	TestFalse(TEXT("Someone else's record"), FDAPersistenceRules::ValidatePlayerRecord(Record, TEXT("steam_2"), &Error));
	Record.Coins = FDACoinPurse::MaxCoins + 1;
	TestFalse(TEXT("Coin over the cap"), FDAPersistenceRules::ValidatePlayerRecord(Record, TEXT("steam_1"), &Error));
	return true;
}

// ---- Checkpoints ----

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPersistenceSessionKeyTest, "DA.Gameplay.Persistence.Core.SessionIdsNeverSaved", PersistenceTestFlags)
bool FDAPersistenceSessionKeyTest::RunTest(const FString& Parameters)
{
	FTestEnv Env;
	TUniquePtr<FDAPersistenceCore> Core = Env.MakeCore();
	TestTrue(TEXT("Startup on an empty disk"), Core->Startup().bOk);

	const FString SessionKey = FDATraderId::SessionFallback(4).Key.ToString();
	TestFalse(TEXT("Session key is not persistable"), FDAPersistenceCore::IsPersistablePlayerKey(SessionKey));
	TestFalse(TEXT("Lower-case spelling too"), FDAPersistenceCore::IsPersistablePlayerKey(SessionKey.ToLower()));
	TestFalse(TEXT("Empty key"), FDAPersistenceCore::IsPersistablePlayerKey(TEXT("")));
	TestTrue(TEXT("Online ID is persistable"), FDAPersistenceCore::IsPersistablePlayerKey(TEXT("steam_76561198000000001")));

	TestFalse(TEXT("Staging a session player is refused"), Core->StageLoggedOutPlayer(MakePlayer(SessionKey, 10)));

	FDAPlayerSaveRecord Loaded;
	FString Error;
	ExpectResult(*this, TEXT("Loading a session key is refused"), Core->LoadPlayer(SessionKey, Loaded, Error), EDASaveLoadResult::BadData);

	TArray<FDAPlayerSaveRecord> Online = { MakePlayer(SessionKey, 10), MakePlayer(TEXT("steam_1"), 20) };
	const FDAPersistenceCore::FCheckpointResult Result = Core->WriteCheckpoint({}, Online, {});
	ExpectResult(*this, TEXT("Checkpoint"), Result.Result, EDASaveLoadResult::Success);
	TestEqual(TEXT("Session player refused"), Result.PlayersRefused, 1);
	TestEqual(TEXT("Real player written"), Result.PlayersWritten, 1);
	TestFalse(TEXT("No file for the session key"), Env.Fs->FileExists(Env.PlayerPath(SessionKey)));
	for (const TPair<FString, TArray<uint8>>& File : Env.Fs->Files)
	{
		TestFalse(*FString::Printf(TEXT("%s is not a session file"), *File.Key), File.Key.Contains(FDAFileSaveStore::EncodeKey(SessionKey)));
	}

	FDAWorldSaveRecord World;
	TArray<uint8> Bytes;
	Env.Store->Read(FDAPersistenceCore::WorldCategory, FDAPersistenceCore::CheckpointKey, EDASaveCopy::Primary, Bytes, Error);
	Core->GetCodec().DecodeWorld(Bytes, World, Error);
	TestTrue(TEXT("Checkpoint holds only the real player"), World.Players.Num() == 1 && World.Players[0].PlayerKey == TEXT("steam_1"));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPersistenceCheckpointTest, "DA.Gameplay.Persistence.Core.CheckpointRoundTrip", PersistenceTestFlags)
bool FDAPersistenceCheckpointTest::RunTest(const FString& Parameters)
{
	FTestEnv Env;
	FBusyMarket Busy;
	FDAMarketSaveRecord Market;
	FString Error;
	Busy.Market.ExportSaveRecord(Market, nullptr, nullptr, &Error);

	int64 Revision = 0;
	{
		TUniquePtr<FDAPersistenceCore> Core = Env.MakeCore();
		TestTrue(TEXT("First start"), Core->Startup().bOk);
		TestTrue(TEXT("Stage a logged-out player"), Core->StageLoggedOutPlayer(MakePlayer(TEXT("steam_gone"), 5)));
		FDASaveSection NpcSection;
		NpcSection.Id = TEXT("NpcSimulation");
		NpcSection.Version = 1;
		NpcSection.Data = { 9, 8, 7 };
		const FDAPersistenceCore::FCheckpointResult Result = Core->WriteCheckpoint({ Market }, { MakePlayer(TEXT("steam_here"), 50) }, { NpcSection });
		ExpectResult(*this, TEXT("Checkpoint"), Result.Result, EDASaveLoadResult::Success);
		TestEqual(TEXT("Both players written"), Result.PlayersWritten, 2);
		TestEqual(TEXT("Nothing left staged"), Core->NumStagedPlayers(), 0);
		Revision = Result.Revision;
	}

	// "Restart".
	TUniquePtr<FDAPersistenceCore> Core = Env.MakeCore();
	const FDAPersistenceStartup Startup = Core->Startup();
	TestTrue(*FString::Printf(TEXT("Restart (%s)"), *Startup.Error), Startup.bOk);
	TestTrue(TEXT("Checkpoint found"), Startup.bFoundCheckpoint);
	TestEqual(TEXT("Same revision"), Startup.World.Revision, Revision);
	TestEqual(TEXT("Nothing to repair"), Startup.PlayerFilesRepaired, 0);
	TestTrue(TEXT("World section carried"), Startup.World.Sections.Num() == 1 && Startup.World.Sections[0].Data == TArray<uint8>({ 9, 8, 7 }));
	const FDAMarketSaveRecord* LoadedMarket = Startup.World.FindMarket(TestRegion);
	FDARegionalMarket Reloaded;
	TestTrue(TEXT("Market reloads and passes its checks"), LoadedMarket && FDARegionalMarket::ImportSaveRecord(*LoadedMarket, TestTuning(), Reloaded, &Error));

	FDAPlayerSaveRecord Player;
	ExpectResult(*this, TEXT("Player loads"), Core->LoadPlayer(TEXT("steam_gone"), Player, Error), EDASaveLoadResult::Success);
	TestEqual(TEXT("Player coin"), Player.Coins, int64(5));
	TestEqual(TEXT("Player revision matches the checkpoint"), Player.Revision, Revision);
	ExpectResult(*this, TEXT("Unknown player is new"), Core->LoadPlayer(TEXT("steam_new"), Player, Error), EDASaveLoadResult::NotFound);

	// Revisions keep rising even if the clock goes backwards.
	Env.Clock = 1;
	const FDAPersistenceCore::FCheckpointResult Next = Core->WriteCheckpoint({ *LoadedMarket }, {}, {});
	TestTrue(TEXT("Revision rises"), Next.Revision > Revision);

	// A market that doesn't balance is never written.
	FDAMarketSaveRecord Broken = *LoadedMarket;
	Broken.Ledger.ClaimCoins += 1;
	ExpectResult(*this, TEXT("Unbalanced market refused"), Core->WriteCheckpoint({ Broken }, {}, {}).Result, EDASaveLoadResult::BadData);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPersistenceRecoveryTest, "DA.Gameplay.Persistence.Core.CrashRecovery", PersistenceTestFlags)
bool FDAPersistenceRecoveryTest::RunTest(const FString& Parameters)
{
	FTestEnv Env;
	FString Error;
	{
		TUniquePtr<FDAPersistenceCore> Core = Env.MakeCore();
		Core->Startup();
		Core->WriteCheckpoint({}, { MakePlayer(TEXT("steam_1"), 100) }, {});

		// Crash after the checkpoint commits but before the player file: the player file write tears.
		Env.Fs->FailWritesContaining = FDAPersistenceCore::PlayerCategory;
		Core->StageLoggedOutPlayer(MakePlayer(TEXT("steam_1"), 250));
		const FDAPersistenceCore::FCheckpointResult Result = Core->WriteCheckpoint({}, {}, {});
		ExpectResult(*this, TEXT("Checkpoint itself commits"), Result.Result, EDASaveLoadResult::Success);
		TestEqual(TEXT("Player file failed"), Result.PlayerFileFailures, 1);
		TestTrue(TEXT("Failed player stays staged for the next checkpoint"), Core->HasStagedPlayer(TEXT("steam_1")));
		Env.Fs->FailWritesContaining.Reset();
	}

	TUniquePtr<FDAPersistenceCore> Core = Env.MakeCore();
	const FDAPersistenceStartup Startup = Core->Startup();
	TestTrue(*FString::Printf(TEXT("Restart (%s)"), *Startup.Error), Startup.bOk);
	TestEqual(TEXT("Stale player file repaired from the checkpoint"), Startup.PlayerFilesRepaired, 1);
	FDAPlayerSaveRecord Player;
	Core->LoadPlayer(TEXT("steam_1"), Player, Error);
	TestEqual(TEXT("Player has the checkpoint's coin"), Player.Coins, int64(250));

	// A damaged main checkpoint falls back to the newest valid copy.
	Env.Fs->FlipByte(Env.CheckpointPath(), 30);
	TUniquePtr<FDAPersistenceCore> AfterDamage = Env.MakeCore();
	const FDAPersistenceStartup FromBackup = AfterDamage->Startup();
	TestFalse(TEXT("Damaged main copy is not used"), FromBackup.bOk && FromBackup.CheckpointCopy == EDASaveCopy::Primary);
	TestTrue(*FString::Printf(TEXT("Backup used, but blocked because player files are newer (%s)"), *FromBackup.Error), !FromBackup.bOk && FromBackup.Error.Contains(TEXT("newer than the checkpoint")));

	// Every copy damaged: blocked, and nothing overwritten.
	const TArray<uint8> DamagedBytes = Env.Fs->Bytes(Env.CheckpointPath());
	Env.Fs->Files.Remove(Env.CheckpointPath(EDASaveCopy::Backup));
	TUniquePtr<FDAPersistenceCore> NoCopies = Env.MakeCore();
	const FDAPersistenceStartup Blocked = NoCopies->Startup();
	TestFalse(TEXT("Blocked when no copy is usable"), Blocked.bOk);
	TestTrue(TEXT("Damaged file left as it was"), Env.Fs->Bytes(Env.CheckpointPath()) == DamagedBytes);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPersistenceLostCheckpointTest, "DA.Gameplay.Persistence.Core.RefusesUnsafeStart", PersistenceTestFlags)
bool FDAPersistenceLostCheckpointTest::RunTest(const FString& Parameters)
{
	FString Error;

	// Player files exist but the checkpoint is gone: the markets that matched those bags are lost.
	{
		FTestEnv Env;
		TUniquePtr<FDAPersistenceCore> Core = Env.MakeCore();
		Core->Startup();
		Core->WriteCheckpoint({}, { MakePlayer(TEXT("steam_1"), 100) }, {});
		for (const EDASaveCopy Copy : { EDASaveCopy::Primary, EDASaveCopy::Temp, EDASaveCopy::Backup })
		{
			Env.Fs->Files.Remove(Env.CheckpointPath(Copy));
		}
		const FDAPersistenceStartup Startup = Env.MakeCore()->Startup();
		TestFalse(TEXT("Start refused when the checkpoint is missing"), Startup.bOk);
	}

	// A checkpoint from a newer build: refused, and the file is never overwritten.
	{
		FTestEnv Env;
		FDASaveWriter Body;
		Body.WriteI64(1);
		const TArray<uint8> Newer = FDASaveCodec::Wrap(FDASaveCodec::WorldRecordType, FDASaveCodec::WorldSchemaVersion + 1, Body.GetBuffer());
		Env.Fs->Files.Add(Env.CheckpointPath(), Newer);
		TUniquePtr<FDAPersistenceCore> Core = Env.MakeCore();
		const FDAPersistenceStartup Startup = Core->Startup();
		TestFalse(TEXT("Newer checkpoint refused"), Startup.bOk);
		TestTrue(TEXT("Reason names the version"), Startup.Error.Contains(TEXT("VersionTooNew")));
		TestTrue(TEXT("File untouched"), Env.Fs->Bytes(Env.CheckpointPath()) == Newer);
	}

	// A newer-build player file for someone not in the checkpoint: start is fine, that player is refused.
	{
		FTestEnv Env;
		FDASaveWriter Body;
		FDASaveCodec::WritePlayerBody(Body, MakePlayer(TEXT("steam_7"), 1));
		Env.Fs->Files.Add(Env.PlayerPath(TEXT("steam_7")), FDASaveCodec::Wrap(FDASaveCodec::PlayerRecordType, FDASaveCodec::PlayerSchemaVersion + 1, Body.GetBuffer()));
		TUniquePtr<FDAPersistenceCore> Core = Env.MakeCore();
		TestTrue(TEXT("Start allowed"), Core->Startup().bOk);
		FDAPlayerSaveRecord Player;
		ExpectResult(*this, TEXT("That player is refused"), Core->LoadPlayer(TEXT("steam_7"), Player, Error), EDASaveLoadResult::VersionTooNew);
	}

	// A temp checkpoint newer than the main one (crash between write and move) is used.
	{
		FTestEnv Env;
		TUniquePtr<FDAPersistenceCore> Core = Env.MakeCore();
		Core->Startup();
		Core->WriteCheckpoint({}, {}, {});
		Env.Fs->bFailReplace = true;
		const FDAPersistenceCore::FCheckpointResult Failed = Core->WriteCheckpoint({}, {}, {});
		ExpectResult(*this, TEXT("Move fails"), Failed.Result, EDASaveLoadResult::IoError);
		Env.Fs->bFailReplace = false;
		const FDAPersistenceStartup Startup = Env.MakeCore()->Startup();
		TestTrue(TEXT("Starts"), Startup.bOk);
		TestTrue(TEXT("From the newer temp copy"), Startup.CheckpointCopy == EDASaveCopy::Temp);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPersistenceFailedCheckpointTest, "DA.Gameplay.Persistence.Core.FailedSaveLosesNothing", PersistenceTestFlags)
bool FDAPersistenceFailedCheckpointTest::RunTest(const FString& Parameters)
{
	FTestEnv Env;
	FString Error;
	TUniquePtr<FDAPersistenceCore> Core = Env.MakeCore();
	Core->Startup();
	Core->WriteCheckpoint({}, { MakePlayer(TEXT("steam_1"), 100) }, {});
	const TArray<uint8> Committed = Env.Fs->Bytes(Env.CheckpointPath());

	Core->StageLoggedOutPlayer(MakePlayer(TEXT("steam_1"), 300));
	Env.Fs->FailWritesContaining = FDAPersistenceCore::WorldCategory;
	ExpectResult(*this, TEXT("Checkpoint write fails"), Core->WriteCheckpoint({}, {}, {}).Result, EDASaveLoadResult::IoError);
	TestTrue(TEXT("Previous checkpoint untouched"), Env.Fs->Bytes(Env.CheckpointPath()) == Committed);
	TestTrue(TEXT("Player still staged"), Core->HasStagedPlayer(TEXT("steam_1")));

	// While staged, a relog gets the staged record, not the older file.
	FDAPlayerSaveRecord Player;
	Core->LoadPlayer(TEXT("steam_1"), Player, Error);
	TestEqual(TEXT("Relog sees the latest coin"), Player.Coins, int64(300));

	Env.Fs->FailWritesContaining.Reset();
	ExpectResult(*this, TEXT("Next checkpoint"), Core->WriteCheckpoint({}, {}, {}).Result, EDASaveLoadResult::Success);
	TestFalse(TEXT("Written, so unstaged"), Core->HasStagedPlayer(TEXT("steam_1")));
	TUniquePtr<FDAPersistenceCore> Restarted = Env.MakeCore();
	Restarted->Startup();
	Restarted->LoadPlayer(TEXT("steam_1"), Player, Error);
	TestEqual(TEXT("Saved coin after restart"), Player.Coins, int64(300));
	return true;
}

} // namespace DAPersistenceTests

#endif // WITH_DEV_AUTOMATION_TESTS

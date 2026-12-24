// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// What is put in the town bank must be there after a restart, coin, wear and maker's marks included.
// No world or disk is needed. Run: filter "DA.Gameplay.Bank.Save".

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Bank/DABankPersistence.h"
#include "Bank/DABankVault.h"
#include "Economy/DACoinPurse.h"
#include "Items/DAInventory.h"
#include "Items/DAItemDefinition.h"
#include "Misc/Guid.h"
#include "Persistence/DAPersistenceCore.h"
#include "Persistence/DASaveCodec.h"
#include "Persistence/DASaveStore.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

// The tests sit inside the namespace, not behind a using-directive, so a unity build cannot mix up helper names.
namespace DABankPersistenceTests
{
	constexpr EAutomationTestFlags BankSaveTestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	const FName Ore(TEXT("Item_BankSave_Ore"));
	const FName Sword(TEXT("Item_BankSave_Sword"));
	const FName Retired(TEXT("Item_BankSave_Retired")); // Not in the catalog.
	const FString PlayerKey(TEXT("steam_bank"));

	class FBankSaveCatalog : public FDAItemCatalog
	{
	public:
		FBankSaveCatalog()
		{
			Package.Reset(CreatePackage(*FString::Printf(TEXT("/Temp/DABankSaveTest_%s"), *FGuid::NewGuid().ToString(EGuidFormats::Digits))));
			Package->SetFlags(RF_Transient);
			Add(Ore, 20);
			Add(Sword, 1);
		}

		virtual const UDAItemDefinition* FindItemDefinition(FName ItemId) const override
		{
			const TStrongObjectPtr<UDAItemDefinition>* Found = Items.Find(ItemId);
			return Found ? Found->Get() : nullptr;
		}

		virtual const UDARecipeDefinition* FindRecipeDefinition(FName RecipeId) const override { return nullptr; }

	private:
		void Add(FName ItemId, int32 MaxStack)
		{
			UDAItemDefinition* Def = NewObject<UDAItemDefinition>(Package.Get(), ItemId, RF_Transient);
			Def->MaxStack = MaxStack;
			Def->Weight = 1.f;
			Items.Add(ItemId, TStrongObjectPtr<UDAItemDefinition>(Def));
		}

		TStrongObjectPtr<UPackage> Package;
		TMap<FName, TStrongObjectPtr<UDAItemDefinition>> Items;
	};

	/** Records in memory. It outlives the FDAPersistenceCore using it, as a disk outlives the server. */
	class FMemoryStore : public IDASaveStore
	{
	public:
		virtual EDASaveLoadResult Write(const FString& Category, const FString& Key, TConstArrayView<uint8> Bytes, FString& OutError) override
		{
			Records.FindOrAdd(Category).Add(Key, TArray<uint8>(Bytes.GetData(), Bytes.Num()));
			return EDASaveLoadResult::Success;
		}

		virtual EDASaveLoadResult Read(const FString& Category, const FString& Key, EDASaveCopy Copy, TArray<uint8>& OutBytes, FString& OutError) const override
		{
			const TMap<FString, TArray<uint8>>* InCategory = Records.Find(Category);
			const TArray<uint8>* Found = InCategory && Copy == EDASaveCopy::Primary ? InCategory->Find(Key) : nullptr;
			if (!Found)
			{
				return EDASaveLoadResult::NotFound;
			}
			OutBytes = *Found;
			return EDASaveLoadResult::Success;
		}

		virtual bool ListKeys(const FString& Category, TArray<FString>& OutKeys) const override
		{
			OutKeys.Reset();
			if (const TMap<FString, TArray<uint8>>* InCategory = Records.Find(Category))
			{
				InCategory->GetKeys(OutKeys);
			}
			return true;
		}

		virtual FString Describe() const override { return TEXT("memory"); }

	private:
		TMap<FString, TMap<FString, TArray<uint8>>> Records;
	};

	FDAInventory MakeInventory(int32 NumSlots)
	{
		FDAInventory Inventory;
		Inventory.Initialize(NumSlots);
		return Inventory;
	}

	FDAItemProvenance MakeMark()
	{
		FDAItemProvenance Mark = FDAItemProvenanceRules::MakeCraftStamp(TEXT("Edda"), TEXT("steam_edda"), TEXT("Region_Coldford"), EDACraftQualityTier::Masterwork, 1700000000);
		FDAProvenanceEvent Event;
		Event.Kind = EDAProvenanceEventKind::TakenFromFallen;
		Event.ActorName = TEXT("Wulf");
		Event.SubjectName = TEXT("Bram");
		Event.AtUnixSeconds = 1700000100;
		Mark.History.Add(Event);
		return Mark;
	}

	/** Some ore, a marked and worn sword with a gap before it, and an item the catalog no longer has. */
	FDAInventory MakeVault()
	{
		FDAInventory Vault = MakeInventory(UDABankComponent::DefaultVaultSlots);
		Vault.Slots[0] = FDAInventorySlot(Ore, 7);
		Vault.Slots[3] = FDAInventorySlot(Sword, 1, 12);
		Vault.Slots[3].Provenance = MakeMark();
		Vault.Slots[5] = FDAInventorySlot(Retired, 2, 4);
		return Vault;
	}

	/** One player as the server holds them, and the save of them. */
	struct FBankPlayer
	{
		FDAInventory Bags = MakeInventory(10);
		FDAInventory Vault = MakeInventory(UDABankComponent::DefaultVaultSlots);
		int64 Purse = 0;
		int64 BankCoins = 0;

		FDAPlayerSaveRecord Capture() const
		{
			FDAPlayerSaveRecord Record;
			Record.PlayerKey = PlayerKey;
			Record.Slots = Bags.Slots;
			Record.Coins = Purse;
			if (!DABankPersistence::IsEmpty(Vault, BankCoins))
			{
				FDASaveSection& Section = Record.Sections.AddDefaulted_GetRef();
				Section.Id = DABankPersistence::PlayerSectionId;
				Section.Version = DABankPersistence::SectionVersion;
				DABankPersistence::Write(Vault, BankCoins, Section.Data);
			}
			return Record;
		}

		bool Load(const FDAPlayerSaveRecord& Record, const FDAItemCatalog& Catalog, FString& OutError)
		{
			Bags.Slots = Record.Slots;
			Purse = Record.Coins;
			const FDASaveSection* Section = Record.FindSection(DABankPersistence::PlayerSectionId);
			FDASavedBank Saved;
			return !Section
				|| (DABankPersistence::Read(Section->Version, Section->Data, Saved, OutError) && DABankPersistence::Restore(Saved, Catalog, Vault, BankCoins, OutError));
		}
	};

	/** Saves Player on one server and loads them on the next, which shares nothing with it but the store. */
	bool Restart(FAutomationTestBase& Test, const TSharedRef<FMemoryStore>& Store, const FDAItemCatalog& Catalog, const FBankPlayer& Player, FBankPlayer& OutPlayer)
	{
		{
			FDAPersistenceCore Server(Store);
			Test.TestTrue(TEXT("Server starts"), Server.Startup().bOk);
			Test.TestTrue(TEXT("Player logs out"), Server.StageLoggedOutPlayer(Player.Capture()));
			Test.TestTrue(TEXT("Checkpoint written"), Server.WriteCheckpoint({}, {}, {}).Result == EDASaveLoadResult::Success);
		}
		FDAPersistenceCore Server(Store);
		Test.TestTrue(TEXT("Server starts again"), Server.Startup().bOk);
		FDAPlayerSaveRecord Record;
		FString Error;
		OutPlayer = FBankPlayer();
		const bool bLoaded = Server.LoadPlayer(PlayerKey, Record, Error) == EDASaveLoadResult::Success && OutPlayer.Load(Record, Catalog, Error);
		return Test.TestTrue(*FString::Printf(TEXT("Player loads (%s)"), *Error), bLoaded);
	}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDABankSaveRestartTest, "DA.Gameplay.Bank.Save.DepositRestartWithdraw", BankSaveTestFlags)
bool FDABankSaveRestartTest::RunTest(const FString& Parameters)
{
	const FBankSaveCatalog Catalog;
	const TSharedRef<FMemoryStore> Store = MakeShared<FMemoryStore>();

	FBankPlayer Before;
	FDAInventorySlot MarkedSword(Sword, 1, 12);
	MarkedSword.Provenance = MakeMark();
	Before.Bags.AddItem(Catalog, Ore, 15);
	Before.Bags.AddStack(Catalog, MarkedSword);
	Before.Purse = 200;
	Before.BankCoins = 300;
	TestEqual(TEXT("Deposit ore"), UDABankComponent::TransferItem(Catalog, Before.Bags, Before.Vault, Ore, 10), EDAInventoryResult::Success);
	TestEqual(TEXT("Deposit the sword"), UDABankComponent::TransferItem(Catalog, Before.Bags, Before.Vault, Sword, 1), EDAInventoryResult::Success);

	FBankPlayer After;
	if (!Restart(*this, Store, Catalog, Before, After))
	{
		return false;
	}
	TestTrue(TEXT("The vault is as it was"), After.Vault.Slots == Before.Vault.Slots);
	TestEqual(TEXT("Banked coin"), After.BankCoins, int64(300));
	TestEqual(TEXT("Purse"), After.Purse, int64(200));
	TestEqual(TEXT("Ore in the bags"), After.Bags.CountItem(Ore), 5);
	TestEqual(TEXT("No second sword in the bags"), After.Bags.CountItem(Sword), 0);

	TestEqual(TEXT("Withdraw ore"), UDABankComponent::TransferItem(Catalog, After.Vault, After.Bags, Ore, 10), EDAInventoryResult::Success);
	TestEqual(TEXT("Withdraw the sword"), UDABankComponent::TransferItem(Catalog, After.Vault, After.Bags, Sword, 1), EDAInventoryResult::Success);
	TestEqual(TEXT("All the ore is back"), After.Bags.CountItem(Ore), 15);
	TestTrue(TEXT("The sword has its wear, maker, quality and history"), After.Bags.Slots.Contains(MarkedSword));

	// Emptied, then restarted: nothing left over from the earlier save comes back.
	After.Purse += After.BankCoins;
	After.BankCoins = 0;
	FBankPlayer Last;
	if (!Restart(*this, Store, Catalog, After, Last))
	{
		return false;
	}
	TestTrue(TEXT("The bank stays empty"), DABankPersistence::IsEmpty(Last.Vault, Last.BankCoins));
	TestEqual(TEXT("The coin is in the purse, once"), Last.Purse, int64(500));
	TestEqual(TEXT("The sword is in the bags, once"), Last.Bags.CountItem(Sword), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDABankSaveOlderSaveTest, "DA.Gameplay.Bank.Save.OlderSaveHasEmptyBank", BankSaveTestFlags)
bool FDABankSaveOlderSaveTest::RunTest(const FString& Parameters)
{
	const FBankSaveCatalog Catalog;
	FDAPlayerSaveRecord Older;
	Older.PlayerKey = PlayerKey;
	Older.Coins = 40;

	FBankPlayer Player;
	FString Error;
	TestTrue(TEXT("Loads"), Player.Load(Older, Catalog, Error));
	TestTrue(TEXT("With an empty bank"), DABankPersistence::IsEmpty(Player.Vault, Player.BankCoins));
	TestEqual(TEXT("That still has its slots"), Player.Vault.NumSlots(), UDABankComponent::DefaultVaultSlots);
	TestTrue(TEXT("An empty bank adds no section"), Player.Capture().Sections.IsEmpty());

	Player.BankCoins = 1;
	TestEqual(TEXT("Coin alone does"), Player.Capture().Sections.Num(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDABankSaveRestoreTest, "DA.Gameplay.Bank.Save.RestoreLosesNothing", BankSaveTestFlags)
bool FDABankSaveRestoreTest::RunTest(const FString& Parameters)
{
	const FBankSaveCatalog Catalog;
	const FDAInventory Vault = MakeVault();
	TArray<uint8> Data;
	DABankPersistence::Write(Vault, 90, Data);
	FDASavedBank Saved;
	FString Error;
	if (!TestTrue(TEXT("Reads"), DABankPersistence::Read(DABankPersistence::SectionVersion, Data, Saved, Error)))
	{
		return false;
	}

	FDAInventory Restored = MakeInventory(UDABankComponent::DefaultVaultSlots);
	int64 Coins = 0;
	TestTrue(TEXT("Restores"), DABankPersistence::Restore(Saved, Catalog, Restored, Coins, Error));
	TestTrue(TEXT("Every slot, the unknown item included"), Restored.Slots == Vault.Slots);
	TestEqual(TEXT("Coin"), Coins, int64(90));

	// A smaller vault still takes everything while there is room.
	FDAInventory Small = MakeInventory(3);
	TestTrue(TEXT("Restores into three slots"), DABankPersistence::Restore(Saved, Catalog, Small, Coins, Error));
	TestEqual(TEXT("Ore"), Small.CountItem(Ore), 7);
	TestTrue(TEXT("The sword with its mark"), Small.Slots.Contains(Vault.Slots[3]));
	TestTrue(TEXT("The unknown item"), Small.Slots.Contains(Vault.Slots[5]));

	// Without room: refused, and nothing changes.
	FDAInventory TooSmall = MakeInventory(2);
	Coins = 5;
	Error.Reset();
	TestFalse(TEXT("Refused rather than lost"), DABankPersistence::Restore(Saved, Catalog, TooSmall, Coins, Error));
	TestFalse(TEXT("With a reason"), Error.IsEmpty());
	TestTrue(TEXT("Nothing changed"), DABankPersistence::IsEmpty(TooSmall, 0) && Coins == 5);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDABankSaveBadDataTest, "DA.Gameplay.Bank.Save.RefusesBadData", BankSaveTestFlags)
bool FDABankSaveBadDataTest::RunTest(const FString& Parameters)
{
	const FDAInventory Good = MakeVault();
	TArray<uint8> Data;
	DABankPersistence::Write(Good, 90, Data);

	FDASavedBank Out;
	Out.Coins = 77;
	FString Error;
	auto Refused = [&](uint32 Version, const TArray<uint8>& Bytes)
	{
		return !DABankPersistence::Read(Version, Bytes, Out, Error) && Out.Slots.IsEmpty() && Out.Coins == 77;
	};

	TestTrue(TEXT("Version 0"), Refused(0, Data));
	TestTrue(TEXT("Newer version"), Refused(DABankPersistence::SectionVersion + 1, Data));
	bool bAllCutsRefused = true;
	for (int32 Length = 0; Length < Data.Num(); ++Length)
	{
		bAllCutsRefused &= Refused(DABankPersistence::SectionVersion, TArray<uint8>(Data.GetData(), Length));
	}
	TestTrue(TEXT("Cut short anywhere"), bAllCutsRefused);
	TArray<uint8> Longer = Data;
	Longer.Add(0);
	TestTrue(TEXT("Trailing bytes"), Refused(DABankPersistence::SectionVersion, Longer));

	auto RefusedAfter = [&](int64 Coins, TFunctionRef<void(FDAInventory&)> Damage)
	{
		FDAInventory Bad = Good;
		Damage(Bad);
		TArray<uint8> Bytes;
		DABankPersistence::Write(Bad, Coins, Bytes);
		return Refused(DABankPersistence::SectionVersion, Bytes);
	};
	TestTrue(TEXT("Negative coin"), RefusedAfter(-1, [](FDAInventory&) {}));
	TestTrue(TEXT("More coin than a purse holds"), RefusedAfter(FDACoinPurse::MaxCoins + 1, [](FDAInventory&) {}));
	TestTrue(TEXT("Negative wear"), RefusedAfter(90, [](FDAInventory& Bad) { Bad.Slots[0].Wear = -1; }));
	TestTrue(TEXT("Absurd count"), RefusedAfter(90, [](FDAInventory& Bad) { Bad.Slots[0].Count = FDAInventory::MaxRequestCount + 1; }));
	TestTrue(TEXT("One mark on two swords"), RefusedAfter(90, [](FDAInventory& Bad) { Bad.Slots[3].Count = 2; }));
	TestTrue(TEXT("Slot out of range"), RefusedAfter(90, [](FDAInventory& Bad)
	{
		Bad.Slots.SetNum(FDAInventory::MaxSlotCount + 1);
		Bad.Slots.Last() = FDAInventorySlot(Ore, 1);
	}));

	FDASaveWriter Twice;
	Twice.WriteI64(0);
	Twice.WriteU32(2);
	for (int32 Entry = 0; Entry < 2; ++Entry)
	{
		Twice.WriteI32(4);
		Twice.WriteName(Ore);
		Twice.WriteI32(1);
		Twice.WriteI32(0);
		Twice.WriteBool(false);
	}
	TestTrue(TEXT("Same slot twice"), Refused(DABankPersistence::SectionVersion, Twice.GetBuffer()));

	TestTrue(TEXT("The undamaged one reads"), DABankPersistence::Read(DABankPersistence::SectionVersion, Data, Out, Error));
	return true;
}
}

#endif // WITH_DEV_AUTOMATION_TESTS

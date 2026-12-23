// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Quest saving (the codec, and boards through a real checkpoint on disk) and what happens when a giver dies.
// The world tests run a throwaway game world with their own save folder, never the server's.
// Run: Automation RunTests DA.Quests

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DANpcArchetypePresets.h"
#include "DANpcSimulationSubsystem.h"
#include "DAPlayerState.h"
#include "DAQuestComponent.h"
#include "DAQuestPersistence.h"
#include "DAQuestSubsystem.h"
#include "Economy/DAWalletComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "HAL/FileManager.h"
#include "Items/DAInventory.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "Persistence/DAPersistenceSubsystem.h"
#include "Persistence/DASaveCodec.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UnrealType.h"

namespace DAQuestPersistenceTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
	const FName Vale(TEXT("Vale"));

	FDAQuest MakeHunt(int64 Id, FName Region)
	{
		FDAQuest Q;
		Q.QuestId = Id;
		Q.Kind = EDAQuestKind::Hunt;
		Q.Reason = EDAQuestReason::Grievance;
		Q.Giver = FDANpcId(Id + 100);
		Q.Region = Region;
		Q.TargetEnemyIds = {TEXT("Enemy_Wolf"), TEXT("Enemy_Bandit")};
		Q.KillsRequired = 4;
		Q.RewardCoins = 75;
		Q.SourceFactId = 9;
		Q.Priority = 1.25f;
		Q.CreatedSimTime = 1234.5;
		Q.ExpiresSimTime = 99999.125;
		return Q;
	}

	FDAQuest MakeDelivery(int64 Id, FName Region)
	{
		FDAQuest Q;
		Q.QuestId = Id;
		Q.Kind = EDAQuestKind::Deliver;
		Q.Reason = EDAQuestReason::Work;
		Q.Giver = FDANpcId(Id + 100);
		Q.Region = Region;
		Q.ItemId = TEXT("Item_IronOre");
		Q.ItemCount = 4;
		Q.RewardCoins = 30;
		Q.ExpiresSimTime = 500.0;
		return Q;
	}

	/** Every field, so a field added to the struct but not to the save shows up here. */
	bool Same(const FDAQuest& A, const FDAQuest& B)
	{
		return FDAQuest::StaticStruct()->CompareScriptStruct(&A, &B, PPF_None);
	}

	bool Same(const TArray<FDAQuest>& A, const TArray<FDAQuest>& B)
	{
		if (A.Num() != B.Num())
		{
			return false;
		}
		for (int32 i = 0; i < A.Num(); ++i)
		{
			if (!Same(A[i], B[i]))
			{
				return false;
			}
		}
		return true;
	}

	/** Points server saving at a private folder while alive, then puts the settings back and deletes the folder. */
	class FSaveSandbox
	{
	public:
		FSaveSandbox()
		{
			// The settings class is private to DAGameplay, so it is reached by name.
			UClass* Class = FindObject<UClass>(nullptr, TEXT("/Script/DAGameplay.DAPersistenceSettings"));
			Settings = Class ? Class->GetDefaultObject() : nullptr;
			Folder = Class ? FindFProperty<FStrProperty>(Class, TEXT("SaveFolderName")) : nullptr;
			Enabled = Class ? FindFProperty<FBoolProperty>(Class, TEXT("bPersistenceEnabled")) : nullptr;
			if (IsValid())
			{
				OldFolder = Folder->GetPropertyValue_InContainer(Settings);
				bOldEnabled = Enabled->GetPropertyValue_InContainer(Settings);
				Name = TEXT("Automation/DAQuests_") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
				Folder->SetPropertyValue_InContainer(Settings, Name);
				Enabled->SetPropertyValue_InContainer(Settings, true);
			}
		}
		~FSaveSandbox()
		{
			if (IsValid())
			{
				Folder->SetPropertyValue_InContainer(Settings, OldFolder);
				Enabled->SetPropertyValue_InContainer(Settings, bOldEnabled);
				IFileManager::Get().DeleteDirectory(*(FPaths::ProjectSavedDir() / Name), false, true);
			}
		}
		bool IsValid() const { return Settings && Folder && Enabled; }

	private:
		UObject* Settings = nullptr;
		FStrProperty* Folder = nullptr;
		FBoolProperty* Enabled = nullptr;
		FString OldFolder;
		FString Name;
		bool bOldEnabled = true;
	};

	/** A standalone game world that has begun play, with a game state but no game mode. */
	class FTestWorld
	{
	public:
		FTestWorld()
		{
			GameInstance.Reset(NewObject<UGameInstance>(GEngine));
			GameInstance->InitializeStandalone();
			World = GameInstance->GetWorld();
			World->InitializeActorsForPlay(FURL());
			World->SetGameState(World->SpawnActor<AGameStateBase>());
			World->BeginPlay();
			Sim = World->GetSubsystem<UDANpcSimulationSubsystem>();
			Quests = World->GetSubsystem<UDAQuestSubsystem>();
		}
		~FTestWorld()
		{
			GameInstance->Shutdown();
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
		}

		/** A smith with coin and no ore: always posts a work order. */
		FDANpcId AddSmith()
		{
			FDANpcSpawnParams Params;
			Params.ArchetypeId = DANpcArchetypePresets::MakeId(TEXT("Faction_EmberCrown"), TEXT("Smith"));
			Params.HomeRegion = Vale;
			const FDANpcId Id = Sim->AddNpc(Params);
			// Preset smiths start with ore; these tests need one that has run out.
			if (FDAInventory* Inventory = Sim->GetMutableNpcInventory(Id))
			{
				const FName Ore(TEXT("Item_IronOre"));
				Inventory->RemoveItem(Ore, Inventory->CountItem(Ore));
			}
			return Id;
		}

		ADAPlayerState* AddPlayer()
		{
			ADAPlayerState* Player = World->SpawnActor<ADAPlayerState>();
			World->GetGameState()->AddPlayerState(Player);
			if (!Player->FindComponentByClass<UDAQuestComponent>())
			{
				NewObject<UDAQuestComponent>(Player, TEXT("QuestComponent"))->RegisterComponent();
			}
			return Player;
		}

		TArray<FDAQuest> Board() const { return Quests->GetBoards().FindRef(Vale); }
		int64 CoinsOf(FDANpcId Npc) const { return Sim->GetSimulation().FindNpc(Npc)->Coins; }
		bool IsReady() const { return World && Sim && Quests && Sim->IsSimulationRunning(); }

		TStrongObjectPtr<UGameInstance> GameInstance;
		UWorld* World = nullptr;
		UDANpcSimulationSubsystem* Sim = nullptr;
		UDAQuestSubsystem* Quests = nullptr;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAQuestSaveWorldTest, "DA.Quests.Saving.BoardsRoundTrip", DAQuestPersistenceTests::Flags)
bool FDAQuestSaveWorldTest::RunTest(const FString& Parameters)
{
	using namespace DAQuestPersistenceTests;
	DAQuestPersistence::FWorldState State;
	State.NextQuestId = 8;
	// IDs interleave between regions, as they do once boards have been refilled. One board is empty, one name is short.
	State.Boards.Add(Vale, {MakeHunt(1, Vale), MakeDelivery(4, Vale), MakeHunt(7, Vale)});
	State.Boards.Add(TEXT("Dale"), {MakeDelivery(2, TEXT("Dale")), MakeHunt(5, TEXT("Dale"))});
	State.Boards.Add(TEXT("Ash"), {});

	TArray<uint8> Data;
	DAQuestPersistence::WriteWorld(State, Data);
	DAQuestPersistence::FWorldState Loaded;
	FString Error;
	if (!TestTrue(TEXT("Reads back"), DAQuestPersistence::ReadWorld(DAQuestPersistence::SectionVersion, Data, Loaded, Error)))
	{
		AddError(Error);
		return false;
	}
	TestEqual(TEXT("Next ID"), Loaded.NextQuestId, State.NextQuestId);
	TestEqual(TEXT("Every board"), Loaded.Boards.Num(), 3);
	for (const TPair<FName, TArray<FDAQuest>>& Pair : State.Boards)
	{
		TestTrue(FString::Printf(TEXT("Board %s is identical"), *Pair.Key.ToString()), Same(Pair.Value, Loaded.Boards.FindRef(Pair.Key)));
	}

	DAQuestPersistence::FWorldState Reordered;
	Reordered.NextQuestId = State.NextQuestId;
	for (const TCHAR* Region : {TEXT("Ash"), TEXT("Dale"), TEXT("Vale")})
	{
		Reordered.Boards.Add(Region, State.Boards[Region]);
	}
	TArray<uint8> Again;
	DAQuestPersistence::WriteWorld(Reordered, Again);
	TestTrue(TEXT("Same boards added in another order, same bytes"), Data == Again);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAQuestSavePlayerTest, "DA.Quests.Saving.PlayerLogRoundTrip", DAQuestPersistenceTests::Flags)
bool FDAQuestSavePlayerTest::RunTest(const FString& Parameters)
{
	using namespace DAQuestPersistenceTests;
	DAQuestPersistence::FPlayerState State;
	// Taken newest first, so not in ID order.
	State.Quests = {MakeHunt(9, Vale), MakeDelivery(3, Vale)};
	State.Quests[0].Status = EDAQuestStatus::ReadyToTurnIn;
	State.Quests[0].Progress = 4;
	State.Quests[1].Status = EDAQuestStatus::Active;

	TArray<uint8> Data;
	DAQuestPersistence::WritePlayer(State, Data);
	DAQuestPersistence::FPlayerState Loaded;
	FString Error;
	if (!TestTrue(TEXT("Reads back"), DAQuestPersistence::ReadPlayer(DAQuestPersistence::SectionVersion, Data, Loaded, Error)))
	{
		AddError(Error);
		return false;
	}
	TestTrue(TEXT("Same quests, same order"), Same(State.Quests, Loaded.Quests));

	DAQuestPersistence::WritePlayer(DAQuestPersistence::FPlayerState(), Data);
	TestTrue(TEXT("An empty log is fine"), DAQuestPersistence::ReadPlayer(DAQuestPersistence::SectionVersion, Data, Loaded, Error) && Loaded.Quests.IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAQuestSaveDamageTest, "DA.Quests.Saving.RefusesDamagedData", DAQuestPersistenceTests::Flags)
bool FDAQuestSaveDamageTest::RunTest(const FString& Parameters)
{
	using namespace DAQuestPersistenceTests;
	DAQuestPersistence::FWorldState State;
	State.NextQuestId = 3;
	State.Boards.Add(Vale, {MakeHunt(1, Vale), MakeDelivery(2, Vale)});
	TArray<uint8> Good;
	DAQuestPersistence::WriteWorld(State, Good);

	DAQuestPersistence::FWorldState Out;
	Out.NextQuestId = 77;
	FString Error;
	auto Refused = [&Out, &Error](const TArray<uint8>& Data, uint32 Version = DAQuestPersistence::SectionVersion)
	{
		Error.Reset();
		return !DAQuestPersistence::ReadWorld(Version, Data, Out, Error) && !Error.IsEmpty() && Out.NextQuestId == 77 && Out.Boards.IsEmpty();
	};

	TestTrue(TEXT("Another version"), Refused(Good, DAQuestPersistence::SectionVersion + 1));
	bool bAllRefused = true;
	for (int32 Length = 0; Length < Good.Num(); ++Length)
	{
		bAllRefused &= Refused(TArray<uint8>(Good.GetData(), Length));
	}
	TestTrue(TEXT("Cut short anywhere"), bAllRefused);
	TArray<uint8> Longer = Good;
	Longer.Add(0);
	TestTrue(TEXT("Bytes left over"), Refused(Longer));

	auto RefusedState = [&Refused](TFunctionRef<void(DAQuestPersistence::FWorldState&)> Change, const DAQuestPersistence::FWorldState& From)
	{
		DAQuestPersistence::FWorldState Bad = From;
		Change(Bad);
		TArray<uint8> Data;
		DAQuestPersistence::WriteWorld(Bad, Data);
		return Refused(Data);
	};
	TestTrue(TEXT("Repeated ID"), RefusedState([](DAQuestPersistence::FWorldState& S) { S.Boards[Vale][1].QuestId = 1; }, State));
	TestTrue(TEXT("ID not below the next one"), RefusedState([](DAQuestPersistence::FWorldState& S) { S.NextQuestId = 2; }, State));
	TestTrue(TEXT("Taken quest on a board"), RefusedState([](DAQuestPersistence::FWorldState& S) { S.Boards[Vale][0].Status = EDAQuestStatus::Active; }, State));
	TestTrue(TEXT("Negative reward"), RefusedState([](DAQuestPersistence::FWorldState& S) { S.Boards[Vale][0].RewardCoins = -1; }, State));
	TestTrue(TEXT("More kills than asked"), RefusedState([](DAQuestPersistence::FWorldState& S) { S.Boards[Vale][0].Progress = 5; }, State));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAQuestSaveEscortTest, "DA.Quests.Saving.EscortsAndVersionOne", DAQuestPersistenceTests::Flags)
bool FDAQuestSaveEscortTest::RunTest(const FString& Parameters)
{
	using namespace DAQuestPersistenceTests;
	FDAQuest Escort;
	Escort.QuestId = 1;
	Escort.Kind = EDAQuestKind::Escort;
	Escort.Reason = EDAQuestReason::Kin;
	Escort.Status = EDAQuestStatus::Active; // A player's log only holds taken quests.
	Escort.Giver = FDANpcId(101);
	Escort.Region = Vale;
	Escort.DestinationRegion = TEXT("Fell");
	Escort.DestinationLocation = FVector(1.5, -2.5, 3.0);
	Escort.DestinationNpc = FDANpcId(7);
	Escort.RewardCoins = 40;
	Escort.ExpiresSimTime = 500.0;

	DAQuestPersistence::FPlayerState State;
	State.Quests = {Escort};
	TArray<uint8> Data;
	DAQuestPersistence::WritePlayer(State, Data);
	DAQuestPersistence::FPlayerState Loaded;
	FString Error;
	TestTrue(TEXT("An escort reads back"), DAQuestPersistence::ReadPlayer(DAQuestPersistence::SectionVersion, Data, Loaded, Error) && Same(State.Quests, Loaded.Quests));

	State.Quests[0].DestinationNpc = FDANpcId();
	DAQuestPersistence::WritePlayer(State, Data);
	TestFalse(TEXT("An escort to nobody is refused"), DAQuestPersistence::ReadPlayer(DAQuestPersistence::SectionVersion, Data, Loaded, Error));

	// Version 1 is version 2 without the escort fields at the end of each quest: a name, three doubles and an NPC ID.
	State.Quests = {MakeHunt(2, Vale)};
	State.Quests[0].Status = EDAQuestStatus::Active;
	DAQuestPersistence::WritePlayer(State, Data);
	FDASaveWriter NoName;
	NoName.WriteName(NAME_None);
	Data.SetNum(Data.Num() - NoName.GetBuffer().Num() - 32);
	TestTrue(TEXT("A version 1 log still loads"), DAQuestPersistence::ReadPlayer(1, Data, Loaded, Error) && Same(State.Quests, Loaded.Quests));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAQuestSaveRestartTest, "DA.Quests.Saving.BoardsSurviveRestart", DAQuestPersistenceTests::Flags)
bool FDAQuestSaveRestartTest::RunTest(const FString& Parameters)
{
	using namespace DAQuestPersistenceTests;
	FSaveSandbox Sandbox;
	if (!TestTrue(TEXT("Saving can be pointed at a test folder"), Sandbox.IsValid()))
	{
		return false;
	}
	TArray<FDAQuest> Before;
	{
		FTestWorld First;
		if (!TestTrue(TEXT("First world runs"), First.IsReady()))
		{
			return false;
		}
		First.AddSmith();
		First.Quests->Refresh();
		Before = First.Board();
		TestEqual(TEXT("The smith's order is on the board"), Before.Num(), 1);
		UDAPersistenceSubsystem* Saving = UDAPersistenceSubsystem::GetServer(First.World);
		TestTrue(TEXT("Saved"), Saving && Saving->SaveNow(TEXT("test")));
	}
	FTestWorld Second;
	if (!TestTrue(TEXT("Second world runs"), Second.IsReady()))
	{
		return false;
	}
	TestTrue(TEXT("The same offer is back"), Before.Num() == 1 && Same(Before, Second.Board()));
	Second.AddSmith();
	Second.Quests->Refresh();
	const TArray<FDAQuest> After = Second.Board();
	TestTrue(TEXT("New offers never reuse a saved ID"), Before.Num() == 1 && After.Num() == 2 && After[1].QuestId > Before[0].QuestId);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAQuestGiverDeathTest, "DA.Quests.Subsystem.GiverDeathEndsOnlyUnfinishedQuests", DAQuestPersistenceTests::Flags)
bool FDAQuestGiverDeathTest::RunTest(const FString& Parameters)
{
	using namespace DAQuestPersistenceTests;
	FSaveSandbox Sandbox;
	FTestWorld Test;
	if (!TestTrue(TEXT("World runs in its own save folder"), Sandbox.IsValid() && Test.IsReady()))
	{
		return false;
	}
	const FDANpcId Doomed = Test.AddSmith();
	const FDANpcId Offering = Test.AddSmith();
	const FDANpcId Survivor = Test.AddSmith();
	Test.Quests->Refresh();
	const TArray<FDAQuest> Offers = Test.Board();
	const FDAQuest* Order = Offers.FindByPredicate([Doomed](const FDAQuest& Q) { return Q.Giver == Doomed; });
	if (!TestTrue(TEXT("All three ask for ore"), Offers.Num() == 3 && Order))
	{
		return false;
	}

	ADAPlayerState* Player = Test.AddPlayer();
	UDAQuestComponent* Log = Player->FindComponentByClass<UDAQuestComponent>();
	const int64 CoinsBefore = Test.CoinsOf(Doomed);
	TestEqual(TEXT("Accepted"), Test.Quests->Accept(Player, Order->QuestId), EDAQuestResult::Ok);
	TestEqual(TEXT("The reward is reserved"), Test.CoinsOf(Doomed), CoinsBefore - Order->RewardCoins);

	// A finished hunt for each of two givers, one of whom is about to die: both must be paid.
	FDAQuest Finished = MakeHunt(1000, Vale);
	Finished.Status = EDAQuestStatus::ReadyToTurnIn;
	Finished.Progress = Finished.KillsRequired;
	Finished.ExpiresSimTime = Finished.CreatedSimTime = 0.0; // Past its time, which must not matter.
	Finished.Giver = Doomed;
	Log->GetServerQuests().Add(Finished);
	Finished.QuestId = 1001;
	Finished.Giver = Survivor;
	Log->GetServerQuests().Add(Finished);

	Test.Quests->Refresh();
	TestEqual(TEXT("Nothing ends while the givers live"), Log->GetServerQuests().Num(), 3);

	TestTrue(TEXT("Two givers die"), Test.Sim->KillNpc(Doomed) && Test.Sim->KillNpc(Offering));
	TestEqual(TEXT("An unfinished order is refused before the next refresh"), Test.Quests->TurnIn(Player, Order->QuestId), EDAQuestResult::GiverUnavailable);
	Test.Quests->Refresh();
	TestTrue(TEXT("The unfinished order is gone, both finished hunts stay"),
		Log->GetServerQuests().Num() == 2 && !Log->FindServerQuest(Order->QuestId) && Log->FindServerQuest(1000) && Log->FindServerQuest(1001));
	TestEqual(TEXT("A corpse is not paid"), Test.CoinsOf(Doomed), CoinsBefore - Order->RewardCoins);
	TestFalse(TEXT("The other dead giver's offer left the board"),
		Test.Board().ContainsByPredicate([Offering](const FDAQuest& Q) { return Q.Giver == Offering; }));
	const int64 WalletBefore = Player->GetWalletComponent()->GetCoins();
	TestEqual(TEXT("The dead giver's finished hunt is paid"), Test.Quests->TurnIn(Player, 1000), EDAQuestResult::Ok);
	TestEqual(TEXT("With the reserved coin"), Player->GetWalletComponent()->GetCoins(), WalletBefore + Finished.RewardCoins);
	TestEqual(TEXT("Only once"), Test.Quests->TurnIn(Player, 1000), EDAQuestResult::UnknownQuest);
	TestEqual(TEXT("The survivor's is paid too"), Test.Quests->TurnIn(Player, 1001), EDAQuestResult::Ok);
	return true;
}

#endif

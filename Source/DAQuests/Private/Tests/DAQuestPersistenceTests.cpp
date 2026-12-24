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
#include "DAQuestSettings.h"
#include "DAQuestSubsystem.h"
#include "Economy/DAWalletComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/DefaultPawn.h"
#include "GameFramework/GameStateBase.h"
#include "HAL/FileManager.h"
#include "Items/DAInventory.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "Persistence/DAPersistenceSubsystem.h"
#include "Persistence/DASaveCodec.h"
#include "SimulationNpc/DASimulationNpc.h"
#include "SimulationNpc/DASimulationNpcProxySubsystem.h"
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
	Escort.bEscortSetOff = true;

	DAQuestPersistence::FPlayerState State;
	State.Quests = {Escort};
	TArray<uint8> Data;
	DAQuestPersistence::WritePlayer(State, Data);
	DAQuestPersistence::FPlayerState Loaded;
	FString Error;
	TestTrue(TEXT("An escort reads back"), DAQuestPersistence::ReadPlayer(DAQuestPersistence::SectionVersion, Data, Loaded, Error) && Same(State.Quests, Loaded.Quests));

	// Version 2 is version 3 without the flag at the end of each quest.
	TArray<uint8> Old = Data;
	Old.SetNum(Old.Num() - 1);
	FDAQuest NotSetOff = Escort;
	NotSetOff.bEscortSetOff = false;
	TestTrue(TEXT("A version 2 log still loads"), DAQuestPersistence::ReadPlayer(2, Old, Loaded, Error) && Loaded.Quests.Num() == 1 && Same(Loaded.Quests[0], NotSetOff));

	State.Quests[0].DestinationNpc = FDANpcId();
	DAQuestPersistence::WritePlayer(State, Data);
	TestFalse(TEXT("An escort to nobody is refused"), DAQuestPersistence::ReadPlayer(DAQuestPersistence::SectionVersion, Data, Loaded, Error));

	// Version 1 has none of the escort fields at the end of each quest: a name, three doubles, an NPC ID and the flag.
	State.Quests = {MakeHunt(2, Vale)};
	State.Quests[0].Status = EDAQuestStatus::Active;
	DAQuestPersistence::WritePlayer(State, Data);
	FDASaveWriter NoName;
	NoName.WriteName(NAME_None);
	Data.SetNum(Data.Num() - NoName.GetBuffer().Num() - 33);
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

namespace DAQuestPersistenceTests
{
	/** Two NPCs 500 m apart in two regions, the first with a body, and a player with a pawn who has taken their escort. */
	class FEscortScene
	{
	public:
		explicit FEscortScene(FTestWorld& InTest) : Test(InTest)
		{
			const FVector Door(50000.0, 0.0, 0.0);
			Traveller = AddSettler(Vale, FVector::ZeroVector);
			Host = AddSettler(TEXT("Fell"), Door);
			UDASimulationNpcProxySubsystem* Bodies = Test.World->GetSubsystem<UDASimulationNpcProxySubsystem>();
			Body = Bodies ? Bodies->ForceSpawnProxy(Traveller) : nullptr;
			Player = Test.AddPlayer();
			Log = Player->FindComponentByClass<UDAQuestComponent>();
			Pawn = Test.World->SpawnActor<ADefaultPawn>();
			if (Pawn)
			{
				Pawn->SetPlayerState(Player);
			}
		}

		void Take(int64 QuestId, EDAQuestReason Reason)
		{
			FDAQuest Quest;
			Quest.QuestId = QuestId;
			Quest.Kind = EDAQuestKind::Escort;
			Quest.Reason = Reason;
			Quest.Status = EDAQuestStatus::Active;
			Quest.Giver = Traveller;
			Quest.Region = Vale;
			Quest.DestinationRegion = TEXT("Fell");
			Quest.DestinationNpc = Host;
			Quest.DestinationLocation = FVector(50000.0, 0.0, 0.0);
			Quest.RewardCoins = 40;
			Quest.ExpiresSimTime = 1.0e9;
			Log->GetServerQuests().Add(Quest);
		}

		/** Stands the player this far from the NPC. */
		void StandAt(double Distance) { Pawn->SetActorLocation(Body->GetActorLocation() + FVector(0.0, Distance, 0.0)); }

		bool IsReady() const { return Body && Pawn && Log && Player->GetPawn() == Pawn; }

		FTestWorld& Test;
		FDANpcId Traveller;
		FDANpcId Host;
		ADASimulationNpc* Body = nullptr;
		ADAPlayerState* Player = nullptr;
		UDAQuestComponent* Log = nullptr;
		APawn* Pawn = nullptr;

	private:
		FDANpcId AddSettler(FName Region, const FVector& Home) const
		{
			FDANpcSpawnParams Params;
			Params.ArchetypeId = DANpcArchetypePresets::MakeId(TEXT("Faction_EmberCrown"), TEXT("Smith"));
			Params.HomeRegion = Region;
			Params.HomeLocation = Home;
			return Test.Sim->AddNpc(Params);
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAQuestEscortRoadTest, "DA.Quests.Escort.StartWaitStopAndAbandon", DAQuestPersistenceTests::Flags)
bool FDAQuestEscortRoadTest::RunTest(const FString& Parameters)
{
	using namespace DAQuestPersistenceTests;
	FSaveSandbox Sandbox;
	FTestWorld Test;
	if (!TestTrue(TEXT("World runs in its own save folder"), Sandbox.IsValid() && Test.IsReady()))
	{
		return false;
	}
	FEscortScene Scene(Test);
	if (!TestTrue(TEXT("The NPC has a body and the player a pawn"), Scene.IsReady()))
	{
		return false;
	}
	const FDAQuestRules& Rules = GetDefault<UDAQuestSettings>()->Rules;
	Scene.StandAt(100.0);
	TestEqual(TEXT("Nothing promised"), Test.Quests->StartEscort(Scene.Player, Scene.Traveller), EDAQuestResult::UnknownQuest);
	Scene.Take(1000, EDAQuestReason::Kin);
	Scene.StandAt(Rules.EscortStartRadiusCm + 500.0);
	TestEqual(TEXT("Too far away"), Test.Quests->StartEscort(Scene.Player, Scene.Traveller), EDAQuestResult::TooFarFromEscort);
	TestFalse(TEXT("Not set off"), Scene.Log->FindServerQuest(1000)->bEscortSetOff);

	Scene.StandAt(100.0);
	TestEqual(TEXT("Sets off"), Test.Quests->StartEscort(Scene.Player, Scene.Traveller), EDAQuestResult::EscortStarted);
	TestTrue(TEXT("The body follows the player"), Scene.Body->IsEscorted() && Scene.Body->GetEscortedBy() == Scene.Player);
	TestEqual(TEXT("Only once"), Test.Quests->StartEscort(Scene.Player, Scene.Traveller), EDAQuestResult::AlreadyTaken);
	TestTrue(TEXT("The player sees it"), Scene.Log->GetActiveView().Num() == 1 && Scene.Log->GetActiveView()[0].EscortStage == EDAEscortStage::Following);

	Scene.StandAt(Rules.EscortLeashCm + 500.0);
	Test.Quests->StepEscorts(0.25f);
	TestTrue(TEXT("Left behind: waits"), Scene.Log->GetActiveView()[0].EscortStage == EDAEscortStage::Waiting);
	Test.Quests->StepEscorts(Rules.EscortGiveUpSeconds);
	TestTrue(TEXT("For too long: stops following, the quest stays"), !Test.Quests->FindEscort(1000) && !Scene.Body->IsEscorted()
		&& Scene.Log->FindServerQuest(1000) && Scene.Log->GetActiveView()[0].EscortStage == EDAEscortStage::NotStarted);

	Scene.StandAt(100.0);
	TestEqual(TEXT("Talking again goes on"), Test.Quests->StartEscort(Scene.Player, Scene.Traveller), EDAQuestResult::EscortStarted);
	UDAWalletComponent* Wallet = Scene.Player->GetWalletComponent();
	TestTrue(TEXT("The player has coin"), Wallet->AddCoins(100));
	const int64 WalletBefore = Wallet->GetCoins();
	const int64 GiverBefore = Test.CoinsOf(Scene.Traveller);
	const int64 Penalty = FDAQuestLogic::EscortAbandonPenalty(Rules, *Scene.Log->FindServerQuest(1000));
	TestEqual(TEXT("Given up"), Test.Quests->Abandon(Scene.Player, 1000), EDAQuestResult::Ok);
	TestTrue(TEXT("The body is let go"), !Scene.Body->IsEscorted() && !Test.Quests->FindEscort(1000));
	TestEqual(TEXT("The player pays the penalty"), Wallet->GetCoins(), WalletBefore - Penalty);
	TestEqual(TEXT("To the NPC, who also gets the reward back"), Test.CoinsOf(Scene.Traveller), GiverBefore + 40 + Penalty);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAQuestEscortArrivalTest, "DA.Quests.Escort.ArrivalPaysThePlayer", DAQuestPersistenceTests::Flags)
bool FDAQuestEscortArrivalTest::RunTest(const FString& Parameters)
{
	using namespace DAQuestPersistenceTests;
	FSaveSandbox Sandbox;
	FTestWorld Test;
	if (!TestTrue(TEXT("World runs in its own save folder"), Sandbox.IsValid() && Test.IsReady()))
	{
		return false;
	}
	FEscortScene Scene(Test);
	if (!TestTrue(TEXT("The NPC has a body and the player a pawn"), Scene.IsReady()))
	{
		return false;
	}
	const FVector Door(50000.0, 0.0, 0.0);
	UDAWalletComponent* Wallet = Scene.Player->GetWalletComponent();

	// A visit: paid on the spot, and home stays home.
	Scene.Take(1000, EDAQuestReason::Kin);
	Scene.StandAt(100.0);
	TestEqual(TEXT("Sets off"), Test.Quests->StartEscort(Scene.Player, Scene.Traveller), EDAQuestResult::EscortStarted);
	const int64 Before = Wallet->GetCoins();
	Scene.Body->SetActorLocation(Door);
	Test.Quests->StepEscorts(0.25f);
	TestEqual(TEXT("Paid the reserved reward"), Wallet->GetCoins(), Before + 40);
	TestTrue(TEXT("Done, and the body is free"), !Scene.Log->FindServerQuest(1000) && !Test.Quests->FindEscort(1000) && !Scene.Body->IsEscorted());
	TestEqual(TEXT("A visitor keeps their home"), Test.Sim->GetSimulation().FindNpc(Scene.Traveller)->HomeRegion, Vale);

	// Fleeing for good, to a player whose purse is full: they have moved, and the reward waits.
	Scene.Body->SetActorLocation(FVector::ZeroVector);
	Scene.Take(1001, EDAQuestReason::Refuge);
	Scene.StandAt(100.0);
	TestEqual(TEXT("Sets off again"), Test.Quests->StartEscort(Scene.Player, Scene.Traveller), EDAQuestResult::EscortStarted);
	const int64 Room = Wallet->GetPurse().GetRoom();
	TestTrue(TEXT("Purse filled"), Wallet->AddCoins(Room));
	Scene.Body->SetActorLocation(Door);
	Test.Quests->StepEscorts(0.25f);
	const FDANpcRecord* Record = Test.Sim->GetSimulation().FindNpc(Scene.Traveller);
	TestTrue(TEXT("Lives with kin now"), Record->HomeRegion == FName(TEXT("Fell")) && Record->HomeLocation.Equals(Door));
	TestEqual(TEXT("The body knows"), Scene.Body->GetHomeRegion(), FName(TEXT("Fell")));
	const FDAQuest* Waiting = Scene.Log->FindServerQuest(1001);
	TestTrue(TEXT("The reward waits in the log"), Waiting && Waiting->Status == EDAQuestStatus::ReadyToTurnIn);
	TestTrue(TEXT("Room made"), Wallet->RemoveCoins(100));
	const int64 Lighter = Wallet->GetCoins();
	TestEqual(TEXT("Turned in from the log"), Test.Quests->TurnIn(Scene.Player, 1001), EDAQuestResult::Ok);
	TestEqual(TEXT("And paid"), Wallet->GetCoins(), Lighter + 40);
	return true;
}

#endif

// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Dungeon gates: who may go in, where ways out stand, and a party's trip in and out in a throwaway game world with saving off.
// Run: Automation RunTests DA.Encounters.Dungeon.Gate

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DAPlayerState.h"
#include "Dungeon/DADungeon.h"
#include "Dungeon/DADungeonGarrison.h"
#include "Dungeon/DADungeonGate.h"
#include "Dungeon/DADungeonInstances.h"
#include "Dungeon/DADungeonKit.h"
#include "Dungeon/DADungeonLockoutSubsystem.h"
#include "Dungeon/DADungeonPlanner.h"
#include "Dungeon/DADungeonSettings.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/WorldSettings.h"
#include "Parties/DAPartySubsystem.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDADungeonGateRulesTest, "DA.Encounters.Dungeon.Gate.WhoMayGoIn", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDADungeonGateRulesTest::RunTest(const FString& Parameters)
{
	FDADungeonPartyRules Rules;
	FDADungeonEntryRequest Request;
	const auto Check = [&](const TCHAR* What, EDADungeonEntryResult Expected)
	{
		TestTrue(What, Rules.Check(Request) == Expected);
	};

	Request.Nearby = 1;
	Check(TEXT("Alone"), EDADungeonEntryResult::NotInParty);
	Request.bInParty = true;
	Request.Nearby = 2;
	Check(TEXT("Two"), EDADungeonEntryResult::TooFewNearby);
	Request.Nearby = 3;
	Check(TEXT("Three"), EDADungeonEntryResult::Ok);
	Request.Nearby = 5;
	Check(TEXT("Five"), EDADungeonEntryResult::Ok);
	Request.Nearby = 6;
	Check(TEXT("Six"), EDADungeonEntryResult::TooMany);

	Request.bOpen = true;
	Request.Inside = 2;
	Request.Nearby = 1;
	Check(TEXT("One follows"), EDADungeonEntryResult::Ok);
	Request.Inside = 5;
	Check(TEXT("One follows a full party"), EDADungeonEntryResult::TooMany);
	Request.Inside = 2;
	Rules.bMembersMayFollow = false;
	Check(TEXT("Nobody may follow"), EDADungeonEntryResult::AlreadyStarted);

	Request.bOpen = false;
	Request.Inside = 0;
	Request.Nearby = 3;
	Rules.bOnlyLeaderOpens = true;
	Check(TEXT("A member opens a leader's gate"), EDADungeonEntryResult::NotLeader);
	Request.bLeader = true;
	Check(TEXT("The leader opens it"), EDADungeonEntryResult::Ok);

	Rules.MinPartySize = 1;
	Rules.MaxPartySize = 1;
	Request = FDADungeonEntryRequest();
	Request.Nearby = 1;
	Check(TEXT("A solo dungeon"), EDADungeonEntryResult::Ok);
	Rules.MinPartySize = 4;
	Rules.MaxPartySize = 2;
	TestEqual(TEXT("A maximum below the minimum"), Rules.GetMaxInside(), 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDADungeonWaysOutTest, "DA.Encounters.Dungeon.Gate.WaysOut", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDADungeonWaysOutTest::RunTest(const FString& Parameters)
{
	// Built by hand: one cell, no markers, a door on -X.
	FDADungeonLayout Layout;
	FDADungeonRoom& Room = Layout.Rooms.AddDefaulted_GetRef();
	Room.Size = FIntPoint(1, 1);
	TArray<FDADungeonWayOut> Ways = FDADungeonKit::FindWaysOut(Layout);
	if (TestEqual(TEXT("A closed room gets one way out"), Ways.Num(), 1))
	{
		TestFalse(TEXT("...against a wall"), Ways[0].bDoor);
	}
	FDADungeonDoor& Door = Layout.Doors.AddDefaulted_GetRef();
	Door.Side = 2;
	Ways = FDADungeonKit::FindWaysOut(Layout);
	if (TestEqual(TEXT("An open door is the way out"), Ways.Num(), 1))
	{
		TestTrue(TEXT("...marked as a door"), Ways[0].bDoor);
		TestTrue(TEXT("...in the doorway"), Ways[0].Transform.GetLocation().Equals(FVector(0, 200, 0), 1.0));
		TestTrue(TEXT("...facing the room"), Ways[0].Transform.TransformVector(FVector(1, 0, 0)).Equals(FVector(1, 0, 0), 0.01));
	}
	TestTrue(TEXT("A broken layout has none"), FDADungeonKit::FindWaysOut(FDADungeonLayout()).IsEmpty());

	for (int32 Seed = 0; Seed < 50; ++Seed)
	{
		FDADungeonRules Rules;
		Rules.bOpenEntrance = Seed % 2 == 0;
		const FDADungeonLayout Barrow = FDADungeonPlanner::Plan(Seed, Rules);
		Ways = FDADungeonKit::FindWaysOut(Barrow);
		if (TestEqual(TEXT("One way out of a generated barrow"), Ways.Num(), 1))
		{
			TestEqual(TEXT("...through the open entrance if there is one"), Ways[0].bDoor, Rules.bOpenEntrance);
			TestTrue(TEXT("...within the bounds"), FDADungeonKit::BoundsOf(Barrow).ExpandBy(1.0).IsInsideOrOn(Ways[0].Transform.GetLocation()));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDADungeonSpotsTest, "DA.Encounters.Dungeon.Gate.DungeonsKeepApart", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDADungeonSpotsTest::RunTest(const FString& Parameters)
{
	TArray<FVector> Taken;
	for (int32 Index = 0; Index < 20; ++Index)
	{
		// Three gates close together and one far away.
		const FVector Gate(Index % 4 == 3 ? 500000.0 : Index % 4 * 5000.0, 0.0, Index * 10.0);
		const FVector Spot = UDADungeonInstanceSubsystem::FindFreeSpot(Gate, 100000.0, 70000.0, Taken);
		TestTrue(TEXT("Straight above the gate"), FMath::IsNearlyEqual(Spot.X, Gate.X) && FMath::IsNearlyEqual(Spot.Y, Gate.Y) && Spot.Z >= Gate.Z + 100000.0);
		for (const FVector& Other : Taken)
		{
			TestTrue(TEXT("Clear of the others"), FVector::Dist(Spot, Other) >= 70000.0 - 1.0);
		}
		Taken.Add(Spot);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDADungeonGateTripTest, "DA.Encounters.Dungeon.Gate.PartyGoesInAndOut",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FDADungeonGateTripTest::RunTest(const FString& Parameters)
{
	// The settings class is private to DAGameplay, so it is reached by name.
	UClass* SaveSettings = FindObject<UClass>(nullptr, TEXT("/Script/DAGameplay.DAPersistenceSettings"));
	FBoolProperty* SavingOn = SaveSettings ? FindFProperty<FBoolProperty>(SaveSettings, TEXT("bPersistenceEnabled")) : nullptr;
	if (!TestNotNull(TEXT("Saving can be switched off"), SavingOn))
	{
		return false;
	}
	const bool bOldSaving = SavingOn->GetPropertyValue_InContainer(SaveSettings->GetDefaultObject());
	SavingOn->SetPropertyValue_InContainer(SaveSettings->GetDefaultObject(), false);
	TStrongObjectPtr<UGameInstance> GameInstance(NewObject<UGameInstance>(GEngine));
	GameInstance->InitializeStandalone();
	UWorld* World = GameInstance->GetWorld();
	World->InitializeActorsForPlay(FURL());
	World->BeginPlay();
	World->GetWorldSettings()->NotifyBeginPlay();
	SavingOn->SetPropertyValue_InContainer(SaveSettings->GetDefaultObject(), bOldSaving);

	if (!World->GetGameState())
	{
		World->SpawnActor<AGameStateBase>();
	}
	UDAPartySubsystem* Parties = UDAPartySubsystem::Get(World);
	UDADungeonInstanceSubsystem* Dungeons = UDADungeonInstanceSubsystem::Get(World);
	ADADungeonGate* Gate = World->SpawnActor<ADADungeonGate>();
	Gate->SeedOverride = 7;

	FActorSpawnParameters Always;
	Always.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	TArray<ADAPlayerState*> Players;
	TArray<ACharacter*> Bodies;
	TArray<FVector> Starts;
	for (int32 Index = 0; Index < 4; ++Index)
	{
		ADAPlayerState* Player = World->SpawnActor<ADAPlayerState>();
		Player->SetPlayerId(100 + Index);
		// The fourth is far away.
		Starts.Add(FVector(Index == 3 ? 9000.0 : 200.0, Index * 200.0, 100.0));
		ACharacter* Body = World->SpawnActor<ACharacter>(Starts[Index], FRotator::ZeroRotator, Always);
		Body->SetPlayerState(Player);
		Players.Add(Player);
		Bodies.Add(Body);
	}
	const auto FindSpawned = [World, Gate]() -> ADADungeon*
	{
		for (TActorIterator<ADADungeon> It(World); It; ++It)
		{
			if (*It != Gate->PlacedDungeon.Get())
			{
				return *It;
			}
		}
		return nullptr;
	};

	TestTrue(TEXT("Alone is refused"), Dungeons->Enter(*Gate, *Players[0]) == EDADungeonEntryResult::NotInParty);
	for (int32 Index : { 1, 3 })
	{
		Parties->Invite(Players[0], Players[Index]);
		Parties->RespondToInvite(Players[Index], FDAPlayerKey::FromPlayerState(Players[0]), true);
	}
	TestTrue(TEXT("Three in the party but two at the gate"), Dungeons->Enter(*Gate, *Players[0]) == EDADungeonEntryResult::TooFewNearby);
	TestTrue(TEXT("Someone near who is not in the party does not count"), Dungeons->Enter(*Gate, *Players[2]) == EDADungeonEntryResult::NotInParty);
	TestEqual(TEXT("Nothing was opened"), Dungeons->GetOpenCount(), 0);

	Parties->Invite(Players[0], Players[2]);
	Parties->RespondToInvite(Players[2], FDAPlayerKey::FromPlayerState(Players[0]), true);
	TestTrue(TEXT("Three at the gate"), Dungeons->Enter(*Gate, *Players[1]) == EDADungeonEntryResult::Ok);
	ADADungeon* Dungeon = FindSpawned();
	if (TestNotNull(TEXT("A dungeon was built"), Dungeon))
	{
		TestTrue(TEXT("From the chosen seed"), Dungeon->GetLayout() == FDADungeonPlanner::Plan(7, FDADungeonRules()));
		for (int32 Index = 0; Index < 3; ++Index)
		{
			TestTrue(TEXT("Those at the gate are inside"), Dungeon->IsInside(Bodies[Index]->GetActorLocation()));
		}
		TestFalse(TEXT("The one far away is not"), Dungeon->IsInside(Bodies[3]->GetActorLocation()));

		Bodies[3]->SetActorLocation(FVector(200.0, 0.0, 100.0));
		TestTrue(TEXT("They may follow"), Dungeons->Enter(*Gate, *Players[3]) == EDADungeonEntryResult::Ok);
		TestTrue(TEXT("...into the same dungeon"), Dungeon->IsInside(Bodies[3]->GetActorLocation()));
		TestEqual(TEXT("One dungeon open"), Dungeons->GetOpenCount(), 1);

		TActorIterator<ADADungeonExit> Exit(World);
		if (TestTrue(TEXT("There is a way out"), static_cast<bool>(Exit)))
		{
			TestTrue(TEXT("Leaving works"), Dungeons->Leave(**Exit, *Players[1], *Bodies[1]));
			TestTrue(TEXT("...back to where they stood"), Bodies[1]->GetActorLocation().Equals(Starts[1], 50.0));
			TestTrue(TEXT("The others stay"), Dungeon->IsInside(Bodies[0]->GetActorLocation()));
			for (int32 Index : { 0, 2, 3 })
			{
				Dungeons->Leave(**Exit, *Players[Index], *Bodies[Index]);
			}
		}
	}

	// A dungeon built by hand and standing in the level is used as it is.
	FDADungeonLayout ByHand;
	ByHand.Rooms.AddDefaulted_GetRef().Size = FIntPoint(3, 2);
	ADADungeon* Placed = World->SpawnActor<ADADungeon>(FVector(0.0, 0.0, 30000.0), FRotator(0.0, 90.0, 0.0), Always);
	Placed->SetLayout(ByHand);
	ADADungeonGate* SecondGate = World->SpawnActor<ADADungeonGate>(FVector(0.0, 300.0, 0.0), FRotator::ZeroRotator, Always);
	SecondGate->PlacedDungeon = Placed;
	SecondGate->SeedOverride = 7;
	TestTrue(TEXT("A hand-built dungeon opens"), Dungeons->Enter(*SecondGate, *Players[0]) == EDADungeonEntryResult::Ok);
	TestTrue(TEXT("...and keeps its rooms"), Placed->GetLayout() == ByHand);
	TestTrue(TEXT("...with the party inside"), Placed->IsInside(Bodies[0]->GetActorLocation()) && Placed->IsInside(Bodies[1]->GetActorLocation()));

	// Boss lockouts, with rules of their own so project settings don't matter.
	UDADungeonSettings* Settings = GetMutableDefault<UDADungeonSettings>();
	const FDADungeonLockoutRules OldRules = Settings->Lockout;
	const TArray<FDADungeonLockoutOverride> OldOverrides = Settings->LockoutOverrides;
	Settings->Lockout = FDADungeonLockoutRules();
	Settings->LockoutOverrides.Reset();
	UDADungeonLockoutSubsystem* Lockouts = UDADungeonLockoutSubsystem::Get(World);
	FDADungeonLayout WithBoss = ByHand;
	WithBoss.Markers.Add({ EDADungeonMarkerKind::Boss, 0 });
	const auto PlaceGate = [&](double Height) -> ADADungeonGate*
	{
		ADADungeon* Lair = World->SpawnActor<ADADungeon>(FVector(0.0, 0.0, Height), FRotator::ZeroRotator, Always);
		Lair->SetLayout(WithBoss);
		ADADungeonGate* LairGate = World->SpawnActor<ADADungeonGate>(FVector(0.0, 300.0, 0.0), FRotator::ZeroRotator, Always);
		LairGate->PlacedDungeon = Lair;
		LairGate->DungeonId = TEXT("Test_Lair");
		LairGate->PartyRules.MinPartySize = 1;
		return LairGate;
	};
	const auto StandAtGate = [&](const TArray<int32>& Who)
	{
		for (int32 Index = 0; Index < Bodies.Num(); ++Index)
		{
			Bodies[Index]->SetActorLocation(FVector(Who.Contains(Index) ? 200.0 : 9000.0, Index * 200.0, 100.0));
		}
	};
	ADADungeonGate* LairGate = PlaceGate(60000.0);
	UDADungeonGarrison* Lair = LairGate->PlacedDungeon->GetGarrison();
	StandAtGate({ 0, 1 });
	TestTrue(TEXT("The lair opens"), Dungeons->Enter(*LairGate, *Players[0]) == EDADungeonEntryResult::Ok);
	if (TestTrue(TEXT("With its boss"), Lair->IsBossToFight() && Lair->GetBoss()) && TestNotNull(TEXT("Lockouts are kept"), Lockouts))
	{
		const FDAPlayerKey First = FDAPlayerKey::FromPlayerState(Players[0]);
		const FDAPlayerKey Second = FDAPlayerKey::FromPlayerState(Players[1]);
		const FDAPlayerKey Third = FDAPlayerKey::FromPlayerState(Players[2]);
		// The second has walked out before the end.
		Bodies[1]->SetActorLocation(FVector(9000.0, 0.0, 100.0));
		Lair->OnBossDefeated.Broadcast(Lair->GetBoss());
		TestTrue(TEXT("Who was inside is locked out"), Lockouts->GetSecondsLeft(First, LairGate->DungeonId) > 0.0);
		TestTrue(TEXT("...and who had left"), Lockouts->GetSecondsLeft(Second, LairGate->DungeonId) > 0.0);
		TestEqual(TEXT("...but not who never came"), Lockouts->GetSecondsLeft(Third, LairGate->DungeonId), 0.0);
		TestEqual(TEXT("...nor for another dungeon"), Lockouts->GetSecondsLeft(First, TEXT("Test_Other")), 0.0);
		Bodies[2]->SetActorLocation(FVector(200.0, 0.0, 100.0));
		TestTrue(TEXT("A member may still follow"), Dungeons->Enter(*LairGate, *Players[2]) == EDADungeonEntryResult::Ok);
		TestTrue(TEXT("...and is locked out with them"), Lockouts->GetSecondsLeft(Third, LairGate->DungeonId) > 0.0);

		// Another gate to the same dungeon: the fourth is new, the first is locked out.
		ADADungeonGate* SameId = PlaceGate(90000.0);
		UDADungeonGarrison* SameLair = SameId->PlacedDungeon->GetGarrison();
		StandAtGate({ 0, 3 });
		Settings->Lockout.Effect = EDADungeonLockoutEffect::GateStaysShut;
		FDADungeonLockedOut Locked;
		TestTrue(TEXT("The gate can stay shut"), Dungeons->Enter(*SameId, *Players[3], &Locked) == EDADungeonEntryResult::LockedOut);
		TestTrue(TEXT("...and says for how long"), Locked.SecondsLeft > 0.0);
		Settings->Lockout.Effect = EDADungeonLockoutEffect::BossStaysAway;
		StandAtGate({ 3 });
		TestTrue(TEXT("The fourth goes in without the others"), Dungeons->Enter(*SameId, *Players[3]) == EDADungeonEntryResult::Ok);
		TestTrue(TEXT("...and meets the boss"), SameLair->IsBossToFight());
		Bodies[0]->SetActorLocation(FVector(200.0, 0.0, 100.0));
		TestTrue(TEXT("The first may not join that fight"), Dungeons->Enter(*SameId, *Players[0]) == EDADungeonEntryResult::LockedOut);

		ADADungeonGate* TogetherGate = PlaceGate(120000.0);
		StandAtGate({ 0, 3 });
		TestTrue(TEXT("Together they may go in"), Dungeons->Enter(*TogetherGate, *Players[3]) == EDADungeonEntryResult::Ok);
		TestFalse(TEXT("...but the boss is away"), TogetherGate->PlacedDungeon->GetGarrison()->IsBossToFight());
		TestTrue(TEXT("...on purpose"), TogetherGate->PlacedDungeon->GetGarrison()->IsBossAway());

		TestEqual(TEXT("One lockout lifted"), Lockouts->Clear(First, NAME_None), 1);
		StandAtGate({ 0 });
		ADADungeonGate* ClearedGate = PlaceGate(150000.0);
		TestTrue(TEXT("The first goes in again"), Dungeons->Enter(*ClearedGate, *Players[0]) == EDADungeonEntryResult::Ok);
		TestTrue(TEXT("...and the boss is back"), ClearedGate->PlacedDungeon->GetGarrison()->IsBossToFight());
	}
	Settings->Lockout = OldRules;
	Settings->LockoutOverrides = OldOverrides;

	GameInstance->Shutdown();
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

#endif

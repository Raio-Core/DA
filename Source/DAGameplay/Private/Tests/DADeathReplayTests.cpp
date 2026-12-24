// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// The fight recorder: what a death replay keeps, what it leaves out, and that a real hit's sum adds up.
// Run: Window > Test Automation, filter "DA.Gameplay.Combat.DeathReplay".

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Combat/DACombatHit.h"
#include "Combat/DACombatRecorderSubsystem.h"
#include "Components/SceneComponent.h"
#include "DAAbilitySystemComponent.h"
#include "DAAttributeSet.h"
#include "DAPlayerState.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"

namespace DADeathReplayTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	/** A throwaway world with its recorder. */
	struct FStage
	{
		UWorld* World = nullptr;
		UDACombatRecorderSubsystem* Recorder = nullptr;

		FStage()
		{
			World = UWorld::CreateWorld(EWorldType::Game, false);
			GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
			Recorder = World->GetSubsystem<UDACombatRecorderSubsystem>();
		}

		~FStage()
		{
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
		}

		AActor* AddBody(const FVector& Location) const
		{
			AActor* Actor = World->SpawnActor<AActor>();
			USceneComponent* Root = NewObject<USceneComponent>(Actor);
			Actor->SetRootComponent(Root);
			Root->RegisterComponent();
			Root->SetWorldLocation(Location);
			return Actor;
		}

		void Strike(const AActor& Victim, AActor& Attacker, double Time, bool bByPlayer = false, bool bSeen = true) const
		{
			World->TimeSeconds = Time;
			UDACombatRecorderSubsystem::FRecordedHit Hit;
			Hit.Time = Time;
			Hit.From = Attacker.GetActorLocation();
			Hit.To = Victim.GetActorLocation();
			Hit.bByPlayer = bByPlayer;
			Hit.bSeen = bSeen;
			Hit.What.AttackerName = FText::FromString(TEXT("Foe"));
			Hit.What.Outcome = static_cast<uint8>(EDACombatHitOutcome::Hit);
			Hit.What.Maths.Base = 40.f;
			Hit.What.Maths.Critical = 1.5f;
			Hit.What.Maths.Armour = 0.7f;
			Recorder->RecordHit(Victim, &Attacker, MoveTemp(Hit));
			Recorder->SampleBodies();
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDADeathReplayWindowTest, "DA.Gameplay.Combat.DeathReplay.Window", DADeathReplayTests::Flags)
bool FDADeathReplayWindowTest::RunTest(const FString& Parameters)
{
	const DADeathReplayTests::FStage Stage;
	if (!TestNotNull(TEXT("A game world has a recorder"), Stage.Recorder))
	{
		return false;
	}
	const double Length = FDADeathReplaySettings::Get().BufferSeconds;
	AActor* Victim = Stage.AddBody(FVector(1000.0, 0.0, 0.0));
	AActor* Foe = Stage.AddBody(FVector(1200.0, 50.0, 0.0));

	Stage.Strike(*Victim, *Foe, 1.0);
	Stage.Strike(*Victim, *Foe, Length);
	Stage.Strike(*Victim, *Foe, Length + 4.0);
	const FDADeathReplay Replay = Stage.Recorder->BuildReplay(*Victim, Length + 4.0);

	if (!TestEqual(TEXT("A blow older than the buffer is forgotten, the last one counts"), Replay.Hits.Num(), 2)
		|| !TestEqual(TEXT("The dead and whoever struck them"), Replay.Bodies.Num(), 2))
	{
		return false;
	}
	TestTrue(TEXT("Never longer than the buffer"), Replay.Seconds <= Length + KINDA_SMALL_NUMBER);
	TestEqual(TEXT("The last blow lands at the end"), static_cast<float>(Replay.Hits.Last().TimeMs), Replay.Seconds * 1000.f, 2.f);
	TestTrue(TEXT("Places are measured from where they fell"), Replay.Hits.Last().To.IsNearlyZero(1.f));
	TestTrue(TEXT("The arrow starts at the attacker"), Replay.Hits.Last().From.Equals(FVector2f(200.f, 50.f), 2.f));
	if (TestFalse(TEXT("The attacker's steps are there"), Replay.Bodies[1].Steps.IsEmpty()))
	{
		TestEqual(TEXT("and in the right place"), static_cast<float>(Replay.Bodies[1].Steps.Last().X), 200.f, 1.f);
	}
	TestEqual(TEXT("An enemy's strength is told"), Replay.Hits.Last().Maths.Base, 40.f);

	TestEqual(TEXT("Blows after they fell are left out"), Stage.Recorder->BuildReplay(*Victim, Length + 1.0).Hits.Num(), 1);
	TestTrue(TEXT("Someone nobody recorded has no replay"), Stage.Recorder->BuildReplay(*Stage.AddBody(FVector::ZeroVector), 1.0).Hits.IsEmpty());
	TestNotNull(TEXT("Others can read the history"), Stage.Recorder->GetHistory(Foe));

	// Nothing more happens: the enemy leaves the record once their last moments are too old.
	Stage.World->TimeSeconds = Length * 3.0;
	Stage.Recorder->SampleBodies();
	TestNull(TEXT("An enemy long out of the fight is forgotten"), Stage.Recorder->GetHistory(Foe));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDADeathReplayPrivacyTest, "DA.Gameplay.Combat.DeathReplay.PlayersKeepTheirSecrets", DADeathReplayTests::Flags)
bool FDADeathReplayPrivacyTest::RunTest(const FString& Parameters)
{
	const DADeathReplayTests::FStage Stage;
	if (!TestNotNull(TEXT("Recorder"), Stage.Recorder))
	{
		return false;
	}
	AActor* Victim = Stage.AddBody(FVector::ZeroVector);
	AActor* Archer = Stage.AddBody(FVector(8000.0, 0.0, 0.0));
	Stage.Strike(*Victim, *Archer, 1.0, /*bByPlayer*/ true, /*bSeen*/ false);

	const FDADeathReplay Unseen = Stage.Recorder->BuildReplay(*Victim, 1.0);
	if (!TestEqual(TEXT("The blow is told"), Unseen.Hits.Num(), 1))
	{
		return false;
	}
	TestTrue(TEXT("but not who"), Unseen.Hits[0].AttackerName.IsEmpty());
	TestEqual(TEXT("nor their body"), Unseen.Bodies.Num(), 1);
	TestTrue(TEXT("nor how far off they were, only the direction"), Unseen.Hits[0].From.X > 0.f && Unseen.Hits[0].From.X < 7000.f);

	Stage.Strike(*Victim, *Archer, 3.0, true, true);
	const FDADeathReplay Seen = Stage.Recorder->BuildReplay(*Victim, 3.0);
	if (TestEqual(TEXT("Once in sight they are shown"), Seen.Bodies.Num(), 2) && !Seen.Bodies[1].Steps.IsEmpty())
	{
		TestTrue(TEXT("from the blow they were seen to strike, not before"), Seen.Bodies[1].Steps[0].TimeMs >= Seen.Hits.Last().TimeMs);
	}
	const bool bTold = FDADeathReplaySettings::Get().bTellPlayerAttackersNumbers;
	TestEqual(TEXT("Another player's strength follows the setting"), Seen.Hits.Last().Maths.Base, bTold ? 40.f : 0.f);
	TestEqual(TEXT("and so does their critical bonus"), Seen.Hits.Last().Maths.Critical, bTold ? 1.5f : 1.f);
	TestEqual(TEXT("Your own armour is always told"), Seen.Hits.Last().Maths.Armour, 0.7f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDADeathReplayTierTest, "DA.Gameplay.Combat.DeathReplay.Tiers", DADeathReplayTests::Flags)
bool FDADeathReplayTierTest::RunTest(const FString& Parameters)
{
	FDADeathReplaySettings Settings;
	Settings.Wilds.bAgainstPlayers = false;
	TestFalse(TEXT("Players in the wilds: off"), Settings.Allows(EDAZoneRiskTier::Full, true));
	TestTrue(TEXT("enemies in the wilds: still on"), Settings.Allows(EDAZoneRiskTier::Full, false));
	TestTrue(TEXT("players in the borderland: still on"), Settings.Allows(EDAZoneRiskTier::Partial, true));
	Settings.bEnabled = false;
	TestFalse(TEXT("The main switch turns off everything"), Settings.Allows(EDAZoneRiskTier::Safe, false));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDADeathReplayRealHitTest, "DA.Gameplay.Combat.DeathReplay.RealHitAddsUp", DADeathReplayTests::Flags)
bool FDADeathReplayRealHitTest::RunTest(const FString& Parameters)
{
	const DADeathReplayTests::FStage Stage;
	if (!TestNotNull(TEXT("Recorder"), Stage.Recorder))
	{
		return false;
	}
	Stage.World->TimeSeconds = 1.0;
	APawn* Pawn = Stage.World->SpawnActor<APawn>();
	ADAPlayerState* Player = Stage.World->SpawnActor<ADAPlayerState>();
	Pawn->SetPlayerState(Player);
	UDAAbilitySystemComponent* Defender = Player->GetDAAbilitySystemComponent();
	Defender->InitAbilityActorInfo(Player, Pawn);
	Defender->AddAttributeSetSubobject(Player->GetAttributeSet());

	AActor* Foe = Stage.AddBody(FVector(100.0, 0.0, 0.0));
	UDAAbilitySystemComponent* Attacker = NewObject<UDAAbilitySystemComponent>(Foe);
	Attacker->RegisterComponent();
	Attacker->InitAbilityActorInfo(Foe, Foe);
	Attacker->AddAttributeSetSubobject(NewObject<UDAAttributeSet>(Foe));

	FDACombatHit Hit;
	Hit.Damage = 20.f;
	Hit.DamageType = EDADamageType::Slash;
	Hit.Origin = Foe->GetActorLocation();
	Hit.AttackerName = FText::FromString(TEXT("Knight"));
	FDACombatHits::ServerApply(*Attacker, *Defender, Hit);

	const FDADeathReplay Replay = Stage.Recorder->BuildReplay(*Pawn, 1.0);
	if (!TestEqual(TEXT("The hit path reports to the recorder"), Replay.Hits.Num(), 1))
	{
		return false;
	}
	const FDAReplayHit& Told = Replay.Hits[0];
	TestEqual(TEXT("Who struck"), Told.AttackerName.ToString(), FString(TEXT("Knight")));
	TestEqual(TEXT("The base is what was thrown"), Told.Maths.Base, 20.f);
	// Whatever the dice said, the steps must multiply out to what got through.
	TestEqual(TEXT("The sum adds up"), Told.Maths.Total(), Told.Damage, 0.05f);
	TestEqual(TEXT("and matches the health it cost"), Told.HealthBefore - Told.HealthAfter + Told.Absorbed, Told.Damage, 0.05f);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS

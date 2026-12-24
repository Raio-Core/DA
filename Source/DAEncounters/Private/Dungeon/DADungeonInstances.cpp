// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Dungeon/DADungeonInstances.h"
#include "AbilitySystemComponent.h"
#include "Chat/DAChatSubsystem.h"
#include "Components/SceneComponent.h"
#include "DAEncounters.h"
#include "DAGameplayTags.h"
#include "DAPlayerState.h"
#include "Dungeon/DADungeon.h"
#include "Dungeon/DADungeonGarrison.h"
#include "Dungeon/DADungeonKit.h"
#include "Dungeon/DADungeonLockoutSubsystem.h"
#include "Dungeon/DADungeonSettings.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PawnMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Parties/DAPartySubsystem.h"
#include "TimerManager.h"

#define LOCTEXT_NAMESPACE "DADungeonInstances"

namespace DADungeonInstancesPrivate
{
	constexpr double ArrivalRing = 120.0;

	bool IsStanding(const ADAPlayerState& Player)
	{
		const UAbilitySystemComponent* ASC = Player.GetAbilitySystemComponent();
		return !ASC || (!ASC->HasMatchingGameplayTag(DAGameplayTags::State_Dead) && !ASC->HasMatchingGameplayTag(DAGameplayTags::State_Downed));
	}

	/** Of these players, the one who has to wait longest for the boss. */
	FDADungeonLockedOut FindLockedOut(const UDADungeonLockoutSubsystem* Lockouts, FName DungeonId, const TArray<ADAPlayerState*>& Players)
	{
		FDADungeonLockedOut Longest;
		for (const ADAPlayerState* Player : Players)
		{
			const double Left = Lockouts ? Lockouts->GetSecondsLeft(FDAPlayerKey::FromPlayerState(Player), DungeonId) : 0.0;
			if (Left > Longest.SecondsLeft)
			{
				Longest.SecondsLeft = Left;
				Longest.Player = Player->GetPlayerName();
			}
		}
		return Longest;
	}

	void Tell(const UWorld& World, const TArray<ADAPlayerState*>& Players, const FText& Message)
	{
		if (UDAChatSubsystem* Chat = World.GetSubsystem<UDAChatSubsystem>())
		{
			for (ADAPlayerState* Player : Players)
			{
				Chat->SendSystemMessage(Player, Message.ToString());
			}
		}
	}

	/** Moves the pawn to the first of Spots with room for it, or into the last one regardless. */
	void MoveTo(APawn& Pawn, const TArray<FTransform>& Spots)
	{
		if (UPawnMovementComponent* Movement = Pawn.GetMovementComponent())
		{
			Movement->StopMovementImmediately();
		}
		for (int32 Index = 0; Index < Spots.Num(); ++Index)
		{
			const FRotator Facing(0.0, Spots[Index].Rotator().Yaw, 0.0);
			const bool bLast = Index == Spots.Num() - 1;
			if (Pawn.TeleportTo(Spots[Index].GetLocation(), Facing) || (bLast && Pawn.TeleportTo(Spots[Index].GetLocation(), Facing, false, /*bNoCheck*/ true)))
			{
				if (APlayerController* Controller = Cast<APlayerController>(Pawn.GetController()))
				{
					Controller->SetControlRotation(Facing);
					Controller->ClientSetRotation(Facing);
				}
				return;
			}
		}
	}

	/** Components of the dungeon with this tag, then, for one that stands in the level, actors inside it with this tag. */
	TArray<FTransform> FindTagged(const ADADungeon& Dungeon, FName Tag, bool bLookForActors)
	{
		TArray<FTransform> Found;
		if (Tag.IsNone())
		{
			return Found;
		}
		TInlineComponentArray<USceneComponent*> Components(&Dungeon);
		for (const USceneComponent* Component : Components)
		{
			if (Component->ComponentHasTag(Tag))
			{
				Found.Add(FTransform(Component->GetComponentQuat(), Component->GetComponentLocation()));
			}
		}
		if (bLookForActors)
		{
			for (TActorIterator<AActor> It(Dungeon.GetWorld()); It; ++It)
			{
				if (It->ActorHasTag(Tag) && Dungeon.IsInside(It->GetActorLocation()))
				{
					Found.Add(FTransform(It->GetActorQuat(), It->GetActorLocation()));
				}
			}
		}
		return Found;
	}
}

UDADungeonInstanceSubsystem* UDADungeonInstanceSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDADungeonInstanceSubsystem>() : nullptr;
}

bool UDADungeonInstanceSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UDADungeonInstanceSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(CloseTimer);
	}
	Instances.Reset();
	Super::Deinitialize();
}

FVector UDADungeonInstanceSubsystem::FindFreeSpot(const FVector& Gate, double Height, double Spacing, const TArray<FVector>& Taken)
{
	const double Step = FMath::Max(1.0, Spacing);
	FVector Spot = Gate + FVector(0.0, 0.0, Height);
	// Each taken spot can rule out at most three steps, so this always finds one.
	for (int32 Try = 0; Try <= Taken.Num() * 3; ++Try)
	{
		if (!Taken.ContainsByPredicate([&Spot, Step](const FVector& Other) { return FVector::DistSquared(Spot, Other) < FMath::Square(Step); }))
		{
			break;
		}
		Spot.Z += Step;
	}
	return Spot;
}

EDADungeonEntryResult UDADungeonInstanceSubsystem::Enter(ADADungeonGate& Gate, ADAPlayerState& Player, FDADungeonLockedOut* OutLocked)
{
	using namespace DADungeonInstancesPrivate;
	UWorld* World = GetWorld();
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	const UDAPartySubsystem* Parties = UDAPartySubsystem::Get(this);
	const FDAPlayerKey PlayerKey = FDAPlayerKey::FromPlayerState(&Player);
	if (!GameState || !Gate.HasAuthority() || !Parties || !PlayerKey.IsValid())
	{
		return EDADungeonEntryResult::Failed;
	}

	const FDAParty* Party = Parties->GetRoster().FindPartyOf(PlayerKey);
	const FDAPartyId PartyId = Party ? Party->Id : FDAPartyId();
	const FSoftObjectPath GatePath(&Gate);
	for (int32 Gone = Instances.Num() - 1; Gone >= 0; --Gone)
	{
		if (!Instances[Gone].Dungeon.IsValid())
		{
			Close(Gone);
		}
	}
	int32 Index = Instances.IndexOfByPredicate([&](const FInstance& Instance)
	{
		return Instance.Gate == GatePath && (Party ? Instance.Party == PartyId : !Instance.Party.IsValid() && Instance.Solo == PlayerKey);
	});

	// Everyone who goes in, from the server's own party list and positions.
	const ADADungeon* OpenDungeon = Instances.IsValidIndex(Index) ? Instances[Index].Dungeon.Get() : nullptr;
	const double RangeSquared = FMath::Square(static_cast<double>(FMath::Max(Gate.PartyRules.GatherRange, Gate.GetServerInteractRange())));
	TArray<ADAPlayerState*> Arriving;
	for (APlayerState* Candidate : GameState->PlayerArray)
	{
		ADAPlayerState* Member = Cast<ADAPlayerState>(Candidate);
		const APawn* Body = Member ? Member->GetPawn() : nullptr;
		const bool bBelongs = Member && (Member == &Player || (Party && Party->FindMember(FDAPlayerKey::FromPlayerState(Member))));
		if (bBelongs && Body && IsStanding(*Member) && FVector::DistSquared(Body->GetActorLocation(), Gate.GetActorLocation()) <= RangeSquared
			&& !(OpenDungeon && OpenDungeon->IsInside(Body->GetActorLocation())))
		{
			Arriving.Add(Member);
		}
	}

	// Whoever killed this boss lately may not join others who have yet to fight it.
	const UDADungeonLockoutSubsystem* Lockouts = UDADungeonLockoutSubsystem::Get(this);
	if (OpenDungeon && OpenDungeon->GetGarrison()->IsBossToFight())
	{
		const FDADungeonLockedOut Self = FindLockedOut(Lockouts, Gate.DungeonId, { &Player });
		if (Self.SecondsLeft > 0.0)
		{
			if (OutLocked)
			{
				*OutLocked = Self;
			}
			return EDADungeonEntryResult::LockedOut;
		}
		Arriving.RemoveAll([&](ADAPlayerState* Member) { return FindLockedOut(Lockouts, Gate.DungeonId, { Member }).SecondsLeft > 0.0; });
	}

	FDADungeonEntryRequest Request;
	Request.bInParty = Party != nullptr;
	Request.bLeader = Party && Party->Leader == PlayerKey;
	Request.bOpen = OpenDungeon != nullptr;
	Request.Nearby = Arriving.Num();
	Request.Inside = OpenDungeon ? CountInside(Instances[Index]) : 0;
	const EDADungeonEntryResult Result = Gate.PartyRules.Check(Request);
	if (Result != EDADungeonEntryResult::Ok)
	{
		return Result;
	}

	if (!OpenDungeon)
	{
		const FDADungeonLockedOut Locked = FindLockedOut(Lockouts, Gate.DungeonId, Arriving);
		const bool bLocked = Locked.SecondsLeft > 0.0;
		const ADADungeon* Kind = Gate.PlacedDungeon ? Gate.PlacedDungeon.Get() : GetDefault<ADADungeon>(Gate.DungeonClass ? Gate.DungeonClass.Get() : ADADungeon::StaticClass());
		const bool bHasBoss = Kind->GetGarrison()->Rules.bEnemies && Kind->GetGarrison()->Rules.Boss.bBoss;
		if (bLocked && bHasBoss && GetDefault<UDADungeonSettings>()->GetLockoutRules(Gate.DungeonId).Effect == EDADungeonLockoutEffect::GateStaysShut)
		{
			if (OutLocked)
			{
				*OutLocked = Locked;
			}
			return EDADungeonEntryResult::LockedOut;
		}
		if (Gate.PlacedDungeon)
		{
			// One party at a time, but an empty one need not wait for its closing time.
			const int32 Other = Instances.IndexOfByPredicate([&Gate](const FInstance& Instance) { return Instance.Dungeon.Get() == Gate.PlacedDungeon.Get(); });
			if (Other != INDEX_NONE)
			{
				if (CountInside(Instances[Other]) > 0)
				{
					return EDADungeonEntryResult::InUse;
				}
				Close(Other);
			}
		}
		FInstance Opened;
		if (!Open(Gate, bLocked, Opened))
		{
			return EDADungeonEntryResult::Failed;
		}
		if (bLocked && bHasBoss)
		{
			Tell(*World, Arriving, FText::Format(LOCTEXT("BossAway", "The master of this place is not here: {0} helped slay it not long ago. It returns in {1}."),
				FText::FromString(Locked.Player), DADungeonLockout::DescribeTime(Locked.SecondsLeft)));
		}
		Opened.Gate = GatePath;
		Opened.DungeonId = Gate.DungeonId;
		Opened.Party = PartyId;
		Opened.Solo = Party ? FDAPlayerKey() : PlayerKey;
		Index = Instances.Add(MoveTemp(Opened));
		if (!World->GetTimerManager().IsTimerActive(CloseTimer))
		{
			World->GetTimerManager().SetTimer(CloseTimer, this, &UDADungeonInstanceSubsystem::CloseEmpty, 5.f, true);
		}
	}

	FInstance& Instance = Instances[Index];
	Instance.EmptySince = -1.0;
	for (int32 Place = 0; Place < Arriving.Num(); ++Place)
	{
		APawn* Pawn = Arriving[Place]->GetPawn();
		if (!Pawn)
		{
			continue;
		}
		const FDAPlayerKey Key = FDAPlayerKey::FromPlayerState(Arriving[Place]);
		Instance.Entered.Add(Key);
		UDADungeonLockoutSubsystem* Remember = Instance.BossKill.IsSet() ? UDADungeonLockoutSubsystem::Get(this) : nullptr;
		if (Remember)
		{
			Remember->Add(Key, Instance.DungeonId, Instance.BossKill.GetValue());
		}
		Instance.Returns.Add(Key, FTransform(Pawn->GetActorQuat(), Pawn->GetActorLocation()));
		// A ring, so nobody arrives inside someone else.
		FTransform Middle = Instance.Arrival;
		Middle.AddToTranslation(FVector(0.0, 0.0, Pawn->GetSimpleCollisionHalfHeight() + 10.0));
		FTransform Spot = Middle;
		Spot.AddToTranslation(FRotator(0.0, 360.0 * Place / Arriving.Num(), 0.0).RotateVector(FVector(Arriving.Num() > 1 ? ArrivalRing : 0.0, 0.0, 0.0)));
		MoveTo(*Pawn, { Spot, Middle });
	}
	UE_LOG(LogDAEncounters, Log, TEXT("%s: %d went into %s."), *Gate.GetName(), Arriving.Num(), *Instance.Dungeon->GetName());
	return EDADungeonEntryResult::Ok;
}

bool UDADungeonInstanceSubsystem::Open(ADADungeonGate& Gate, bool bBossAway, FInstance& OutInstance)
{
	using namespace DADungeonInstancesPrivate;
	UWorld& World = *GetWorld();
	ADADungeon* Dungeon = Gate.PlacedDungeon;
	if (!Dungeon)
	{
		TArray<FVector> Taken;
		for (const FInstance& Instance : Instances)
		{
			if (Instance.Dungeon.IsValid())
			{
				Taken.Add(Instance.Dungeon->GetActorLocation());
			}
		}
		const UDADungeonSettings* Settings = GetDefault<UDADungeonSettings>();
		const FVector Spot = FindFreeSpot(Gate.GetActorLocation(), Settings->InstanceHeight, Settings->InstanceSpacing, Taken);
		const int32 Seed = Gate.SeedOverride != 0 ? Gate.SeedOverride : FMath::RandRange(1, 999999);
		Dungeon = ADADungeon::SpawnFromClass(World, Gate.DungeonClass, FTransform(Spot), Seed, bBossAway);
		OutInstance.bSpawned = true;
	}
	if (!Dungeon || FDADungeonKit::Validate(Dungeon->GetLayout()) != EDADungeonLayoutResult::Ok)
	{
		UE_LOG(LogDAEncounters, Warning, TEXT("%s cannot open: its dungeon was not built."), *Gate.GetName());
		if (Dungeon && OutInstance.bSpawned)
		{
			Dungeon->Destroy();
		}
		return false;
	}
	if (!OutInstance.bSpawned)
	{
		// The last party may have killed them all.
		Dungeon->GetGarrison()->SetBossAway(bBossAway);
		Dungeon->GetGarrison()->Populate();
	}
	Dungeon->GetGarrison()->OnBossDefeated.AddUniqueDynamic(this, &UDADungeonInstanceSubsystem::HandleBossDefeated);
	OutInstance.Dungeon = Dungeon;
	OutInstance.FallbackReturn = Gate.GetFallbackReturn();
	OutInstance.CloseWhenEmptySeconds = Gate.CloseWhenEmptySeconds;

	// Ways out: tagged spots and every door that leads out of the dungeon, or else a wall of the arrival room.
	TArray<FTransform> WaysOut = FindTagged(*Dungeon, Gate.ExitTag, !OutInstance.bSpawned);
	const bool bTagged = WaysOut.Num() > 0;
	for (const FDADungeonWayOut& Way : FDADungeonKit::FindWaysOut(Dungeon->GetLayout()))
	{
		if (Way.bDoor || !bTagged)
		{
			WaysOut.Add(Way.Transform * Dungeon->GetActorTransform());
		}
	}
	for (const FTransform& Way : WaysOut)
	{
		if (ADADungeonExit* Exit = ADADungeonExit::Spawn(World, Way, Gate))
		{
			OutInstance.Exits.Add(Exit);
		}
	}

	const TArray<FTransform> Entrances = FindTagged(*Dungeon, Gate.EntranceTag, !OutInstance.bSpawned);
	if (Entrances.Num() > 0)
	{
		OutInstance.Arrival = Entrances[0];
		return true;
	}
	const TArray<FVector> Markers = Dungeon->GetMarkerLocations(EDADungeonMarkerKind::Entrance);
	const FVector Floor = Markers.Num() > 0
		? Markers[0]
		: Dungeon->GetActorTransform().TransformPosition(FDADungeonKit::RoomMiddle(Dungeon->GetLayout().Rooms[0]));
	// Back to the way out.
	OutInstance.Arrival = FTransform(WaysOut.Num() > 0 ? WaysOut[0].GetRotation() : FQuat::Identity, Floor);
	return true;
}

void UDADungeonInstanceSubsystem::HandleBossDefeated(ADAEnemyCharacter* Boss)
{
	FInstance* Instance = Instances.FindByPredicate([Boss](const FInstance& Candidate)
	{
		return Boss && Candidate.Dungeon.IsValid() && Candidate.Dungeon->GetGarrison()->GetBoss() == Boss;
	});
	UDADungeonLockoutSubsystem* Lockouts = UDADungeonLockoutSubsystem::Get(this);
	const FDADungeonLockoutRules& Rules = GetDefault<UDADungeonSettings>()->GetLockoutRules(Instance ? Instance->DungeonId : NAME_None);
	if (!Instance || !Lockouts || Instance->DungeonId.IsNone() || !Rules.bLockout)
	{
		return;
	}
	const FDADungeonLockoutTime Now = Lockouts->GetNow();
	FDADungeonBossKill Kill;
	Kill.Real = Now.Real;
	Kill.World = Now.World;
	Instance->BossKill = Kill;
	// If the dungeon refills while it is still theirs, it does so without a boss.
	Instance->Dungeon->GetGarrison()->SetBossAway(true);

	TSet<FDAPlayerKey> Locked;
	if (Rules.bLockThoseWhoLeft)
	{
		Locked = Instance->Entered;
	}
	TArray<ADAPlayerState*> Told;
	if (const AGameStateBase* GameState = GetWorld()->GetGameState())
	{
		for (APlayerState* Candidate : GameState->PlayerArray)
		{
			ADAPlayerState* Player = Cast<ADAPlayerState>(Candidate);
			const APawn* Pawn = Player ? Player->GetPawn() : nullptr;
			const FDAPlayerKey Key = FDAPlayerKey::FromPlayerState(Player);
			if (Pawn && Instance->Dungeon->IsInside(Pawn->GetActorLocation()))
			{
				Locked.Add(Key);
			}
			if (Player && Locked.Contains(Key))
			{
				Told.Add(Player);
			}
		}
	}
	for (const FDAPlayerKey& Key : Locked)
	{
		Lockouts->Add(Key, Instance->DungeonId, Kill);
	}
	const double Left = Kill.SecondsLeft(Rules, Now);
	if (Left > 0.0)
	{
		DADungeonInstancesPrivate::Tell(*GetWorld(), Told, FText::Format(LOCTEXT("LockoutStarts", "The master of this place is slain. It will not rise for you again for {0}."),
			DADungeonLockout::DescribeTime(Left)));
	}
	UE_LOG(LogDAEncounters, Log, TEXT("%s: boss killed, %d players locked out of %s."), *Instance->Dungeon->GetName(), Locked.Num(), *Instance->DungeonId.ToString());
}

bool UDADungeonInstanceSubsystem::Leave(const ADADungeonExit& Exit, ADAPlayerState& Player, APawn& Pawn)
{
	FInstance* Instance = Instances.FindByPredicate([&Exit](const FInstance& Candidate)
	{
		return Candidate.Exits.ContainsByPredicate([&Exit](const TWeakObjectPtr<ADADungeonExit>& Other) { return Other.Get() == &Exit; });
	});
	if (!Instance)
	{
		return false;
	}
	TArray<FTransform> Spots;
	FTransform Return;
	if (Instance->Returns.RemoveAndCopyValue(FDAPlayerKey::FromPlayerState(&Player), Return))
	{
		Spots.Add(Return);
	}
	Spots.Add(Instance->FallbackReturn);
	DADungeonInstancesPrivate::MoveTo(Pawn, Spots);
	return true;
}

int32 UDADungeonInstanceSubsystem::CountInside(const FInstance& Instance) const
{
	const ADADungeon* Dungeon = Instance.Dungeon.Get();
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	int32 Inside = 0;
	if (Dungeon && GameState)
	{
		for (const APlayerState* Player : GameState->PlayerArray)
		{
			const APawn* Pawn = Player ? Player->GetPawn() : nullptr;
			Inside += Pawn && Dungeon->IsInside(Pawn->GetActorLocation()) ? 1 : 0;
		}
	}
	return Inside;
}

void UDADungeonInstanceSubsystem::Close(int32 Index)
{
	// Out of the list first, in case destroying something calls back.
	const FInstance Closing = MoveTemp(Instances[Index]);
	Instances.RemoveAt(Index);
	for (const TWeakObjectPtr<ADADungeonExit>& Exit : Closing.Exits)
	{
		if (Exit.IsValid())
		{
			Exit->Destroy();
		}
	}
	if (ADADungeon* Dungeon = Closing.Dungeon.Get())
	{
		Dungeon->GetGarrison()->OnBossDefeated.RemoveDynamic(this, &UDADungeonInstanceSubsystem::HandleBossDefeated);
		if (Closing.bSpawned)
		{
			Dungeon->Destroy();
		}
		else
		{
			// It stands open in the level again, where no party is locked out.
			Dungeon->GetGarrison()->SetBossAway(false);
		}
	}
}

void UDADungeonInstanceSubsystem::CloseEmpty()
{
	const double Now = GetWorld()->GetTimeSeconds();
	for (int32 Index = Instances.Num() - 1; Index >= 0; --Index)
	{
		FInstance& Instance = Instances[Index];
		if (Instance.Dungeon.IsValid() && CountInside(Instance) > 0)
		{
			Instance.EmptySince = -1.0;
			continue;
		}
		if (Instance.EmptySince < 0.0)
		{
			Instance.EmptySince = Now;
		}
		if (!Instance.Dungeon.IsValid() || Now - Instance.EmptySince >= Instance.CloseWhenEmptySeconds)
		{
			Close(Index);
		}
	}
	if (Instances.IsEmpty())
	{
		GetWorld()->GetTimerManager().ClearTimer(CloseTimer);
	}
}

#undef LOCTEXT_NAMESPACE

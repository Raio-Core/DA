// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Renown/DATownGuardSubsystem.h"
#include "AbilitySystemComponent.h"
#include "Battles/DABattleSubsystem.h"
#include "CollisionQueryParams.h"
#include "DAGameplayTags.h"
#include "DALivelihoods.h"
#include "DANpcArchetypePresets.h"
#include "DANpcSimulationSubsystem.h"
#include "DAPlayerState.h"
#include "Enemies/DAEnemyCharacter.h"
#include "Enemies/DAEnemyDefinition.h"
#include "Enemies/DAEnemyPresets.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Hire/DAHireSubsystem.h"
#include "Interaction/DAServerInteraction.h"
#include "Renown/DARenownSettings.h"
#include "Renown/DARenownSubsystem.h"
#include "Renown/DATownGuard.h"
#include "SimulationNpc/DASimulationNpc.h"
#include "SimulationNpc/DASimulationNpcProxySubsystem.h"
#include "TimerManager.h"

#define LOCTEXT_NAMESPACE "DATownGuard"

namespace DATownGuardPrivate
{
	const FName SoldierRole(TEXT("Soldier"));

	/** Up and about: the dead and the downed are no longer the watch's business. */
	bool IsStanding(const ADAPlayerState* Player)
	{
		const UAbilitySystemComponent* ASC = Player ? Player->GetAbilitySystemComponent() : nullptr;
		return ASC && !ASC->HasMatchingGameplayTag(DAGameplayTags::State_Dead) && !ASC->HasMatchingGameplayTag(DAGameplayTags::State_Downed);
	}
}

bool UDATownGuardSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && World->GetNetMode() != NM_Client;
}

void UDATownGuardSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	const UDARenownSettings* Settings = GetDefault<UDARenownSettings>();
	if (!Settings->bRenownEnabled || !Settings->bTownGuardsEnabled)
	{
		return;
	}
	KilledHandle = ADAEnemyCharacter::OnEnemyKilledNative.AddUObject(this, &UDATownGuardSubsystem::HandleEnemyKilled);
	InWorld.GetTimerManager().SetTimer(LookTimer, this, &UDATownGuardSubsystem::Look, FMath::Max(0.2f, Settings->GuardCheckSeconds), true);
}

void UDATownGuardSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(LookTimer);
	}
	ADAEnemyCharacter::OnEnemyKilledNative.Remove(KilledHandle);
	Guards.Reset();
	Super::Deinitialize();
}

void UDATownGuardSubsystem::Look()
{
	UWorld* World = GetWorld();
	const UDARenownSubsystem* Renown = UDARenownSubsystem::Get(this);
	const UDASimulationNpcProxySubsystem* Proxies = UDASimulationNpcProxySubsystem::Get(this);
	const UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	if (!World || !Renown || !Proxies || !Sim)
	{
		return;
	}
	const double Now = World->GetTimeSeconds();
	TArray<const APawn*> Players;
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		const APawn* Pawn = It->IsValid() ? (*It)->GetPawn() : nullptr;
		if (Pawn && DATownGuardPrivate::IsStanding(Pawn->GetPlayerState<ADAPlayerState>()))
		{
			Players.Add(Pawn);
		}
	}
	StandDown(Players, Now);
	if (Players.IsEmpty())
	{
		return;
	}

	// The soldiers with an everyday body who are free to act.
	struct FSoldier
	{
		const ADASimulationNpc* Body = nullptr;
		const FDANpcRecord* Record = nullptr;
	};
	TArray<FSoldier> Soldiers;
	const UDAHireSubsystem* Hire = UDAHireSubsystem::Get(this);
	const UDABattleSubsystem* Battles = UDABattleSubsystem::Get(this);
	for (const ADASimulationNpc* Body : Proxies->GetActiveProxies())
	{
		const FDANpcRecord* Record = Body && !Body->IsDead() ? Sim->GetSimulation().FindNpc(Body->GetNpcId()) : nullptr;
		if (Record && Record->IsAlive() && !Record->FactionId.IsNone()
			&& DANpcArchetypePresets::GetRole(Record->ArchetypeId) == DATownGuardPrivate::SoldierRole
			&& !(Hire && Hire->IsHired(Record->Id)) && !(Battles && Battles->IsInAnyBattle(Record->Id)))
		{
			Soldiers.Add(FSoldier{Body, Record});
		}
	}

	const UDARenownSettings* Settings = GetDefault<UDARenownSettings>();
	for (const APawn* Pawn : Players)
	{
		if (Soldiers.IsEmpty())
		{
			return;
		}
		const ADAPlayerState* Player = Pawn->GetPlayerState<ADAPlayerState>();
		const FVector Where = Pawn->GetActorLocation();
		TMap<FName, bool> Wanted;
		auto IsWanted = [&Wanted, Renown, Player](FName Faction)
		{
			const bool* Known = Wanted.Find(Faction);
			return Known ? *Known : Wanted.Add(Faction, Renown->IsWantedBy(Player, Faction));
		};

		int32 AlreadyOut = 0;
		for (const TPair<FDANpcId, FGuardOut>& Pair : Guards)
		{
			const ADATownGuard* Guard = Pair.Value.Actor.Get();
			if (Guard && IsWanted(Guard->GetFactionId()) && FVector::Dist(Guard->GetActorLocation(), Where) <= Settings->StandDownRangeCm)
			{
				++AlreadyOut;
			}
		}

		Soldiers.Sort([&Where](const FSoldier& A, const FSoldier& B)
		{
			return FVector::DistSquared(A.Body->GetActorLocation(), Where) < FVector::DistSquared(B.Body->GetActorLocation(), Where);
		});
		for (int32 Index = 0; Index < Soldiers.Num() && AlreadyOut < FMath::Max(1, Settings->MaxGuardsPerCriminal);)
		{
			const FSoldier Soldier = Soldiers[Index];
			if (FVector::Dist(Soldier.Body->GetActorLocation(), Where) > Settings->GuardSightCm)
			{
				break; // Sorted: the rest are further off.
			}
			if (IsWanted(Soldier.Record->FactionId) && CanSee(*Soldier.Body, *Pawn) && DrawWeapon(*Soldier.Body, *Soldier.Record, *Player, Now))
			{
				++AlreadyOut;
				Soldiers.RemoveAt(Index);
			}
			else
			{
				++Index;
			}
		}
	}
}

bool UDATownGuardSubsystem::CanSee(const ADASimulationNpc& Body, const APawn& Pawn) const
{
	if (!GetDefault<UDARenownSettings>()->bGuardsNeedLineOfSight)
	{
		return true;
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DATownGuardSight), false, &Body);
	Params.AddIgnoredActor(&Pawn);
	const FVector Eyes = Body.GetActorLocation() + FVector(0.f, 0.f, 60.f);
	FHitResult Hit;
	return !GetWorld()->LineTraceSingleByChannel(Hit, Eyes, Pawn.GetPawnViewLocation(), ECC_Visibility, Params);
}

bool UDATownGuardSubsystem::DrawWeapon(const ADASimulationNpc& Body, const FDANpcRecord& Record, const ADAPlayerState& Criminal, double Now)
{
	UWorld* World = GetWorld();
	UDASimulationNpcProxySubsystem* Proxies = UDASimulationNpcProxySubsystem::Get(this);
	const UDARenownSettings* Settings = GetDefault<UDARenownSettings>();
	const UDAEnemyDefinition* Definition = DAEnemyPresets::FindDefinition(Settings->GuardDefinitionId);
	if (!World || !Proxies || !Definition)
	{
		UE_LOG(LogDALivelihoods, Warning, TEXT("Town guards: no enemy definition %s"), *Settings->GuardDefinitionId.ToString());
		return false;
	}
	UClass* GuardClass = Settings->GuardClass.IsNull() ? nullptr : Settings->GuardClass.LoadSynchronous();
	if (!GuardClass)
	{
		GuardClass = ADATownGuard::StaticClass();
	}

	// Copies: holding the body destroys Body.
	const FDANpcId Id = Record.Id;
	const FName Faction = Record.FactionId;
	const FTransform Where(Body.GetActorRotation(), Body.GetActorLocation());
	Proxies->HoldBody(Id);
	ADATownGuard* Guard = World->SpawnActorDeferred<ADATownGuard>(GuardClass, Where, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!Guard)
	{
		Proxies->ReleaseBody(Id);
		return false;
	}
	Guard->SetGuard(Id, Faction);
	Guard->InitFromDefinition(Definition, Record.HomeRegion, Where.GetLocation(), static_cast<uint64>(Id.Value) ^ GFrameCounter);
	Guard->FinishSpawning(Where);

	FGuardOut& Out = Guards.Add(Id);
	Out.Actor = Guard;
	Out.LastCriminalTime = Now;
	if (UDAInteractionComponent* Interaction = Criminal.GetInteractionComponent())
	{
		Interaction->ServerNotify(LOCTEXT("Spotted", "A guard has recognised you!"), true);
	}
	return true;
}

void UDATownGuardSubsystem::StandDown(const TArray<const APawn*>& Players, double Now)
{
	const UDARenownSettings* Settings = GetDefault<UDARenownSettings>();
	const UDARenownSubsystem* Renown = UDARenownSubsystem::Get(this);
	const UDABattleSubsystem* Battles = UDABattleSubsystem::Get(this);
	const UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	UDASimulationNpcProxySubsystem* Proxies = UDASimulationNpcProxySubsystem::Get(this);
	for (auto It = Guards.CreateIterator(); It; ++It)
	{
		ADATownGuard* Guard = It.Value().Actor.Get();
		const FDANpcRecord* Record = Sim ? Sim->GetSimulation().FindNpc(It.Key()) : nullptr;
		// Called up for a battle: that gives them another body.
		bool bDone = !Guard || !Record || !Record->IsAlive() || (Battles && Battles->IsInAnyBattle(It.Key()));
		if (!bDone)
		{
			const bool bCriminalNear = Players.ContainsByPredicate([Guard, Renown, Settings](const APawn* Pawn)
			{
				return FVector::Dist(Guard->GetActorLocation(), Pawn->GetActorLocation()) <= Settings->StandDownRangeCm
					&& Renown && Renown->IsWantedBy(Pawn->GetPlayerState(), Guard->GetFactionId());
			});
			if (bCriminalNear)
			{
				It.Value().LastCriminalTime = Now;
			}
			bDone = Now - It.Value().LastCriminalTime > Settings->StandDownSeconds;
		}
		if (bDone)
		{
			if (Guard)
			{
				Guard->Destroy();
			}
			if (Proxies)
			{
				Proxies->ReleaseBody(It.Key());
			}
			It.RemoveCurrent();
		}
	}
}

void UDATownGuardSubsystem::HandleEnemyKilled(const FDAEnemyKillEvent& Event)
{
	const ADATownGuard* Guard = Cast<ADATownGuard>(Event.Enemy.Get());
	if (!Guard || Guard->GetWorld() != GetWorld())
	{
		return;
	}
	const FDANpcId Id = Guard->GetNpc();
	Guards.Remove(Id); // The body stays as a corpse; only the link goes.
	if (UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this))
	{
		const ADAPlayerState* Killer = Event.Killer.Get();
		if (!Killer)
		{
			Sim->KillNpc(Id);
		}
		else if (Sim->KillNpcBy(Id, Sim->GetPlayerPerson(Killer), Event.Location))
		{
			if (UDARenownSubsystem* Renown = UDARenownSubsystem::Get(this))
			{
				Renown->HandleNpcKilling(*Killer, Id, EDARenownDeed::KilledGuard, Event.Location);
			}
		}
	}
	if (UDASimulationNpcProxySubsystem* Proxies = UDASimulationNpcProxySubsystem::Get(this))
	{
		Proxies->ReleaseBody(Id);
	}
}

#undef LOCTEXT_NAMESPACE

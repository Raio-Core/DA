// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Enemies/DAEnemySpawning.h"
#include "Boss/DABossCharacter.h"
#include "Boss/DABossDefinition.h"
#include "Components/CapsuleComponent.h"
#include "DAEncounters.h"
#include "Enemies/DAEnemyCharacter.h"
#include "Enemies/DAEnemyDefinition.h"
#include "Enemies/DAEnemyPresets.h"
#include "Engine/World.h"

const UDAEnemyDefinition* FDAEnemySpawning::FindUsable(FName EnemyId)
{
	const UDAEnemyDefinition* Definition = DAEnemyPresets::FindDefinition(EnemyId);
	if (!Definition)
	{
		UE_LOG(LogDAEncounters, Error, TEXT("Enemy definition '%s' not found; not spawned"), *EnemyId.ToString());
		return nullptr;
	}
	const FString Problem = Definition->Validate();
	if (!Problem.IsEmpty())
	{
		UE_LOG(LogDAEncounters, Error, TEXT("Enemy '%s' is not valid (%s); not spawned"), *EnemyId.ToString(), *Problem);
		return nullptr;
	}
	return Definition;
}

UClass* FDAEnemySpawning::ClassFor(const UDAEnemyDefinition& Definition)
{
	if (UClass* Own = Definition.ActorClass.IsNull() ? nullptr : Definition.ActorClass.LoadSynchronous())
	{
		return Own;
	}
	// A boss played by the plain enemy class would never change phase.
	return Definition.IsA<UDABossDefinition>() ? ADABossCharacter::StaticClass() : ADAEnemyCharacter::StaticClass();
}

ADAEnemyCharacter* FDAEnemySpawning::Spawn(UWorld& World, const UDAEnemyDefinition& Definition, const FVector& Floor, float YawDegrees, FName Region,
	uint64 Seed, AActor* Owner, TFunctionRef<void(ADAEnemyCharacter&)> Setup)
{
	UClass* ActorClass = ClassFor(Definition);
	FVector Location = Floor;
	if (const ACharacter* Default = Cast<ACharacter>(ActorClass->GetDefaultObject()))
	{
		Location.Z += Default->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	}
	const FTransform SpawnTransform(FRotator(0.f, YawDegrees, 0.f), Location);
	ADAEnemyCharacter* Enemy = World.SpawnActorDeferred<ADAEnemyCharacter>(ActorClass, SpawnTransform, Owner, nullptr,
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!Enemy)
	{
		UE_LOG(LogDAEncounters, Error, TEXT("Could not spawn enemy '%s'"), *Definition.GetName());
		return nullptr;
	}
	Enemy->InitFromDefinition(&Definition, Region, Location, Seed);
	Setup(*Enemy);
	Enemy->FinishSpawning(SpawnTransform);
	return Enemy;
}

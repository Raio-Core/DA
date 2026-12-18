// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Enemies/DAHerdSubsystem.h"
#include "Enemies/DAEnemyCharacter.h"
#include "Engine/World.h"

UDAHerdSubsystem* UDAHerdSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDAHerdSubsystem>() : nullptr;
}

bool UDAHerdSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && World->GetNetMode() != NM_Client;
}

void UDAHerdSubsystem::Register(ADAEnemyCharacter* Animal)
{
	if (Animal)
	{
		Animals.AddUnique(Animal);
	}
}

void UDAHerdSubsystem::Unregister(ADAEnemyCharacter* Animal)
{
	Animals.RemoveAll([Animal](const TWeakObjectPtr<ADAEnemyCharacter>& Entry) { return !Entry.IsValid() || Entry.Get() == Animal; });
}

bool UDAHerdSubsystem::GetHerdCentre(const ADAEnemyCharacter& Animal, float Radius, FVector& OutCentre) const
{
	const FVector Self = Animal.GetActorLocation();
	const double RadiusSq = FMath::Square(static_cast<double>(Radius));
	FVector Sum = FVector::ZeroVector;
	int32 Count = 0;
	for (const TWeakObjectPtr<ADAEnemyCharacter>& Entry : Animals)
	{
		const ADAEnemyCharacter* Other = Entry.Get();
		if (!Other || Other == &Animal || Other->IsDead() || Other->GetDefinitionId() != Animal.GetDefinitionId())
		{
			continue;
		}
		const FVector Location = Other->GetActorLocation();
		if (FVector::DistSquared2D(Self, Location) <= RadiusSq)
		{
			Sum += Location;
			++Count;
		}
	}
	if (Count == 0)
	{
		return false;
	}
	OutCentre = Sum / Count;
	return true;
}

int32 UDAHerdSubsystem::RaiseAlarm(const ADAEnemyCharacter& Source, const FVector& Threat, double Now, float Radius)
{
	const FVector Origin = Source.GetActorLocation();
	const double RadiusSq = FMath::Square(static_cast<double>(Radius));
	int32 Heard = 0;
	for (const TWeakObjectPtr<ADAEnemyCharacter>& Entry : Animals)
	{
		ADAEnemyCharacter* Other = Entry.Get();
		if (!Other || Other == &Source || Other->IsDead() || Other->GetDefinitionId() != Source.GetDefinitionId())
		{
			continue;
		}
		if (FVector::DistSquared2D(Origin, Other->GetActorLocation()) <= RadiusSq)
		{
			Other->ReceiveHerdAlarm(Threat, Now);
			++Heard;
		}
	}
	return Heard;
}

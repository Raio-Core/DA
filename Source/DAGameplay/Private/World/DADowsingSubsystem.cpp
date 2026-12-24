// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "World/DADowsingSubsystem.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "World/DADowsable.h"

UDADowsingSubsystem* UDADowsingSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDADowsingSubsystem>() : nullptr;
}

bool UDADowsingSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && World->GetNetMode() != NM_Client;
}

TArray<FVector> UDADowsingSubsystem::FindNear(const FVector& Origin, float RangeCm)
{
	constexpr double RescanSeconds = 60.0;
	UWorld* World = GetWorld();
	const double Now = World->GetTimeSeconds();
	if (Now - LastScanTime >= RescanSeconds)
	{
		LastScanTime = Now;
		Known.Reset();
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (Cast<IDADowsable>(*It))
			{
				Known.Add(*It);
			}
		}
	}

	TArray<FVector> Near;
	for (const TWeakObjectPtr<AActor>& Weak : Known)
	{
		const AActor* Actor = Weak.Get();
		const IDADowsable* Dowsable = Cast<IDADowsable>(Actor);
		if (Dowsable && Dowsable->CanBeDowsed() && FVector::DistSquared2D(Origin, Actor->GetActorLocation()) <= FMath::Square(static_cast<double>(RangeCm)))
		{
			Near.Add(Actor->GetActorLocation());
		}
	}
	return Near;
}

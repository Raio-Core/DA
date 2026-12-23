// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Wildlife/DAAmbientWildlifeSubsystem.h"
#include "CollisionQueryParams.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Misc/PackageName.h"
#include "Wildlife/DAAmbientBird.h"
#include "Wildlife/DACrowAttraction.h"
#include "Wildlife/DACreatureLooks.h"
#include "Wildlife/DAWildlifeSettings.h"

namespace DAAmbientWildlifePrivate
{
	uint32 Next(uint32& Roll)
	{
		Roll = Roll * 1664525u + 1013904223u;
		return Roll >> 8;
	}

	float Unit(uint32& Roll)
	{
		return static_cast<float>(Next(Roll) & 0xFFFF) / 65535.f;
	}

	FVector Direction(uint32& Roll)
	{
		const float Angle = Unit(Roll) * 2.f * PI;
		return FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
	}
}

bool UDAAmbientWildlifeSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	if (!World || !World->IsGameWorld() || World->GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}
	return Super::ShouldCreateSubsystem(Outer);
}

TStatId UDAAmbientWildlifeSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UDAAmbientWildlifeSubsystem, STATGROUP_Tickables);
}

void UDAAmbientWildlifeSubsystem::Deinitialize()
{
	ClearAll();
	Super::Deinitialize();
}

int32 UDAAmbientWildlifeSubsystem::NumBirds() const
{
	int32 Count = 0;
	for (const FFlock& Flock : Flocks)
	{
		for (const TWeakObjectPtr<ADAAmbientBird>& Bird : Flock.Birds)
		{
			Count += Bird.IsValid() ? 1 : 0;
		}
	}
	return Count;
}

APawn* UDAAmbientWildlifeSubsystem::GetLocalPawn() const
{
	const UWorld* World = GetWorld();
	const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	return PC && PC->IsLocalController() ? PC->GetPawn() : nullptr;
}

bool UDAAmbientWildlifeSubsystem::FindGround(const FVector& Near, FVector& OutGround) const
{
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DAAmbientBirdGround), false);
	const FVector Start = Near + FVector(0.f, 0.f, 5000.f);
	const FVector End = Near - FVector(0.f, 0.f, 5000.f);
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params))
	{
		return false;
	}
	// Not on steep rock faces or walls.
	if (Hit.ImpactNormal.Z < 0.7f || Cast<APawn>(Hit.GetActor()))
	{
		return false;
	}
	OutGround = Hit.ImpactPoint;
	return true;
}

void UDAAmbientWildlifeSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	using namespace DAAmbientWildlifePrivate;
	const FDAAmbientBirdRules& Rules = GetDefault<UDAWildlifeSettings>()->Birds;
	if (!Rules.bEnabled)
	{
		if (Flocks.Num() > 0)
		{
			ClearAll();
		}
		return;
	}
	const APawn* Pawn = GetLocalPawn();
	if (!Pawn)
	{
		return;
	}
	const FVector PlayerLocation = Pawn->GetActorLocation();
	const double Now = GetWorld()->GetTimeSeconds();

	// Scaring: five checks a second is enough to feel instant.
	SecondsSinceScareCheck += DeltaTime;
	if (SecondsSinceScareCheck >= 0.2f)
	{
		SecondsSinceScareCheck = 0.f;
		for (FFlock& Flock : Flocks)
		{
			bool bAnyGrounded = false;
			bool bRestless = true;
			for (const TWeakObjectPtr<ADAAmbientBird>& Bird : Flock.Birds)
			{
				if (Bird.IsValid() && Bird->GetState() == EDAAmbientBirdState::Grounded)
				{
					bAnyGrounded = true;
					bRestless &= Now >= Bird->GroundedUntil;
				}
			}
			if (!bAnyGrounded)
			{
				continue;
			}
			if (FVector::DistSquared2D(Flock.Centre, PlayerLocation) <= FMath::Square(Rules.ScareRadius))
			{
				Scatter(Flock, PlayerLocation);
			}
			else if (bRestless)
			{
				// Bored: the flock moves on by itself, away from a random point.
				Scatter(Flock, Flock.Centre + Direction(Roll) * 100.f);
			}
		}
	}

	SecondsSinceCheck += DeltaTime;
	if (SecondsSinceCheck < Rules.CheckInterval)
	{
		return;
	}
	SecondsSinceCheck = 0.f;

	// Drop flocks left far behind, and birds that have flown off.
	for (int32 Index = Flocks.Num() - 1; Index >= 0; --Index)
	{
		FFlock& Flock = Flocks[Index];
		Flock.Birds.RemoveAll([](const TWeakObjectPtr<ADAAmbientBird>& Bird) { return !Bird.IsValid(); });
		if (Flock.Birds.Num() == 0 || FVector::DistSquared2D(Flock.Centre, PlayerLocation) > FMath::Square(Rules.DespawnDistance))
		{
			for (const TWeakObjectPtr<ADAAmbientBird>& Bird : Flock.Birds)
			{
				if (Bird.IsValid())
				{
					Bird->Destroy();
				}
			}
			Flocks.RemoveAtSwap(Index);
		}
	}

	// One new flock per check at most, so they arrive over time rather than all at once.
	const int32 BirdCap = GetEffectiveMaxBirds(PlayerLocation);
	if (NumBirds() + Rules.FlockSizeMin <= BirdCap && FDACreatureLooks::Get().Birds.Num() > 0)
	{
		if (bHasCrowAttractors)
		{
			// Distressed settlements nearby draw flocks to themselves (crows over a dying parish, not round the camera).
			FVector FlockCentre;
			const float RollDraw = Unit(Roll);
			const float RollPick = Unit(Roll);
			const float RollAngle = Unit(Roll);
			const float RollDistance = Unit(Roll);
			FDACrowAttraction::PickFlockCentre(CrowAttractors, PlayerLocation, CrowRules, Rules.SpawnDistanceMin, Rules.SpawnDistanceMax,
				Rules.DespawnDistance * 0.8f, RollDraw, RollPick, RollAngle, RollDistance, FlockCentre);
			SpawnFlock(FlockCentre, BirdCap);
		}
		else
		{
			const float Distance = FMath::Lerp(Rules.SpawnDistanceMin, FMath::Max(Rules.SpawnDistanceMin, Rules.SpawnDistanceMax), Unit(Roll));
			SpawnFlock(PlayerLocation + Direction(Roll) * Distance, BirdCap);
		}
	}
}

void UDAAmbientWildlifeSubsystem::SetCrowAttractors(const TArray<FDACrowAttractor>& InAttractors, const FDACrowRules& InRules)
{
	CrowAttractors = InAttractors;
	CrowRules = InRules;
	bHasCrowAttractors = true;
}

void UDAAmbientWildlifeSubsystem::ClearCrowAttractors()
{
	CrowAttractors.Reset();
	bHasCrowAttractors = false;
}

int32 UDAAmbientWildlifeSubsystem::GetEffectiveMaxBirds(const FVector& PlayerLocation) const
{
	const int32 MaxBirds = GetDefault<UDAWildlifeSettings>()->Birds.MaxBirds;
	if (!bHasCrowAttractors)
	{
		return MaxBirds;
	}
	const float Density = FDACrowAttraction::DensityAt(CrowAttractors, PlayerLocation, CrowRules);
	return FMath::Max(0, FMath::RoundToInt(static_cast<float>(MaxBirds) * Density));
}

void UDAAmbientWildlifeSubsystem::SpawnFlock(const FVector& Around, int32 BirdCap)
{
	using namespace DAAmbientWildlifePrivate;
	const FDAAmbientBirdRules& Rules = GetDefault<UDAWildlifeSettings>()->Birds;
	FVector Centre;
	if (!FindGround(Around, Centre))
	{
		return;
	}
	const FDABirdLook* Look = FDACreatureLooks::PickBird(FDACreatureLooks::Get(), Next(Roll));
	if (!Look || Look->Mesh.IsNull() || !FPackageName::DoesPackageExist(Look->Mesh.GetLongPackageName()))
	{
		return;
	}
	const int32 Room = BirdCap - NumBirds();
	const int32 Size = FMath::Min(Room, FMath::RandRange(Rules.FlockSizeMin, FMath::Max(Rules.FlockSizeMin, Rules.FlockSizeMax)));
	// They fly in from one side and settle, rather than popping into being.
	const FVector Arrival = Direction(Roll);
	FFlock Flock;
	Flock.Centre = Centre;
	for (int32 Index = 0; Index < Size; ++Index)
	{
		FVector Spot;
		if (!FindGround(Centre + Direction(Roll) * (Rules.FlockRadius * Unit(Roll)), Spot))
		{
			continue;
		}
		const FVector From = Spot + Arrival * (3000.f + 400.f * Unit(Roll)) + FVector(0.f, 0.f, Rules.FlyHeight);
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Params.ObjectFlags |= RF_Transient;
		ADAAmbientBird* Bird = GetWorld()->SpawnActor<ADAAmbientBird>(From, FRotator::ZeroRotator, Params);
		if (!Bird)
		{
			continue;
		}
		if (!Bird->InitLook(*Look, Next(Roll)))
		{
			Bird->Destroy();
			continue;
		}
		Bird->FlyTo(Spot, true);
		Flock.Birds.Add(Bird);
	}
	if (Flock.Birds.Num() > 0)
	{
		Flocks.Add(MoveTemp(Flock));
	}
}

void UDAAmbientWildlifeSubsystem::Scatter(FFlock& Flock, const FVector& Threat)
{
	using namespace DAAmbientWildlifePrivate;
	FVector Away = (Flock.Centre - Threat).GetSafeNormal2D();
	if (Away.IsNearlyZero())
	{
		Away = Direction(Roll);
	}
	// Half the time the flock lands again a little way off; otherwise it leaves for good.
	const float Distance = 2500.f + 2000.f * Unit(Roll);
	// Where the flock is headed if it does not land again. FindGround only overwrites it when it finds a landing spot.
	FVector NewCentre = Flock.Centre + Away * Distance;
	const bool bLandAgain = Unit(Roll) < 0.5f && FindGround(Flock.Centre + Away * Distance, NewCentre);
	const FDAAmbientBirdRules& Rules = GetDefault<UDAWildlifeSettings>()->Birds;
	for (const TWeakObjectPtr<ADAAmbientBird>& Bird : Flock.Birds)
	{
		if (!Bird.IsValid() || Bird->GetState() != EDAAmbientBirdState::Grounded)
		{
			continue;
		}
		FVector Spot;
		if (bLandAgain && FindGround(NewCentre + Direction(Roll) * (Rules.FlockRadius * Unit(Roll)), Spot))
		{
			Bird->FlyTo(Spot, true);
		}
		else
		{
			Bird->FlyTo(Bird->GetActorLocation() + Away * Distance * 1.5f + FVector(0.f, 0.f, Rules.FlyHeight), false);
		}
	}
	Flock.Centre = NewCentre;
}

void UDAAmbientWildlifeSubsystem::ClearAll()
{
	for (FFlock& Flock : Flocks)
	{
		for (const TWeakObjectPtr<ADAAmbientBird>& Bird : Flock.Birds)
		{
			if (Bird.IsValid())
			{
				Bird->Destroy();
			}
		}
	}
	Flocks.Reset();
}

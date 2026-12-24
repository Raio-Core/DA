// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "VillageHealth/DAVillageTellAnchor.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "GameFramework/RotatingMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Particles/ParticleSystemComponent.h"
#include "Settlements/DASettlement.h"
#include "TimerManager.h"
#include "VillageHealth/DAVillageTellsSubsystem.h"

ADAVillageTellAnchor::ADAVillageTellAnchor()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ADAVillageTellAnchor::BeginPlay()
{
	Super::BeginPlay();
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	if (SettlementRegion.IsNone())
	{
		if (const ADASettlement* Nearest = ADASettlement::FindNearest(this, GetActorLocation()))
		{
			SettlementRegion = Nearest->GetRegion();
		}
	}
	if (UDAVillageTellsSubsystem* Tells = UDAVillageTellsSubsystem::Get(this))
	{
		Tells->RegisterAnchor(this);
	}
}

void ADAVillageTellAnchor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(TollTimer);
	if (UDAVillageTellsSubsystem* Tells = UDAVillageTellsSubsystem::Get(this))
	{
		Tells->UnregisterAnchor(this);
	}
	Super::EndPlay(EndPlayReason);
}

void ADAVillageTellAnchor::ApplyIntensity(float Value)
{
	const float Level = FMath::Clamp(Value, 0.f, 1.f);
	if (FMath::IsNearlyEqual(Level, Intensity, 0.005f))
	{
		return;
	}
	Intensity = Level;

	TInlineComponentArray<UFXSystemComponent*> Effects(this);
	for (UFXSystemComponent* Effect : Effects)
	{
		if (Level < ActiveThreshold)
		{
			Effect->Deactivate();
			continue;
		}
		if (!Effect->IsActive())
		{
			Effect->Activate();
		}
		Effect->SetFloatParameter(IntensityParameter, Level);
	}

	if (URotatingMovementComponent* Wheel = FindComponentByClass<URotatingMovementComponent>())
	{
		if (!bHaveBaseRotation)
		{
			BaseRotationRate = Wheel->RotationRate;
			bHaveBaseRotation = true;
		}
		Wheel->RotationRate = BaseRotationRate * Level;
	}

	OnIntensityChanged(Level);
}

void ADAVillageTellAnchor::Toll(int32 Count, float TollIntervalSeconds)
{
	if (TellKind != EDAVillageTellKind::Bell || Count <= 0)
	{
		return;
	}
	// A burst while one is still ringing adds to it rather than restarting it.
	const bool bRinging = TollsLeft > 0;
	TollsLeft += Count;
	if (bRinging)
	{
		return;
	}
	TollsPlayed = 0;
	PlayNextToll();
	if (TollsLeft > 0)
	{
		GetWorldTimerManager().SetTimer(TollTimer, this, &ADAVillageTellAnchor::PlayNextToll, FMath::Max(0.5f, TollIntervalSeconds), true);
	}
}

void ADAVillageTellAnchor::PlayNextToll()
{
	if (TollsLeft <= 0)
	{
		GetWorldTimerManager().ClearTimer(TollTimer);
		return;
	}
	--TollsLeft;
	++TollsPlayed;
	if (TollSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, TollSound, GetActorLocation(), 1.f, 1.f, 0.f, TollAttenuation);
	}
	OnBellToll(TollsPlayed);
	if (TollsLeft <= 0)
	{
		GetWorldTimerManager().ClearTimer(TollTimer);
	}
}

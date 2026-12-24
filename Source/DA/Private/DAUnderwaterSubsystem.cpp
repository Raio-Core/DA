// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUnderwaterSubsystem.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PostProcessComponent.h"
#include "DASkySettings.h"
#include "Engine/World.h"
#include "GameFramework/PhysicsVolume.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "World/DAWorldEnvironment.h"

bool UDAUnderwaterSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && !IsRunningDedicatedServer() && Super::ShouldCreateSubsystem(Outer);
}

TStatId UDAUnderwaterSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UDAUnderwaterSubsystem, STATGROUP_Tickables);
}

APhysicsVolume* UDAUnderwaterSubsystem::FindWater(const UWorld& World, const FVector& Point)
{
	for (FConstPhysicsVolumeIterator It = World.GetNonDefaultPhysicsVolumeIterator(); It; ++It)
	{
		APhysicsVolume* Volume = It->Get();
		// The box is a cheap test that leaves out nearly every volume; the exact one matters where a volume is turned.
		if (Volume && Volume->bWaterVolume && Volume->GetBounds().GetBox().IsInsideOrOn(Point) && Volume->EncompassesPoint(Point))
		{
			return Volume;
		}
	}
	return nullptr;
}

bool UDAUnderwaterSubsystem::IsSea(double SurfaceHeight)
{
	// Every lake stands at least 1.5 m above the sea; a river is only this low where it runs out into it.
	constexpr double SeaLevel = 0.0;
	constexpr double Slack = 50.0;
	return SurfaceHeight < SeaLevel + Slack;
}

void UDAUnderwaterSubsystem::Build()
{
	bBuilt = true;
	UMaterialInterface* Parent = GetDefault<UDASkySettings>()->UnderwaterMaterial.LoadSynchronous();
	if (!Parent)
	{
		return;
	}
	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	AActor* Holder = GetWorld()->SpawnActor<AActor>(Params);
	if (!Holder)
	{
		return;
	}
	Material = UMaterialInstanceDynamic::Create(Parent, this);
	Murk = NewObject<UPostProcessComponent>(Holder);
	Murk->bUnbound = true;
	Murk->bEnabled = false;
	Murk->Priority = 100.f;
	Murk->Settings.AddBlendable(Material, 1.f);
	Holder->SetRootComponent(Murk);
	Murk->RegisterComponent();
}

void UDAUnderwaterSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	const UWorld* World = GetWorld();
	const APlayerController* Player = World->GetFirstPlayerController();
	if (!Player || !Player->IsLocalController() || !Player->PlayerCameraManager)
	{
		return;
	}
	const FVector Eye = Player->PlayerCameraManager->GetCameraLocation();
	const APhysicsVolume* Last = Under.Get();
	if (!Last || !Last->EncompassesPoint(Eye))
	{
		Under = FindWater(*World, Eye);
	}
	if (Under.IsValid() && !bBuilt)
	{
		Build();
	}
	if (!Murk)
	{
		return;
	}
	Murk->bEnabled = Under.IsValid();
	if (Murk->bEnabled)
	{
		const UDAWorldEnvironmentSubsystem* Subsystem = UDAWorldEnvironmentSubsystem::Get(this);
		const ADAWorldEnvironment* Environment = Subsystem ? Subsystem->GetEnvironment() : nullptr;
		Material->SetScalarParameterValue(TEXT("Daylight"), Environment ? Environment->GetSkyState().Daylight : 1.f);
		Material->SetScalarParameterValue(TEXT("Sea"), IsSea(Under->GetBounds().GetBox().Max.Z) ? 1.f : 0.f);
	}
}

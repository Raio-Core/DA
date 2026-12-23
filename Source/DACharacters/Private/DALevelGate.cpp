// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DALevelGate.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/Controller.h"

ADALevelGate::ADALevelGate()
{
	bReplicates = false; // Only the server needs to act on it.
	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	Box->SetBoxExtent(FVector(200.f, 400.f, 300.f));
	Box->SetCollisionProfileName(TEXT("OverlapOnlyPawn"));
	Box->SetGenerateOverlapEvents(true);
	SetRootComponent(Box);
}

void ADALevelGate::BeginPlay()
{
	Super::BeginPlay();
	if (const UWorld* World = GetWorld())
	{
		ArmedAtSeconds = World->GetTimeSeconds() + ArmDelaySeconds;
	}
	if (HasAuthority())
	{
		Box->OnComponentBeginOverlap.AddDynamic(this, &ADALevelGate::OnBoxBeginOverlap);
	}
}

void ADALevelGate::OnBoxBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	UWorld* World = GetWorld();
	const ACharacter* Character = Cast<ACharacter>(OtherActor);
	// Only a player's character opens the gate, never an NPC or enemy wandering through.
	if (!World || bTriggered || !HasAuthority() || !Character || !Character->IsPlayerControlled() || World->GetTimeSeconds() < ArmedAtSeconds)
	{
		return;
	}
	if (DestinationLevel.IsNull())
	{
		UE_LOG(LogTemp, Warning, TEXT("%s has no destination level."), *GetName());
		return;
	}
	// ServerTravel takes a package path ("/Game/DarkAge/Maps/Lvl_Hollow"). If travel can't start (the map isn't
	// packaged, travel already under way), stay armed so the gate works on the next try instead of going dead.
	bTriggered = World->ServerTravel(DestinationLevel.GetLongPackageName());
	if (!bTriggered)
	{
		UE_LOG(LogTemp, Error, TEXT("%s could not travel to %s. Is the map in the packaged maps list?"), *GetName(), *DestinationLevel.GetLongPackageName());
	}
}

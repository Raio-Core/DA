// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Forensics/DATrailSign.h"
#include "Components/SceneComponent.h"
#include "Net/UnrealNetwork.h"

ADATrailSign::ADATrailSign(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	bOnlyRelevantToOwner = true;
	SetNetUpdateFrequency(1.f);
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ADATrailSign::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(ADATrailSign, Step, COND_InitialOnly);
}

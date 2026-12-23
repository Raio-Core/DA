// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Settlements/DAJobBoard.h"
#include "Components/StaticMeshComponent.h"
#include "DAQuestComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"
#include "Settlements/DASettlement.h"
#include "UObject/ConstructorHelpers.h"

ADAJobBoard::ADAJobBoard()
{
	PrimaryActorTick.bCanEverTick = false;
	// Usually placed in the level, but one the server makes at runtime must exist on clients too. Nothing changes after
	// spawn, so it sleeps after the first send.
	bReplicates = true;
	NetDormancy = DORM_Initial;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	// An engine shape until a Blueprint gives it a real mesh, so it is visible and the interaction prompt can find it.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaceholderMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (PlaceholderMesh.Succeeded())
	{
		Mesh->SetStaticMesh(PlaceholderMesh.Object);
	}
}

void ADAJobBoard::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADAJobBoard, Region);
}

FName ADAJobBoard::GetBoardRegion() const
{
	if (!Region.IsNone())
	{
		return Region;
	}
	const ADASettlement* Settlement = ADASettlement::FindNearest(this, GetActorLocation());
	return Settlement ? Settlement->GetRegion() : NAME_None;
}

FText ADAJobBoard::GetInteractionPrompt(const APawn* Interactor) const
{
	return NSLOCTEXT("DALivelihoods", "JobBoardPrompt", "Read the job board");
}

void ADAJobBoard::OnInteractLocal(APawn* Interactor)
{
	const APlayerState* PlayerState = Interactor ? Interactor->GetPlayerState() : nullptr;
	if (UDAQuestComponent* Quests = PlayerState ? PlayerState->FindComponentByClass<UDAQuestComponent>() : nullptr)
	{
		Quests->RequestBoard(GetBoardRegion());
	}
}

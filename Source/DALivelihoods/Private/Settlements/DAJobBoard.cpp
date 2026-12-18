// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Settlements/DAJobBoard.h"
#include "Components/StaticMeshComponent.h"
#include "DAQuestComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "Settlements/DASettlement.h"

ADAJobBoard::ADAJobBoard()
{
	PrimaryActorTick.bCanEverTick = false;
	// Placed in the level on every machine; nothing about it changes at runtime, so it does not replicate.
	bReplicates = false;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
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

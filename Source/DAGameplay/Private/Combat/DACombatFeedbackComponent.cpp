// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Combat/DACombatFeedbackComponent.h"
#include "Combat/DACombatFeedbackSubsystem.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"

UDACombatFeedbackComponent::UDACombatFeedbackComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UDACombatFeedbackComponent::ClientHitFeedback_Implementation(const FDAHitFeedback& Hit)
{
	const UWorld* World = GetWorld();
	const APlayerState* PlayerState = Cast<APlayerState>(GetOwner());
	APlayerController* Player = PlayerState ? PlayerState->GetPlayerController() : nullptr;
	UDACombatFeedbackSubsystem* Feedback = World ? World->GetSubsystem<UDACombatFeedbackSubsystem>() : nullptr;
	if (Feedback && Player && Player->IsLocalController())
	{
		Feedback->Play(Hit, *Player);
	}
}

// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Interaction/DAServerInteraction.h"
#include "AbilitySystemComponent.h"
#include "DAGameplay.h"
#include "DAGameplayTags.h"
#include "DAPlayerState.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"

FDAOnServerInteractedNative UDAInteractionComponent::OnServerInteractedNative;

UDAInteractionComponent::UDAInteractionComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

UDAInteractionComponent* UDAInteractionComponent::FindFor(const APawn* Interactor)
{
	const APlayerState* PlayerState = Interactor ? Interactor->GetPlayerState() : nullptr;
	return PlayerState ? PlayerState->FindComponentByClass<UDAInteractionComponent>() : nullptr;
}

void UDAInteractionComponent::RequestInteract(AActor* Target)
{
	if (GetOwner() && GetOwner()->HasAuthority())
	{
		const EDAInteractResult Result = ServerTryInteract(Target);
		OnInteractResult.Broadcast(Target, Result);
		return;
	}
	Server_Interact(Target);
}

void UDAInteractionComponent::Server_Interact_Implementation(AActor* Target)
{
	Client_InteractResult(Target, ServerTryInteract(Target));
}

void UDAInteractionComponent::Client_InteractResult_Implementation(AActor* Target, EDAInteractResult Result)
{
	OnInteractResult.Broadcast(Target, Result);
}

void UDAInteractionComponent::ServerNotify(const FText& Text, bool bBad)
{
	if (GetOwner() && GetOwner()->HasAuthority() && !Text.IsEmpty())
	{
		Client_Notice(Text, bBad);
	}
}

void UDAInteractionComponent::Client_Notice_Implementation(const FText& Text, bool bBad)
{
	OnNotice.Broadcast(Text, bBad);
}

EDAInteractResult UDAInteractionComponent::ServerTryInteract(AActor* Target)
{
	ADAPlayerState* Player = Cast<ADAPlayerState>(GetOwner());
	const UWorld* World = GetWorld();
	if (!Player || !World || !Player->HasAuthority())
	{
		return EDAInteractResult::InvalidTarget;
	}

	const double Now = World->GetTimeSeconds();
	if (Now - LastRequestTime < MinRequestInterval)
	{
		return EDAInteractResult::TooFrequent;
	}
	LastRequestTime = Now;

	IDAServerInteractable* Interactable = Cast<IDAServerInteractable>(Target);
	if (!IsValid(Target) || !Interactable)
	{
		return EDAInteractResult::InvalidTarget;
	}

	APawn* Pawn = Player->GetPawn();
	const UAbilitySystemComponent* ASC = Player->GetAbilitySystemComponent();
	if (!Pawn || (ASC && (ASC->HasMatchingGameplayTag(DAGameplayTags::State_Dead) || ASC->HasMatchingGameplayTag(DAGameplayTags::State_Downed))))
	{
		return EDAInteractResult::NotAlive;
	}

	// Distance from the pawn the server simulates, never from anything the client reports.
	if (FVector::Dist(Pawn->GetActorLocation(), Target->GetActorLocation()) > Interactable->GetServerInteractRange())
	{
		return EDAInteractResult::OutOfRange;
	}

	const EDAInteractResult Result = Interactable->ServerInteract(*Player, *Pawn);
	UE_LOG(LogDAGameplay, Verbose, TEXT("%s used %s: %s"), *Player->GetPlayerName(), *Target->GetName(), *UEnum::GetValueAsString(Result));
	OnServerInteractedNative.Broadcast(*Player, *Target, Result);
	return Result;
}

// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Interaction/DAServerInteraction.h"
#include "AbilitySystemComponent.h"
#include "DAGameplay.h"
#include "DAGameplayTags.h"
#include "DAPlayerState.h"
#include "Dice/DADndWorldInteractions.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Items/DAInventoryComponent.h"
#include "World/DADowsing.h"
#include "World/DADowsingSubsystem.h"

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

void UDAInteractionComponent::RequestSteal(AActor* Target)
{
	if (GetOwner() && GetOwner()->HasAuthority())
	{
		const EDAInteractResult Result = ServerTrySteal(Target);
		OnInteractResult.Broadcast(Target, Result);
		return;
	}
	Server_Steal(Target);
}

void UDAInteractionComponent::Server_Steal_Implementation(AActor* Target)
{
	Client_InteractResult(Target, ServerTrySteal(Target));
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

APawn* UDAInteractionComponent::GetLivingPawn() const
{
	const ADAPlayerState* Player = Cast<ADAPlayerState>(GetOwner());
	const UAbilitySystemComponent* ASC = Player ? Player->GetAbilitySystemComponent() : nullptr;
	if (!Player || (ASC && (ASC->HasMatchingGameplayTag(DAGameplayTags::State_Dead) || ASC->HasMatchingGameplayTag(DAGameplayTags::State_Downed))))
	{
		return nullptr;
	}
	return Player->GetPawn();
}

void UDAInteractionComponent::RequestDowse()
{
	if (GetOwner() && GetOwner()->HasAuthority())
	{
		ServerTryDowse();
		return;
	}
	Server_Dowse();
}

void UDAInteractionComponent::Server_Dowse_Implementation()
{
	ServerTryDowse();
}

void UDAInteractionComponent::ServerTryDowse()
{
	ADAPlayerState* Player = Cast<ADAPlayerState>(GetOwner());
	const APawn* Pawn = GetLivingPawn();
	UDADowsingSubsystem* Dowsing = UDADowsingSubsystem::Get(this);
	const FDAWorldDiceRules& Rules = FDAWorldDiceRules::Get();
	if (!Player || !Pawn || !Dowsing || !Rules.bDowsing)
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now - LastDowseTime < Rules.DowsingCooldownSeconds)
	{
		// Asking is cheap to refuse, but don't let a held key fill the reliable channel.
		if (Now - LastRequestTime >= MinRequestInterval)
		{
			LastRequestTime = Now;
			ServerNotify(FText::Format(NSLOCTEXT("DarkAge", "DowseWait", "Steady your hands first ({0} s)."),
				FText::AsNumber(FMath::CeilToInt32(Rules.DowsingCooldownSeconds - (Now - LastDowseTime)))), true);
		}
		return;
	}
	const UDAInventoryComponent* Inventory = Player->GetInventoryComponent();
	if (!Rules.DowsingRodItemId.IsNone() && (!Inventory || Inventory->CountItem(Rules.DowsingRodItemId) < 1))
	{
		if (Now - LastRequestTime >= MinRequestInterval)
		{
			LastRequestTime = Now;
			ServerNotify(NSLOCTEXT("DarkAge", "DowseNoRod", "You need a dowsing rod."), true);
		}
		return;
	}
	LastDowseTime = Now;

	const FVector Here = Pawn->GetActorLocation();
	const TArray<FVector> Near = Dowsing->FindNear(Here, Rules.DowsingRangeCm);
	// One roll for the whole try: the better it is, the further the rod feels.
	const FDADiceRollResult Roll = UDADiceSubsystem::RollD20(FDASkillChecks::ModifierFor(*Player, TEXT("Skill_Mining")), Rules.DowsingNearDC,
		EDADiceRollMode::Normal, TEXT("DowsingRod"));
	const TArray<FDADowsingReading> Felt = FDADowsingLogic::Sweep(Here, Near, Roll, Rules);
	if (Felt.IsEmpty())
	{
		// The same words whether nothing is there or it was missed, so a poor roll gives nothing away.
		ServerNotify(FText::Format(NSLOCTEXT("DarkAge", "DowseNothing", "Dowsing: you roll {0}. The rod hangs still."), FText::AsNumber(Roll.Total)), true);
	}
	else
	{
		TArray<FText> Parts;
		for (const FDADowsingReading& Reading : Felt)
		{
			Parts.Add(FDADowsingLogic::Describe(Reading));
		}
		ServerNotify(FText::Format(NSLOCTEXT("DarkAge", "DowseFound", "Dowsing: you roll {0}. The rod pulls {1}."),
			FText::AsNumber(Roll.Total), FText::Join(NSLOCTEXT("DarkAge", "DowseJoin", "; "), Parts)));
	}
	if (!Near.IsEmpty())
	{
		FDASkillChecks::RecordTry(*Player, TEXT("Check.Dowse"), Rules.DowsingNearDC, !Felt.IsEmpty(), TEXT("Dowsing"));
	}
}

EDAInteractResult UDAInteractionComponent::ServerTryInteract(AActor* Target)
{
	return ServerTryUse(Target, false);
}

EDAInteractResult UDAInteractionComponent::ServerTrySteal(AActor* Target)
{
	return ServerTryUse(Target, true);
}

EDAInteractResult UDAInteractionComponent::ServerTryUse(AActor* Target, bool bSteal)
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

	APawn* Pawn = GetLivingPawn();
	if (!Pawn)
	{
		return EDAInteractResult::NotAlive;
	}

	// Distance from the pawn the server simulates, never from anything the client reports.
	if (FVector::Dist(Pawn->GetActorLocation(), Target->GetActorLocation()) > Interactable->GetServerInteractRange())
	{
		return EDAInteractResult::OutOfRange;
	}

	const EDAInteractResult Result = bSteal ? Interactable->ServerSteal(*Player, *Pawn) : Interactable->ServerInteract(*Player, *Pawn);
	UE_LOG(LogDAGameplay, Verbose, TEXT("%s %s %s: %s"), *Player->GetPlayerName(), bSteal ? TEXT("tried to steal from") : TEXT("used"), *Target->GetName(),
		*UEnum::GetValueAsString(Result));
	if (!bSteal)
	{
		// Listeners (the guide, quests) count uses; a theft is not a use.
		OnServerInteractedNative.Broadcast(*Player, *Target, Result);
	}
	return Result;
}

// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Guide/DAUIGuideSubsystem.h"

#include "DADialogue.h"
#include "DAUIUserPrefs.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Guide/DAGuideComponent.h"
#include "Guide/DAGuideSettings.h"
#include "Guide/DAUIGuideText.h"
#include "Loop/DALoopEvents.h"
#include "SimulationNpc/DANpcAttentionComponent.h"
#include "SimulationNpc/DASimulationNpc.h"

#define LOCTEXT_NAMESPACE "DAUIGuide"

bool UDAUIGuideSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	return Super::ShouldCreateSubsystem(Outer) && !IsRunningDedicatedServer() && !IsRunningCommandlet();
}

bool UDAUIGuideSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UDAUIGuideSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	WordsHandle = UDANpcAttentionComponent::OnChooseWordsNative.AddUObject(this, &UDAUIGuideSubsystem::HandleChooseWords);
	MerchantHandle = FDALoopClientEvents::OnOpenMerchant().AddUObject(this, &UDAUIGuideSubsystem::HandleMerchantOpened);
}

void UDAUIGuideSubsystem::Deinitialize()
{
	UDANpcAttentionComponent::OnChooseWordsNative.Remove(WordsHandle);
	FDALoopClientEvents::OnOpenMerchant().Remove(MerchantHandle);
	Super::Deinitialize();
}

UDAGuideComponent* UDAUIGuideSubsystem::FindGuide() const
{
	const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	const APlayerState* PlayerState = PC && PC->IsLocalController() ? PC->PlayerState.Get() : nullptr;
	return PlayerState ? PlayerState->FindComponentByClass<UDAGuideComponent>() : nullptr;
}

const UDAGuideComponent* UDAUIGuideSubsystem::FindActiveGuide() const
{
	const UDAGuideComponent* Guide = UDAUIUserPrefs::Get().bShowGuide ? FindGuide() : nullptr;
	return Guide && Guide->IsActive() && Guide->GetCurrentStep() != EDAGuideStep::Count ? Guide : nullptr;
}

bool UDAUIGuideSubsystem::GetView(FDAUIGuideView& OutView) const
{
	const UDAGuideComponent* Guide = FindActiveGuide();
	if (!Guide)
	{
		return false;
	}
	const EDAGuideStep Step = Guide->GetCurrentStep();
	FVector Place;
	const bool bHasPlace = Guide->GetPointer(Place);
	OutView.Title = DAUIGuideText::StepTitle(Step);
	OutView.Detail = DAUIGuideText::StepHint(Step, bHasPlace);
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (const APawn* Pawn = PC ? PC->GetPawn() : nullptr; Pawn && bHasPlace)
	{
		OutView.Detail = FText::Format(LOCTEXT("DetailWay", "{0}\nNearest: {1}"), OutView.Detail, DAUIGuideText::Way(Pawn->GetActorLocation(), Place));
	}
	FDAGuideLogic::CountSteps(Guide->GetProgress(), GetDefault<UDAGuideSettings>()->bAskForHomeland, OutView.Done, OutView.Total);
	return true;
}

bool UDAUIGuideSubsystem::TakeFinished()
{
	const UDAGuideComponent* Guide = FindGuide();
	if (!Guide || !Guide->IsActive())
	{
		return false;
	}
	const bool bFinished = Guide->GetCurrentStep() == EDAGuideStep::Count;
	const bool bJustFinished = bFinished && bSawUnfinished;
	bSawUnfinished = !bFinished;
	return bJustFinished && UDAUIUserPrefs::Get().bShowGuide;
}

FText UDAUIGuideSubsystem::MakeHint(const ADASimulationNpc* Npc)
{
	const UDAGuideComponent* Guide = FindActiveGuide();
	if (!Guide)
	{
		return FText::GetEmpty();
	}
	const EDAGuideStep Step = Guide->GetCurrentStep();
	if (Step == EDAGuideStep::Shopkeeper && Npc && Npc->KeepsShop())
	{
		return FText::GetEmpty(); // A shopkeeper doesn't send people looking for a shopkeeper.
	}
	FText Where;
	FVector Place;
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (const APawn* Pawn = PC ? PC->GetPawn() : nullptr; Pawn && Guide->GetPointer(Place))
	{
		Where = DAUIGuideText::Way(Pawn->GetActorLocation(), Place);
	}
	return DAUIGuideText::NpcLineWithWay(Step, HintCount++, Where);
}

void UDAUIGuideSubsystem::AddDialogueHint(FDADialogueResult& Dialogue, const ADASimulationNpc* Npc)
{
	DAUIGuideText::AddHint(Dialogue, MakeHint(Npc));
}

void UDAUIGuideSubsystem::HandleChooseWords(const ADASimulationNpc& Npc, EDANpcGreeting Greeting, const APlayerState* Player, FText& Words)
{
	const UWorld* World = GetWorld();
	const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	if (!PC || !Player || Npc.GetWorld() != World || PC->PlayerState.Get() != Player || !DAUIGuideText::WouldHelp(Greeting)
		|| World->GetTimeSeconds() < NextPasserByHint)
	{
		return;
	}
	const FText Hint = MakeHint(&Npc);
	if (!Hint.IsEmpty())
	{
		Words = Hint;
		NextPasserByHint = World->GetTimeSeconds() + GetDefault<UDAGuideSettings>()->PasserByHintSeconds;
	}
}

void UDAUIGuideSubsystem::HandleMerchantOpened(AActor* Target, APawn* Interactor)
{
	// Several PIE worlds share the event; only act for our own local player.
	const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (!Target || Target->GetWorld() != GetWorld() || !PC || !Interactor || Interactor != PC->GetPawn())
	{
		return;
	}
	if (UDAGuideComponent* Guide = FindGuide())
	{
		Guide->RequestNoteShopVisit(Target);
	}
}

#undef LOCTEXT_NAMESPACE

// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Guide/DAGuideComponent.h"
#include "DALivelihoods.h"
#include "DAPlayerState.h"
#include "GameFramework/Pawn.h"
#include "Guide/DAGuideSettings.h"
#include "Items/DAInventoryComponent.h"
#include "Merchant/DAShopperComponent.h"
#include "Net/UnrealNetwork.h"
#include "Persistence/DAPersistenceSubsystem.h"

UDAGuideComponent::UDAGuideComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UDAGuideComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UDAGuideComponent, Progress, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UDAGuideComponent, Events, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UDAGuideComponent, Unreachable, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UDAGuideComponent, bGuiding, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UDAGuideComponent, bHasPointer, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UDAGuideComponent, Pointer, COND_OwnerOnly);
}

EDAGuideStep UDAGuideComponent::GetCurrentStep() const
{
	return FDAGuideLogic::CurrentStep(Progress, GetDefault<UDAGuideSettings>()->bAskForHomeland);
}

bool UDAGuideComponent::GetPointer(FVector& OutLocation) const
{
	OutLocation = Pointer;
	return bHasPointer;
}

void UDAGuideComponent::RequestNoteShopVisit(AActor* Merchant)
{
	if (Merchant && bGuiding && !FDAGuideLogic::IsDone(Progress, EDAGuideStep::Shopkeeper))
	{
		Server_NoteShopVisit(Merchant);
	}
}

void UDAGuideComponent::Server_NoteShopVisit_Implementation(AActor* Merchant)
{
	if (FDAGuideLogic::IsDone(Progress, EDAGuideStep::Shopkeeper))
	{
		return;
	}
	const ADAPlayerState* Player = Cast<ADAPlayerState>(GetOwner());
	const APawn* Pawn = Player ? Player->GetPawn() : nullptr;
	const IDAMerchantTrader* Trader = Cast<IDAMerchantTrader>(Merchant);
	if (Pawn && Trader && IsValid(Merchant) && Merchant->GetWorld() == GetWorld()
		&& FVector::Dist(Pawn->GetActorLocation(), Merchant->GetActorLocation()) <= Trader->GetServerTradeRange())
	{
		ServerMarkDone(EDAGuideStep::Shopkeeper);
	}
}

void UDAGuideComponent::ServerStart(ADAPlayerState& Player)
{
	if (UDAInventoryComponent* Inventory = Player.GetInventoryComponent())
	{
		Inventory->OnCraftFinished.AddUniqueDynamic(this, &UDAGuideComponent::HandleCraftFinished);
	}
}

void UDAGuideComponent::HandleCraftFinished(FName RecipeId, EDAInventoryResult Result)
{
	if (Result == EDAInventoryResult::Success)
	{
		ServerMarkDone(EDAGuideStep::Craft);
		ServerNoteEvent(EDAGuideEvent::Crafted);
	}
}

void UDAGuideComponent::ServerRestore(uint8 SavedProgress, uint16 SavedEvents)
{
	Progress |= FDAGuideLogic::Sanitize(SavedProgress);
	Events |= FDAGuideHints::Sanitize(SavedEvents);
}

void UDAGuideComponent::ServerNoteEvent(EDAGuideEvent Event)
{
	const UDAGuideSettings* Settings = GetDefault<UDAGuideSettings>();
	const AActor* OwnerActor = GetOwner();
	if (!Settings->bEnabled || !Settings->bEventHints || !OwnerActor || !OwnerActor->HasAuthority() || Event >= EDAGuideEvent::Count
		|| FDAGuideHints::Has(Events, Event))
	{
		return;
	}
	// Before the save has loaded, the record is empty and everything would look like the first time. bGuiding comes a check
	// later than the component, so the client has the component by the time it is called.
	if (!bGuiding || !UDAPersistenceSubsystem::IsPlayerReadyToTrade(Cast<APlayerState>(OwnerActor)))
	{
		return;
	}
	Events |= FDAGuideHints::Bit(Event);
	Client_EventHappened(Event);
	UE_LOG(LogDALivelihoods, Verbose, TEXT("Guide: first %s for %s"), *UEnum::GetValueAsString(Event), *GetNameSafe(OwnerActor));
}

void UDAGuideComponent::Client_EventHappened_Implementation(EDAGuideEvent Event)
{
	NewEvents.Add(Event);
}

TArray<EDAGuideEvent> UDAGuideComponent::TakeNewEvents()
{
	TArray<EDAGuideEvent> Taken = MoveTemp(NewEvents);
	NewEvents.Reset();
	return Taken;
}

void UDAGuideComponent::ServerMarkDone(EDAGuideStep Step)
{
	const AActor* OwnerActor = GetOwner();
	if (!OwnerActor || !OwnerActor->HasAuthority() || FDAGuideLogic::IsDone(Progress, Step))
	{
		return;
	}
	const EDAGuideStep Before = GetCurrentStep();
	Progress = FDAGuideLogic::WithDone(Progress, Step);
	if (GetCurrentStep() != Before)
	{
		// The old step's pointer must not be shown under the new step; the next check finds the new one.
		bHasPointer = false;
	}
	UE_LOG(LogDALivelihoods, Verbose, TEXT("Guide: %s did step %s"), *GetNameSafe(OwnerActor), *UEnum::GetValueAsString(Step));
}

void UDAGuideComponent::ServerSetPointer(const TOptional<FVector>& Location)
{
	bHasPointer = Location.IsSet();
	if (bHasPointer)
	{
		Pointer = Location.GetValue();
	}
}

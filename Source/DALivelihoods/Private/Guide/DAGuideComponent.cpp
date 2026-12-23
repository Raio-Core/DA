// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Guide/DAGuideComponent.h"
#include "DALivelihoods.h"
#include "DAPlayerState.h"
#include "GameFramework/Pawn.h"
#include "Guide/DAGuideSettings.h"
#include "Items/DAInventoryComponent.h"
#include "Merchant/DAShopperComponent.h"
#include "Net/UnrealNetwork.h"

UDAGuideComponent::UDAGuideComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UDAGuideComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UDAGuideComponent, Progress, COND_OwnerOnly);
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
	}
}

void UDAGuideComponent::ServerRestore(uint8 SavedProgress)
{
	Progress |= FDAGuideLogic::Sanitize(SavedProgress);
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

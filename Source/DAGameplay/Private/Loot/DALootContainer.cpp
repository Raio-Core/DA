// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Loot/DALootContainer.h"
#include "Loop/DALoopEvents.h"
#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "DAAbilitySystemComponent.h"
#include "DAGameplay.h"
#include "DAGameplayTags.h"
#include "DAPlayerState.h"
#include "Engine/World.h"
#include "Forensics/DADeathSiteSubsystem.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "Items/DAInventoryComponent.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Loot/DADeathDrop.h"
#include "Misc/DateTime.h"
#include "Net/UnrealNetwork.h"
#include "Infamy/DAInfamySubsystem.h"
#include "Parties/DAPartySubsystem.h"
#include "Zones/DAZoneRiskSubsystem.h"

ADALootContainer::ADALootContainer(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetNetUpdateFrequency(10.f);
	// Relevant to players nearby only, like any dropped object.
	SetNetCullDistanceSquared(FMath::Square(5000.f));

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	// Something for the interaction prompt's visibility sweep to hit, even with no mesh. Blocks nothing else.
	InteractShape = CreateDefaultSubobject<USphereComponent>(TEXT("InteractShape"));
	InteractShape->SetupAttachment(RootComponent);
	InteractShape->InitSphereRadius(60.f);
	InteractShape->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractShape->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractShape->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	InteractShape->SetCanEverAffectNavigation(false);
}

void ADALootContainer::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ADALootContainer, Contents);
	DOREPLIFETIME_CONDITION(ADALootContainer, Tier, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(ADALootContainer, ExclusiveUntilServerTime, COND_InitialOnly);
}

void ADALootContainer::InitializeLoot(TConstArrayView<FDADroppedStack> Drops, ADAPlayerState* InVictim, ADAPlayerState* InKiller,
	EDAZoneRiskTier InTier, const FDADeathDropRules& Rules)
{
	if (!HasAuthority() || bLootInitialized)
	{
		return;
	}
	bLootInitialized = true;

	// One slot per dropped stack, so stacks never merge or exceed what they were in the bag.
	// A container is capped at MaxSlotCount; past that (a full 512-slot bag plus gear) extra stacks join a slot holding
	// the same item, equally worn, which is safe because taking a slot re-stacks it in the looter's bag.
	Contents.Initialize(FMath::Min(Drops.Num(), FDAInventory::MaxSlotCount), 0.f);
	for (int32 Index = 0; Index < Drops.Num(); ++Index)
	{
		const FDADroppedStack& Drop = Drops[Index];
		if (Index < Contents.NumSlots())
		{
			Contents.Slots[Index] = FDAInventorySlot(Drop.ItemId, Drop.Count, Drop.Wear);
			Contents.Slots[Index].Provenance = Drop.Provenance;
			continue;
		}
		FDAInventorySlot* Same = Contents.Slots.FindByPredicate([&Drop](const FDAInventorySlot& Slot) { return Slot.ItemId == Drop.ItemId && Slot.Wear == Drop.Wear; });
		if (Same && Same->Count <= MAX_int32 - Drop.Count)
		{
			Same->Count += Drop.Count;
			Same->Provenance.Reset(); // A shared slot has no one maker. Losing a mark beats losing the item.
		}
		else
		{
			UE_LOG(LogDAGameplay, Error, TEXT("%s has no room for %s x%d; it is lost"), *GetName(), *Drop.ItemId.ToString(), Drop.Count);
		}
	}

	Tier = InTier;
	Victim = InVictim;
	VictimName = InVictim ? InVictim->GetPlayerName() : FString();
	Killer = InKiller;
	ExclusiveUntilServerTime = GetServerNow() + FMath::Max(0.f, Rules.ExclusiveLootSeconds);
	// AActor::BeginPlay calls SetLifeSpan(InitialLifeSpan), so before a deferred spawn finishes set InitialLifeSpan instead.
	const float LifeSpan = FMath::Max(10.f, Rules.ContainerLifetimeSeconds);
	if (HasActorBegunPlay())
	{
		SetLifeSpan(LifeSpan);
	}
	else
	{
		InitialLifeSpan = LifeSpan;
	}
}

bool ADALootContainer::IsEmpty() const
{
	for (const FDAInventorySlot& Slot : Contents.Slots)
	{
		if (!Slot.IsEmpty())
		{
			return false;
		}
	}
	return true;
}

double ADALootContainer::GetServerNow() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return 0.0;
	}
	const AGameStateBase* GameState = World->GetGameState();
	return GameState ? GameState->GetServerWorldTimeSeconds() : World->GetTimeSeconds();
}

EDALootResult ADALootContainer::CheckAccess(const ADAPlayerState* Looter) const
{
	if (!HasAuthority())
	{
		return EDALootResult::NoAuthority;
	}

	FDALootAccessContext Context;
	Context.bContainerExists = IsValid(this) && bLootInitialized;
	Context.MaxRange = LootRange;
	Context.Now = GetServerNow();
	Context.ExclusiveUntil = ExclusiveUntilServerTime;

	if (Looter)
	{
		const APawn* Body = Looter->GetPawn();
		Context.bLooterHasBody = IsValid(Body);
		if (Context.bLooterHasBody)
		{
			Context.DistanceSquared = FVector::DistSquared(Body->GetActorLocation(), GetActorLocation());
		}
		const UDAAbilitySystemComponent* ASC = Looter->GetDAAbilitySystemComponent();
		Context.bLooterAlive = ASC && !ASC->HasMatchingGameplayTag(DAGameplayTags::State_Dead);
		Context.bLooterIsVictim = Victim.IsValid() && Victim.Get() == Looter;
		Context.bLooterIsKiller = Killer.IsValid() && Killer.Get() == Looter;
		if (!Context.bLooterIsKiller && Killer.IsValid())
		{
			const UDAPartySubsystem* Parties = UDAPartySubsystem::Get(this);
			Context.bLooterSharesKillerWindow = Parties && Parties->SharesLootWindow(Killer.Get(), Looter);
		}
	}
	return FDALootRules::CheckAccess(Context);
}

EDALootResult ADALootContainer::ServerTakeSlot(ADAPlayerState* Looter, int32 SlotIndex)
{
	const EDALootResult Access = CheckAccess(Looter);
	if (Access != EDALootResult::Success)
	{
		return Access;
	}
	UDAInventoryComponent* Inventory = Looter->GetInventoryComponent();
	const FDAItemCatalog* Catalog = UDAItemCatalogSubsystem::Get(this);
	if (!Inventory || !Catalog)
	{
		return EDALootResult::NotEnoughSpace;
	}

	FDAInventory WorkingContents = Contents;
	FDAInventory WorkingLooter = Inventory->GetInventory();
	const EDALootResult Result = FDALootRules::TakeSlot(*Catalog, WorkingContents, WorkingLooter, SlotIndex, MakePlunderEvent(*Looter));
	if (Result != EDALootResult::Success)
	{
		return Result;
	}
	// The looter's side first: if it is refused nothing has changed anywhere.
	if (Inventory->CommitServerInventory(WorkingLooter) != EDAInventoryResult::Success)
	{
		return EDALootResult::NotEnoughSpace;
	}
	UE_LOG(LogDAGameplay, Log, TEXT("%s looted %s x%d from %s"), *GetNameSafe(Looter),
		*Contents.Slots[SlotIndex].ItemId.ToString(), Contents.Slots[SlotIndex].Count, *GetName());
	NoteRemainsFound(Looter, 1);
	CommitContents(WorkingContents);
	return EDALootResult::Success;
}

EDALootResult ADALootContainer::ServerTakeAll(ADAPlayerState* Looter)
{
	const EDALootResult Access = CheckAccess(Looter);
	if (Access != EDALootResult::Success)
	{
		return Access;
	}
	UDAInventoryComponent* Inventory = Looter->GetInventoryComponent();
	const FDAItemCatalog* Catalog = UDAItemCatalogSubsystem::Get(this);
	if (!Inventory || !Catalog)
	{
		return EDALootResult::NotEnoughSpace;
	}

	FDAInventory WorkingContents = Contents;
	FDAInventory WorkingLooter = Inventory->GetInventory();
	int32 StacksTaken = 0;
	const EDALootResult Result = FDALootRules::TakeAll(*Catalog, WorkingContents, WorkingLooter, &StacksTaken, MakePlunderEvent(*Looter));
	if (Result != EDALootResult::Success)
	{
		return Result;
	}
	if (Inventory->CommitServerInventory(WorkingLooter) != EDAInventoryResult::Success)
	{
		return EDALootResult::NotEnoughSpace;
	}
	UE_LOG(LogDAGameplay, Log, TEXT("%s looted %d stacks from %s"), *GetNameSafe(Looter), StacksTaken, *GetName());
	NoteRemainsFound(Looter, StacksTaken);
	CommitContents(WorkingContents);
	return EDALootResult::Success;
}

FDAProvenanceEvent ADALootContainer::MakePlunderEvent(const ADAPlayerState& Looter) const
{
	FDAProvenanceEvent Event;
	const FString LooterName = Looter.GetPlayerName();
	// Names, not player states: someone who logged out and back in is still taking back their own.
	if (!FDAMakersMarkRules::Get().bRecordPlunder || LooterName.Equals(VictimName, ESearchCase::IgnoreCase))
	{
		return Event;
	}
	const UDAZoneRiskSubsystem* Zones = UDAZoneRiskSubsystem::Get(this);
	Event.Kind = EDAProvenanceEventKind::TakenFromFallen;
	Event.ActorName = LooterName;
	Event.SubjectName = VictimName;
	Event.Where = Zones ? Zones->GetSettlementAt(GetActorLocation()) : FName();
	Event.AtUnixSeconds = FDateTime::UtcNow().ToUnixTimestamp();
	return Event;
}

void ADALootContainer::CommitContents(const FDAInventory& Updated)
{
	check(Updated.NumSlots() == Contents.NumSlots());
	Contents = Updated;
	OnContentsChanged.Broadcast();
	if (IsEmpty())
	{
		Destroy();
	}
}

void ADALootContainer::LifeSpanExpired()
{
	if (HasAuthority() && !IsEmpty())
	{
		UE_LOG(LogDAGameplay, Log, TEXT("%s expired with items still inside; they are gone"), *GetName());
	}
	Super::LifeSpanExpired();
}

void ADALootContainer::OnRep_Contents()
{
	OnContentsChanged.Broadcast();
}

FText ADALootContainer::GetInteractionPrompt(const APawn* Interactor) const
{
	return IsEmpty() ? FText::GetEmpty() : NSLOCTEXT("DALootContainer", "Prompt", "Search the remains");
}

void ADALootContainer::OnInteractLocal(APawn* Interactor)
{
	FDALoopClientEvents::OnOpenLoot().Broadcast(this, Interactor);
}

void ADALootContainer::NoteRemainsFound(const ADAPlayerState* Looter, int32 StacksTaken) const
{
	// Someone else going through the remains is how an unseen killing comes to light. The infamy subsystem leaves out
	// the victim, the killer and the killer's side; a killer who strips the body leaves nothing for anyone to find.
	if (UDAInfamySubsystem* Infamy = UDAInfamySubsystem::Get(this))
	{
		Infamy->ReportRemainsFound(Looter, Victim.Get());
		// Going through someone else's remains inside a town is theft (the subsystem exempts both sides).
		Infamy->NoteRemainsTaken(Looter, Victim.Get(), Killer.Get(), GetActorLocation(), StacksTaken);
	}
}

EDAInteractResult ADALootContainer::ServerInteract(ADAPlayerState& Player, APawn& Pawn)
{
	UDADeathSiteSubsystem* Sites = UDADeathSiteSubsystem::Get(this);
	return Sites ? Sites->ServerInspect(Player, *this) : EDAInteractResult::NotAvailable;
}

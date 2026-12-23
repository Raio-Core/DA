// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "World/DATreasureSite.h"

#include "Components/StaticMeshComponent.h"
#include "DAGameplay.h"
#include "DAPlayerState.h"
#include "Dice/DADndWorldInteractions.h"
#include "Engine/World.h"
#include "Items/DAInventory.h"
#include "Items/DAInventoryComponent.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Items/DAItemDefinition.h"
#include "Math/RandomStream.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "World/DATreasureSubsystem.h"

ADATreasureSite::ADATreasureSite()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetNetUpdateFrequency(1.f);
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
}

void ADATreasureSite::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADATreasureSite, State);
}

FName ADATreasureSite::GetSiteId() const
{
	return SiteGuid.IsValid() ? FName(*(TEXT("Treasure_") + SiteGuid.ToString(EGuidFormats::Digits))) : NAME_None;
}

void ADATreasureSite::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	// Only when placed in the editor: one spawned while playing has no lasting place to save for.
	const UWorld* World = GetWorld();
	if (!SiteGuid.IsValid() && !IsTemplate() && World && !World->IsGameWorld())
	{
		SiteGuid = FGuid::NewGuid();
	}
}

#if WITH_EDITOR
void ADATreasureSite::PostDuplicate(EDuplicateMode::Type DuplicateMode)
{
	Super::PostDuplicate(DuplicateMode);
	// A copy pasted in the editor is a new site; a PIE copy of the level is the same site.
	if (DuplicateMode == EDuplicateMode::Normal)
	{
		SiteGuid = FGuid::NewGuid();
	}
}
#endif

void ADATreasureSite::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority())
	{
		if (UDATreasureSubsystem* Treasures = UDATreasureSubsystem::Get(this))
		{
			Treasures->RegisterSite(*this);
		}
	}
}

void ADATreasureSite::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UDATreasureSubsystem* Treasures = UDATreasureSubsystem::Get(this))
	{
		Treasures->UnregisterSite(*this);
	}
	GetWorldTimerManager().ClearTimer(RefillTimer);
	Super::EndPlay(EndPlayReason);
}

FText ADATreasureSite::GetInteractionPrompt(const APawn* Interactor) const
{
	switch (State)
	{
	case EDATreasureState::Closed:
		return FText::Format(NSLOCTEXT("DarkAge", "TreasureClosedPrompt", "{0} (needs {1} on the die and your skill)"), GetClosedPrompt(), FText::AsNumber(DifficultyClass));
	case EDATreasureState::Open:
		return GetOpenPrompt();
	default:
		return FText::GetEmpty();
	}
}

void ADATreasureSite::OnInteractLocal(APawn* Interactor)
{
	if (State == EDATreasureState::Empty)
	{
		return;
	}
	if (UDAInteractionComponent* Interaction = UDAInteractionComponent::FindFor(Interactor))
	{
		Interaction->RequestInteract(this);
	}
}

FDADiceRollResult ADATreasureSite::RollToOpen(int32 Modifier, FRandomStream& Stream, bool& bOutToolSpent) const
{
	bOutToolSpent = false;
	return UDADiceSubsystem::RollD20(Modifier, FMath::Max(1, DifficultyClass), EDADiceRollMode::Normal, TEXT("Treasure"), &Stream);
}

EDAInteractResult ADATreasureSite::ServerInteract(ADAPlayerState& Player, APawn& Pawn)
{
	const UWorld* World = GetWorld();
	UDAInventoryComponent* Inventory = Player.GetInventoryComponent();
	if (!HasAuthority() || !World || !Inventory)
	{
		return EDAInteractResult::InvalidTarget;
	}
	if (State == EDATreasureState::Empty)
	{
		return EDAInteractResult::NotAvailable;
	}
	if (State == EDATreasureState::Open)
	{
		return GiveContents(Player);
	}

	const double Now = World->GetTimeSeconds();
	if (const double* Last = LastAttemptByPlayer.Find(&Player); Last && Now - *Last < PerPlayerCooldownSeconds)
	{
		return EDAInteractResult::TooFrequent;
	}
	if (!RequiredItemId.IsNone() && Inventory->CountItem(RequiredItemId) < 1)
	{
		return EDAInteractResult::MissingRequirement;
	}
	LastAttemptByPlayer.Add(&Player, Now);

	++AttemptCounter;
	const uint64 Seed = (static_cast<uint64>(GetTypeHash(GetFName())) << 32) ^ (AttemptCounter * 0x9E3779B97F4A7C15ull) ^ static_cast<uint64>(GFrameCounter);
	FRandomStream Stream(static_cast<int32>(Seed ^ (Seed >> 32)));

	bool bToolSpent = false;
	const FDADiceRollResult Roll = RollToOpen(FDASkillChecks::ModifierFor(Player, SkillId), Stream, bToolSpent);
	if (bToolSpent && !RequiredItemId.IsNone())
	{
		Inventory->RemoveItem(RequiredItemId, 1);
	}
	FDASkillChecks::RecordTry(Player, TrainsActivity, DifficultyClass, Roll.bSuccess, GetFName());
	if (UDAInteractionComponent* Interaction = Player.GetInteractionComponent())
	{
		Interaction->ServerNotify(FDASkillChecks::DescribeRoll(GetCheckName(), Roll), !Roll.bSuccess);
	}
	if (!Roll.bSuccess)
	{
		return EDAInteractResult::CheckFailed;
	}

	Waiting.Reset();
	const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this);
	for (const FDAItemAmount& Item : FDATreasureLogic::RollContents(Contents, Stream))
	{
		const UDAItemDefinition* Definition = Catalog ? Catalog->FindItemDefinition(Item.GetItemId()) : nullptr;
		if (!Definition || Definition->bIsWeapon || Definition->ArmourClass != EDAArmourClass::None)
		{
			UE_LOG(LogDAGameplay, Warning, TEXT("%s: %s left out (%s)"), *GetName(), *Item.GetItemId().ToString(),
				Definition ? TEXT("weapons and armour are crafted, not found") : TEXT("no such item"));
			continue;
		}
		Waiting.Add(Item);
	}
	SetState(EDATreasureState::Open);
	return GiveContents(Player);
}

EDAInteractResult ADATreasureSite::GiveContents(ADAPlayerState& Player)
{
	if (!Waiting.IsEmpty())
	{
		const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this);
		UDAInventoryComponent* Inventory = Player.GetInventoryComponent();
		if (!Catalog || !Inventory)
		{
			return EDAInteractResult::InvalidTarget;
		}
		FDAInventory Updated = Inventory->GetInventory();
		if (Updated.Exchange(*Catalog, TArray<FDAItemAmount>(), Waiting) != EDAInventoryResult::Success
			|| Inventory->CommitServerInventory(Updated) != EDAInventoryResult::Success)
		{
			return EDAInteractResult::NoRoom;
		}
		Waiting.Reset();
	}

	SetState(EDATreasureState::Empty);
	if (UDATreasureSubsystem* Treasures = UDATreasureSubsystem::Get(this))
	{
		Treasures->NoteEmptied(*this, RefillSeconds);
	}
	if (RefillSeconds > 0.f)
	{
		GetWorldTimerManager().SetTimer(RefillTimer, this, &ADATreasureSite::Refill, RefillSeconds, false);
	}
	UE_LOG(LogDAGameplay, Log, TEXT("%s emptied %s"), *Player.GetPlayerName(), *GetName());
	return EDAInteractResult::Ok;
}

void ADATreasureSite::RestoreEmptied(float SecondsLeft)
{
	if (!HasAuthority())
	{
		return;
	}
	Waiting.Reset();
	SetState(EDATreasureState::Empty);
	if (SecondsLeft > 0.f)
	{
		GetWorldTimerManager().SetTimer(RefillTimer, this, &ADATreasureSite::Refill, SecondsLeft, false);
	}
	else
	{
		GetWorldTimerManager().ClearTimer(RefillTimer);
	}
}

void ADATreasureSite::Refill()
{
	LastAttemptByPlayer.Reset();
	SetState(EDATreasureState::Closed);
}

void ADATreasureSite::SetState(EDATreasureState NewState)
{
	if (State != NewState)
	{
		State = NewState;
		OnRep_State();
		ForceNetUpdate();
	}
}

void ADATreasureSite::OnRep_State()
{
	OnTreasureStateChanged(State);
}

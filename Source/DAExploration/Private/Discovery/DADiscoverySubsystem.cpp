// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Discovery/DADiscoverySubsystem.h"
#include "AbilitySystemComponent.h"
#include "Chat/DAChatSubsystem.h"
#include "DAExploration.h"
#include "DAExplorationSettings.h"
#include "DAGameplayTags.h"
#include "DAPlayerState.h"
#include "Discovery/DADiscoveryComponent.h"
#include "Discovery/DADiscoveryPersistence.h"
#include "Discovery/DADiscoverySite.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Items/DAEquipmentComponent.h"
#include "Items/DAInventory.h"
#include "Items/DAInventoryComponent.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "LandscapeProxy.h"
#include "Persistence/DAPersistenceSubsystem.h"
#include "TimerManager.h"

namespace DADiscoverySubsystemPrivate
{
	/** Where places from another level go: too far away to find, and off every map. */
	const FVector Elsewhere(1.0e9, 1.0e9, 0.0);

	bool IsElsewhere(const FDADiscoveryPlace& Place)
	{
		return Place.X >= Elsewhere.X;
	}

	bool IsDead(const ADAPlayerState& Player)
	{
		const UAbilitySystemComponent* ASC = Player.GetAbilitySystemComponent();
		return ASC && ASC->HasMatchingGameplayTag(DAGameplayTags::State_Dead);
	}
}

UDADiscoverySubsystem* UDADiscoverySubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDADiscoverySubsystem>() : nullptr;
}

bool UDADiscoverySubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && World->GetNetMode() != NM_Client;
}

void UDADiscoverySubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	using namespace DADiscoverySubsystemPrivate;

	Catalog = FDADiscoveryCatalog::Get();
	if (UWorld::RemovePIEPrefix(InWorld.GetMapName()) != Catalog.GetMap())
	{
		// Another level. Its places are only the markers set in it by hand, which register themselves.
		for (const FDADiscoveryPlace& Place : FDADiscoveryCatalog::Get().GetPlaces())
		{
			Catalog.MovePlace(Place.Id, Elsewhere);
		}
	}

	// Saved even when exploring is switched off, so switching it off for a while loses nobody's journal.
	RegisterSaving();
	const UDAExplorationSettings* Settings = GetDefault<UDAExplorationSettings>();
	if (!Settings->bEnabled || Catalog.GetPlaces().IsEmpty())
	{
		return;
	}
	PostLoginHandle = FGameModeEvents::OnGameModePostLoginEvent().AddUObject(this, &UDADiscoverySubsystem::HandlePostLogin);
	InWorld.GetTimerManager().SetTimer(ScanTimer, this, &UDADiscoverySubsystem::Scan, FMath::Max(0.25f, Settings->ScanSeconds), true);
	if (const AGameStateBase* GameState = InWorld.GetGameState())
	{
		for (APlayerState* PlayerState : GameState->PlayerArray)
		{
			EnsureComponent(PlayerState);
		}
	}
}

void UDADiscoverySubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ScanTimer);
	}
	FGameModeEvents::OnGameModePostLoginEvent().Remove(PostLoginHandle);
	Super::Deinitialize();
}

void UDADiscoverySubsystem::RegisterSaving()
{
	UDAPersistenceSubsystem* Persistence = UDAPersistenceSubsystem::GetServer(this);
	if (!Persistence)
	{
		return;
	}
	TWeakObjectPtr<UDADiscoverySubsystem> WeakThis(this);
	Persistence->RegisterPlayerSection(DADiscoveryPersistence::PlayerSectionId, DADiscoveryPersistence::SectionVersion,
		[](const APlayerState& PlayerState, TArray<uint8>& OutData)
		{
			const UDADiscoveryComponent* Journal = PlayerState.FindComponentByClass<UDADiscoveryComponent>();
			if (!Journal)
			{
				return false;
			}
			DADiscoveryPersistence::WriteRecord(Journal->GetRecord(), OutData);
			return true;
		},
		[WeakThis](APlayerState& PlayerState, uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError)
		{
			UDADiscoverySubsystem* Self = WeakThis.Get();
			FDADiscoveryRecord Loaded;
			if (!Self || !DADiscoveryPersistence::ReadRecord(SavedVersion, Data, Loaded, OutError))
			{
				return false;
			}
			UDADiscoveryComponent* Journal = Self->EnsureComponent(&PlayerState);
			if (!Journal)
			{
				OutError = TEXT("discoveries: the player has no journal");
				return false;
			}
			Self->Push(*Journal, Loaded);
			return true;
		});
	Persistence->RegisterWorldSection(DADiscoveryPersistence::WorldSectionId, DADiscoveryPersistence::SectionVersion,
		[WeakThis](TArray<uint8>& OutData)
		{
			const UDADiscoverySubsystem* Self = WeakThis.Get();
			if (!Self)
			{
				return false;
			}
			DADiscoveryPersistence::WriteFirsts(Self->FirstFinders, OutData);
			return true;
		},
		[WeakThis](uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError)
		{
			UDADiscoverySubsystem* Self = WeakThis.Get();
			return Self && DADiscoveryPersistence::ReadFirsts(SavedVersion, Data, Self->FirstFinders, OutError);
		});
}

void UDADiscoverySubsystem::HandlePostLogin(AGameModeBase* GameMode, APlayerController* Controller)
{
	if (GameMode && GameMode->GetWorld() == GetWorld() && Controller)
	{
		EnsureComponent(Controller->PlayerState);
	}
}

UDADiscoveryComponent* UDADiscoverySubsystem::EnsureComponent(APlayerState* PlayerState)
{
	if (!PlayerState)
	{
		return nullptr;
	}
	if (UDADiscoveryComponent* Existing = PlayerState->FindComponentByClass<UDADiscoveryComponent>())
	{
		return Existing;
	}
	UDADiscoveryComponent* Journal = NewObject<UDADiscoveryComponent>(PlayerState, TEXT("DiscoveryComponent"));
	Journal->SetIsReplicated(true);
	Journal->RegisterComponent();
	return Journal;
}

void UDADiscoverySubsystem::Push(UDADiscoveryComponent& Journal, const FDADiscoveryRecord& Record)
{
	Journal.SetRecord(Record, FDADiscoveryLogic::MakeView(Catalog, Record, FirstFinders));
}

// ---- Watching players ----

void UDADiscoverySubsystem::Scan()
{
	const UWorld* World = GetWorld();
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	if (!GameState)
	{
		return;
	}
	for (APlayerState* PlayerState : GameState->PlayerArray)
	{
		ADAPlayerState* Player = Cast<ADAPlayerState>(PlayerState);
		const APawn* Pawn = Player ? Player->GetPawn() : nullptr;
		// Nothing is recorded for someone whose save is still loading, or failed to: it would overwrite their journal.
		if (Pawn && !DADiscoverySubsystemPrivate::IsDead(*Player) && UDAPersistenceSubsystem::IsPlayerReadyToTrade(Player))
		{
			ScanPlayer(*Player, Pawn->GetActorLocation());
		}
	}
}

void UDADiscoverySubsystem::ScanPlayer(ADAPlayerState& Player, const FVector& Where)
{
	UDADiscoveryComponent* Journal = EnsureComponent(&Player);
	if (!Journal)
	{
		return;
	}
	const UDAExplorationSettings* Settings = GetDefault<UDAExplorationSettings>();

	const double WakeSquared = FMath::Square(static_cast<double>(Settings->WakeMetres) * 100.0);
	TArray<FName> ToWake;
	for (const FDADiscoveryPlace& Place : Catalog.GetPlaces())
	{
		const TWeakObjectPtr<ADADiscoverySite>* Site = Sites.Find(Place.Id);
		if ((!Site || !Site->IsValid()) && FVector::DistSquaredXY(Place.GetLocation(), Where) <= WakeSquared)
		{
			ToWake.Add(Place.Id);
		}
	}
	for (const FName Id : ToWake)
	{
		FVector Ignored;
		WakeSite(Id, Ignored);
	}

	const TArray<FName> Found = FDADiscoveryLogic::FindInReach(Catalog, Journal->GetRecord(), Where);
	if (!Found.IsEmpty())
	{
		MarkFound(Player, *Journal, Found);
	}

	const FName Close = FDADiscoveryLogic::NearestLead(Catalog, Journal->GetRecord(), Where, Settings->CloseMetres);
	if (Close != Journal->LastClose)
	{
		Journal->LastClose = Close;
		if (!Close.IsNone())
		{
			Journal->Client_Notice(EDADiscoveryNotice::Close, Close, 0);
		}
	}
}

void UDADiscoverySubsystem::MarkFound(ADAPlayerState& Player, UDADiscoveryComponent& Journal, const TArray<FName>& PlaceIds)
{
	FDADiscoveryRecord Record = Journal.GetRecord();
	TArray<TPair<FName, EDADiscoveryNotice>> Notices;
	for (const FName Id : PlaceIds)
	{
		const FDADiscoveryPlace* Place = Catalog.FindPlace(Id);
		if (!Place || !Record.Add(Id, DADiscoveryState::Found))
		{
			continue;
		}
		const bool bFirst = !FirstFinders.Contains(Id);
		if (bFirst)
		{
			FirstFinders.Add(Id, Player.GetPlayerName().Left(DADiscoveryPersistence::MaxNameLength));
			UE_LOG(LogDAExploration, Log, TEXT("%s is the first to find %s"), *Player.GetPlayerName(), *Id.ToString());
			UDAChatSubsystem* Chat = UDAChatSubsystem::Get(GetWorld());
			if (Chat && GetDefault<UDAExplorationSettings>()->bAnnounceFirstFinds)
			{
				Chat->SendSystemMessage(nullptr, FString::Printf(TEXT("%s is the first to find %s."), *Player.GetPlayerName(), *Place->Name));
			}
		}
		Notices.Emplace(Id, bFirst ? EDADiscoveryNotice::FoundFirst : EDADiscoveryNotice::Found);
	}
	if (Notices.IsEmpty())
	{
		return;
	}
	Push(Journal, Record);
	for (const TPair<FName, EDADiscoveryNotice>& Notice : Notices)
	{
		Journal.Client_Notice(Notice.Value, Notice.Key, 0);
	}
}

int32 UDADiscoverySubsystem::ServerReveal(ADAPlayerState& Player, const TArray<FName>& PlaceIds)
{
	UDADiscoveryComponent* Journal = EnsureComponent(&Player);
	if (!Journal)
	{
		return 0;
	}
	// Not through MarkFound: an admin looking around should not take first finds from players.
	FDADiscoveryRecord Record = Journal->GetRecord();
	int32 Count = 0;
	for (const FName Id : PlaceIds)
	{
		if (Catalog.FindPlace(Id) && Record.Add(Id, DADiscoveryState::Found))
		{
			++Count;
		}
	}
	if (Count > 0)
	{
		Push(*Journal, Record);
	}
	return Count;
}

// ---- Studying ----

bool UDADiscoverySubsystem::HasDiggingTool(const ADAPlayerState& Player) const
{
	const UDAInventoryComponent* Inventory = Player.GetInventoryComponent();
	const UDAEquipmentComponent* Equipment = Player.GetEquipmentComponent();
	const FName Wielded = Equipment ? Equipment->GetWieldedWeaponItem() : NAME_None;
	for (const FName Tool : GetDefault<UDAExplorationSettings>()->DigTools)
	{
		if (!Tool.IsNone() && (Tool == Wielded || (Inventory && Inventory->GetInventory().CountItem(Tool) > 0)))
		{
			return true;
		}
	}
	return false;
}

EDAInteractResult UDADiscoverySubsystem::ServerStudy(ADAPlayerState& Player, FName PlaceId)
{
	UDADiscoveryComponent* Journal = EnsureComponent(&Player);
	UDAInventoryComponent* Inventory = Player.GetInventoryComponent();
	const UDAItemCatalogSubsystem* Items = UDAItemCatalogSubsystem::Get(this);
	if (!GetDefault<UDAExplorationSettings>()->bEnabled || !Journal || !Inventory || !Items)
	{
		return EDAInteractResult::InvalidTarget;
	}
	if (!UDAPersistenceSubsystem::IsPlayerReadyToTrade(&Player))
	{
		return EDAInteractResult::NotAvailable;
	}

	const FDAStudyOutcome Outcome = FDADiscoveryLogic::Study(Catalog, Journal->GetRecord(), PlaceId, HasDiggingTool(Player));
	switch (Outcome.Result)
	{
	case EDAStudyResult::UnknownPlace:   return EDAInteractResult::InvalidTarget;
	case EDAStudyResult::NeedsLead:
	case EDAStudyResult::AlreadyStudied: return EDAInteractResult::NotAvailable;
	case EDAStudyResult::NeedsTool:
		// Answered here rather than with MissingRequirement, whose message is about the tool in hand.
		Journal->Client_Notice(EDADiscoveryNotice::NeedsTool, PlaceId, 0);
		return EDAInteractResult::Ok;
	case EDAStudyResult::Ok:             break;
	}

	// All or nothing: with no room for the finds, the place stays unstudied and can be come back to.
	TArray<FDAItemAmount> Give;
	for (const FDADiscoveryFind& Find : Outcome.Items)
	{
		if (Items->FindItemDefinition(Find.Item))
		{
			Give.Emplace(Find.Item, Find.Count);
		}
		else
		{
			UE_LOG(LogDAExploration, Warning, TEXT("%s gives %s, which is not an item; skipped"), *PlaceId.ToString(), *Find.Item.ToString());
		}
	}
	if (!Give.IsEmpty())
	{
		FDAInventory Updated = Inventory->GetInventory();
		if (Updated.Exchange(*Items, TArray<FDAItemAmount>(), Give) != EDAInventoryResult::Success
			|| Inventory->CommitServerInventory(Updated) != EDAInventoryResult::Success)
		{
			Journal->Client_Notice(EDADiscoveryNotice::NoRoom, PlaceId, 0);
			return EDAInteractResult::Ok;
		}
	}

	Push(*Journal, Outcome.Record);
	Journal->Client_Notice(EDADiscoveryNotice::Studied, PlaceId, 0);
	if (!Outcome.NewPins.IsEmpty())
	{
		Journal->Client_Notice(EDADiscoveryNotice::Pinned, PlaceId, Outcome.NewPins.Num());
	}
	for (const FName SetId : Outcome.DoneSets)
	{
		Journal->Client_Notice(EDADiscoveryNotice::SetDone, SetId, 0);
	}
	for (const FName Lead : Outcome.NewLeads)
	{
		Journal->Client_Notice(EDADiscoveryNotice::Lead, Lead, 0);
	}
	UE_LOG(LogDAExploration, Log, TEXT("%s studied %s: %d item stack(s), %d riddle(s), %d pin(s), %d collection(s) finished"),
		*Player.GetPlayerName(), *PlaceId.ToString(), Give.Num(), Outcome.NewLeads.Num(), Outcome.NewPins.Num(), Outcome.DoneSets.Num());
	return EDAInteractResult::Ok;
}

// ---- Markers ----

void UDADiscoverySubsystem::RegisterSite(ADADiscoverySite& Site)
{
	const FName Id = Site.GetSiteId();
	if (!Catalog.FindPlace(Id))
	{
		UE_LOG(LogDAExploration, Warning, TEXT("%s has Site Id %s, which is not in Discoveries.json"), *Site.GetName(), *Id.ToString());
		return;
	}
	ADADiscoverySite* Old = Sites.FindRef(Id).Get();
	Sites.Add(Id, &Site);
	Catalog.MovePlace(Id, Site.GetActorLocation());
	if (Old && Old != &Site)
	{
		if (SpawnedSites.Remove(Id) > 0)
		{
			// The level's own marker streamed in after ours went up.
			Old->Destroy();
		}
		else
		{
			UE_LOG(LogDAExploration, Warning, TEXT("%s and %s are both markers for %s"), *Old->GetName(), *Site.GetName(), *Id.ToString());
		}
	}
}

bool UDADiscoverySubsystem::FindGround(const FDADiscoveryPlace& Place, FVector& OutLocation) const
{
	OutLocation = Place.GetLocation();
	const FVector Up(0.0, 0.0, 50000.0);
	TArray<FHitResult> Hits;
	if (!GetWorld()->LineTraceMultiByObjectType(Hits, OutLocation + Up, OutLocation - Up, FCollisionObjectQueryParams(ECC_WorldStatic)))
	{
		return false;
	}
	for (const FHitResult& Hit : Hits)
	{
		// Terrain only: a tree or a roof above the spot is not where the marker goes.
		if (Cast<ALandscapeProxy>(Hit.GetActor()))
		{
			OutLocation = Hit.ImpactPoint;
			return true;
		}
	}
	return false;
}

bool UDADiscoverySubsystem::WakeSite(FName PlaceId, FVector& OutLocation)
{
	const FDADiscoveryPlace* Place = Catalog.FindPlace(PlaceId);
	if (!Place || DADiscoverySubsystemPrivate::IsElsewhere(*Place))
	{
		return false;
	}
	if (const ADADiscoverySite* Existing = Sites.FindRef(PlaceId).Get())
	{
		OutLocation = Existing->GetActorLocation();
		return true;
	}
	// With no terrain under it (not loaded, or no collision) the planned height, read from the heightmap, is close.
	FindGround(*Place, OutLocation);
	const FTransform Where(FRotator(0.0, static_cast<double>(GetTypeHash(PlaceId.ToString()) % 360), 0.0), OutLocation);
	ADADiscoverySite* Site = GetWorld()->SpawnActorDeferred<ADADiscoverySite>(ADADiscoverySite::StaticClass(), Where, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Site)
	{
		return false;
	}
	Site->SetSiteId(PlaceId);
	SpawnedSites.Add(PlaceId);
	Site->FinishSpawning(Where); // BeginPlay registers it.
	return true;
}

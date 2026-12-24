// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Persistence/DAPersistenceSubsystem.h"
#include "Bank/DABankPersistence.h"
#include "Bank/DABankVault.h"
#include "Performance/DAServerStats.h"
#include "DAGameplay.h"
#include "Economy/DAWalletComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/PlatformTime.h"
#include "Items/DAEquipmentComponent.h"
#include "Items/DAEquipmentPersistence.h"
#include "Items/DAInventoryComponent.h"
#include "Market/DAMarketComponent.h"
#include "Market/DAMarketSubsystem.h"
#include "Misc/CoreDelegates.h"
#include "Misc/Paths.h"
#include "Persistence/DAPersistenceCore.h"
#include "Persistence/DAPersistenceSettings.h"
#include "TimerManager.h"

DECLARE_CYCLE_STAT(TEXT("Persistence: save"), STAT_DAPersistenceSave, STATGROUP_DAServer);

namespace DAPersistenceSubsystemPrivate
{
	template <typename HandlerMap>
	TArray<FName> SortedIds(const HandlerMap& Handlers)
	{
		TArray<FName> Ids;
		Handlers.GetKeys(Ids);
		Ids.Sort([](FName A, FName B) { return A.LexicalLess(B); });
		return Ids;
	}

	bool ContainsSection(const TArray<FDASaveSection>& Sections, FName Id)
	{
		return Sections.ContainsByPredicate([Id](const FDASaveSection& Section) { return Section.Id == Id; });
	}
}

// ---- Lookup ----

UDAPersistenceSubsystem* UDAPersistenceSubsystem::GetServer(const UObject* WorldContextObject)
{
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	UDAPersistenceSubsystem* Subsystem = World ? World->GetSubsystem<UDAPersistenceSubsystem>() : nullptr;
	return (Subsystem && Subsystem->IsServerWorld()) ? Subsystem : nullptr;
}

bool UDAPersistenceSubsystem::IsPlayerReadyToTrade(const APlayerState* PlayerState)
{
	if (!PlayerState)
	{
		return false;
	}
	const UWorld* World = PlayerState->GetWorld();
	const UDAPersistenceSubsystem* Subsystem = World ? World->GetSubsystem<UDAPersistenceSubsystem>() : nullptr;
	if (!Subsystem || Subsystem->State == EDAPersistenceState::Disabled)
	{
		return true;
	}
	if (Subsystem->State != EDAPersistenceState::Running)
	{
		return false;
	}
	const FTrackedPlayer* Tracked = Subsystem->FindTracked(PlayerState);
	return Tracked && Tracked->Load != EPlayerLoad::Blocked;
}

bool UDAPersistenceSubsystem::IsPlayerSaved(const APlayerState* PlayerState)
{
	if (!PlayerState)
	{
		return false;
	}
	const UWorld* World = PlayerState->GetWorld();
	const UDAPersistenceSubsystem* Subsystem = World ? World->GetSubsystem<UDAPersistenceSubsystem>() : nullptr;
	if (!Subsystem || Subsystem->State != EDAPersistenceState::Running)
	{
		return false;
	}
	const FTrackedPlayer* Tracked = Subsystem->FindTracked(PlayerState);
	return Tracked && Tracked->Load == EPlayerLoad::Ready;
}

bool UDAPersistenceSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

bool UDAPersistenceSubsystem::IsServerWorld() const
{
	const UWorld* World = GetWorld();
	return World && World->GetNetMode() != NM_Client;
}

bool UDAPersistenceSubsystem::IsSavingEnabledForWorld() const
{
	const UDAPersistenceSettings* Settings = GetDefault<UDAPersistenceSettings>();
	const UWorld* World = GetWorld();
	if (!Settings->bPersistenceEnabled || !World || !IsServerWorld())
	{
		return false;
	}
	return World->WorldType != EWorldType::PIE || Settings->bPersistInPIE;
}

FString UDAPersistenceSubsystem::GetSaveDirectory() const
{
	const UDAPersistenceSettings* Settings = GetDefault<UDAPersistenceSettings>();
	const UWorld* World = GetWorld();
	const bool bPIE = World && World->WorldType == EWorldType::PIE;
	const FString Folder = bPIE ? Settings->PIESaveFolderName : Settings->SaveFolderName;
	return FPaths::ProjectSavedDir() / (Folder.IsEmpty() ? FString(TEXT("DarkAgeServer")) : Folder);
}

UDAMarketSubsystem* UDAPersistenceSubsystem::GetMarkets() const
{
	UWorld* World = GetWorld();
	return World ? World->GetSubsystem<UDAMarketSubsystem>() : nullptr;
}

// ---- Lifetime ----

void UDAPersistenceSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// The market subsystem must exist first so its regions can be held closed before anything registers them.
	UDAMarketSubsystem* Markets = Collection.InitializeDependency<UDAMarketSubsystem>();

	if (!IsSavingEnabledForWorld())
	{
		State = EDAPersistenceState::Disabled;
		return;
	}
	State = EDAPersistenceState::NotStarted;
	RegisterWornGear();
	RegisterTownBank();
	if (Markets)
	{
		Markets->HoldTradingUntilLoaded();
	}

	PostLoginHandle = FGameModeEvents::GameModePostLoginEvent.AddUObject(this, &ThisClass::HandlePostLogin);
	LogoutHandle = FGameModeEvents::GameModeLogoutEvent.AddUObject(this, &ThisClass::HandleLogout);
	TearDownHandle = FWorldDelegates::OnWorldBeginTearDown.AddUObject(this, &ThisClass::HandleWorldBeginTearDown);
	PreExitHandle = FCoreDelegates::OnEnginePreExit.AddUObject(this, &ThisClass::HandleEnginePreExit);
	if (UWorld* World = GetWorld())
	{
		WorldBegunPlayHandle = World->OnWorldBeginPlay.AddUObject(this, &ThisClass::HandleWorldBegunPlay);
	}
}

void UDAPersistenceSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	if (State == EDAPersistenceState::NotStarted && !IsServerWorld())
	{
		// The net mode was not known at Initialize (a client world). Never hold anything on a client.
		State = EDAPersistenceState::Disabled;
		if (UDAMarketSubsystem* Markets = GetMarkets())
		{
			Markets->StopHoldingNewRegions();
		}
		return;
	}

	EnsureStarted();

	const float Interval = GetDefault<UDAPersistenceSettings>()->AutosaveIntervalSeconds;
	if (State == EDAPersistenceState::Running && Interval > 0.f)
	{
		InWorld.GetTimerManager().SetTimer(AutosaveTimer, this, &ThisClass::HandleAutosave, Interval, /*bLoop*/ true);
	}
}

void UDAPersistenceSubsystem::Deinitialize()
{
	if (State == EDAPersistenceState::Running)
	{
		// Last chance. Refused (and logged) if a tracked player state is already gone, rather than saving bags
		// that no longer match the markets.
		SaveForShutdown(TEXT("subsystem shutting down"));
		State = EDAPersistenceState::ShutDown;
	}

	FGameModeEvents::GameModePostLoginEvent.Remove(PostLoginHandle);
	FGameModeEvents::GameModeLogoutEvent.Remove(LogoutHandle);
	FWorldDelegates::OnWorldBeginTearDown.Remove(TearDownHandle);
	FCoreDelegates::OnEnginePreExit.Remove(PreExitHandle);

	if (UWorld* World = GetWorld())
	{
		World->OnWorldBeginPlay.Remove(WorldBegunPlayHandle);
		World->GetTimerManager().ClearTimer(AutosaveTimer);
		World->GetTimerManager().ClearTimer(PendingCheckpointTimer);
	}

	Players.Reset();
	CarriedMarkets.Reset();
	CarriedWorldSections.Reset();
	Core.Reset();
	Super::Deinitialize();
}

// ---- Start ----

void UDAPersistenceSubsystem::EnsureStarted()
{
	if (State != EDAPersistenceState::NotStarted)
	{
		return;
	}

	const FString Directory = GetSaveDirectory();
	Core = MakeShared<FDAPersistenceCore>(MakeShared<FDAFileSaveStore>(FDASaveFileSystems::CreatePlatform(), Directory));

	FDAPersistenceStartup Report = Core->Startup();
	for (const FString& Warning : Report.Warnings)
	{
		UE_LOG(LogDAGameplay, Warning, TEXT("Saving: %s"), *Warning);
	}
	if (!Report.bOk)
	{
		State = EDAPersistenceState::Blocked;
		UE_LOG(LogDAGameplay, Error, TEXT("Saving: BLOCKED. %s Markets stay closed and nothing will be written to %s until this is fixed."), *Report.Error, *Directory);
		return;
	}

	if (UDAMarketSubsystem* Markets = GetMarkets())
	{
		Markets->EnsureRegionsRegistered();

		TSet<FName> SavedRegions;
		for (const FDAMarketSaveRecord& Saved : Report.World.Markets)
		{
			bool bRepeated = false;
			SavedRegions.Add(Saved.RegionId, &bRepeated);
			if (bRepeated)
			{
				UE_LOG(LogDAGameplay, Error, TEXT("Saving: market %s appears twice in the checkpoint; the first copy is used."), *Saved.RegionId.ToString());
				continue;
			}
			if (!Markets->HasRegion(Saved.RegionId))
			{
				UE_LOG(LogDAGameplay, Warning, TEXT("Saving: saved market %s has no region asset; its orders are kept unchanged."), *Saved.RegionId.ToString());
				CarriedMarkets.Add(Saved.RegionId, Saved);
				continue;
			}
			FString Error;
			if (Markets->ImportRegion(Saved, &Error))
			{
				Markets->OpenRegion(Saved.RegionId);
				UE_LOG(LogDAGameplay, Log, TEXT("Saving: market %s loaded (%d orders) and passed its checks."), *Saved.RegionId.ToString(), Saved.Orders.Num());
			}
			else
			{
				CarriedMarkets.Add(Saved.RegionId, Saved);
				UE_LOG(LogDAGameplay, Error, TEXT("Saving: market %s failed its checks on load and stays CLOSED; its saved data is kept unchanged: %s"), *Saved.RegionId.ToString(), *Error);
			}
		}
		for (const FName RegionId : Markets->GetRegionIds())
		{
			if (!SavedRegions.Contains(RegionId))
			{
				Markets->OpenRegion(RegionId);
			}
		}
		Markets->StopHoldingNewRegions();
	}

	for (const FDASaveSection& Section : Report.World.Sections)
	{
		const FWorldSectionHandler* Handler = WorldSections.Find(Section.Id);
		FString Error;
		if (!Handler || !Handler->Reader)
		{
			CarriedWorldSections.Add(Section);
		}
		else if (!Handler->Reader(Section.Version, Section.Data, Error))
		{
			// Kept as saved so the next checkpoint doesn't overwrite it with whatever the system holds now.
			CarriedWorldSections.Add(Section);
			UE_LOG(LogDAGameplay, Error, TEXT("Saving: world section %s could not be applied and is kept unchanged: %s"), *Section.Id.ToString(), *Error);
		}
	}

	State = EDAPersistenceState::Running;
	UE_LOG(LogDAGameplay, Log, TEXT("Saving: running from %s (checkpoint %s, revision %lld, %d markets, %d player files repaired)."),
		*Directory, Report.bFoundCheckpoint ? TEXT("found") : TEXT("none yet"), Report.World.Revision, Report.World.Markets.Num(), Report.PlayerFilesRepaired);
}

// ---- Players ----

UDAPersistenceSubsystem::FTrackedPlayer* UDAPersistenceSubsystem::FindTracked(const APlayerState* PlayerState)
{
	return Players.FindByPredicate([PlayerState](const FTrackedPlayer& Tracked) { return Tracked.PlayerState.Get() == PlayerState; });
}

const UDAPersistenceSubsystem::FTrackedPlayer* UDAPersistenceSubsystem::FindTracked(const APlayerState* PlayerState) const
{
	return Players.FindByPredicate([PlayerState](const FTrackedPlayer& Tracked) { return Tracked.PlayerState.Get() == PlayerState; });
}

void UDAPersistenceSubsystem::HandlePostLogin(AGameModeBase* GameMode, APlayerController* NewPlayer)
{
	if (!GameMode || GameMode->GetWorld() != GetWorld() || !NewPlayer || !NewPlayer->PlayerState)
	{
		return;
	}
	if (LoginGate.Hold(NewPlayer->PlayerState.Get()))
	{
		// A listen-server or Play In Editor host. Loading now would find most sections unregistered and carry the host's
		// skills, quests and discoveries along unread. Until HandleWorldBegunPlay they can't trade and are not saved.
		return;
	}
	LoadPlayerIfStarted(*NewPlayer->PlayerState);
}

void UDAPersistenceSubsystem::HandleWorldBegunPlay()
{
	for (const TWeakObjectPtr<APlayerState>& Waiting : LoginGate.Open())
	{
		if (APlayerState* PlayerState = Waiting.Get())
		{
			LoadPlayerIfStarted(*PlayerState);
		}
	}
}

void UDAPersistenceSubsystem::LoadPlayerIfStarted(APlayerState& PlayerState)
{
	EnsureStarted();
	if (State == EDAPersistenceState::Running || State == EDAPersistenceState::Blocked)
	{
		LoadPlayer(PlayerState);
	}
}

void UDAPersistenceSubsystem::LoadPlayer(APlayerState& PlayerState)
{
	Players.RemoveAll([&PlayerState](const FTrackedPlayer& Tracked) { return Tracked.PlayerState.Get() == &PlayerState || !Tracked.PlayerState.IsValid(); });

	const FDATraderId TraderId = UDAMarketComponent::MakeTraderId(&PlayerState);
	FTrackedPlayer Tracked;
	Tracked.PlayerState = &PlayerState;
	Tracked.Key = TraderId.Key.ToString();

	if (!TraderId.IsPersistable() || !FDAPersistenceCore::IsPersistablePlayerKey(Tracked.Key))
	{
		Tracked.Load = EPlayerLoad::Unsaved;
		UE_LOG(LogDAGameplay, Warning, TEXT("Saving: %s has no stable online ID; nothing of theirs will be saved this session."), *Tracked.Key);
		Players.Add(MoveTemp(Tracked));
		return;
	}

	const bool bAlreadyOnline = Players.ContainsByPredicate([&Tracked](const FTrackedPlayer& Other) { return Other.Key.Equals(Tracked.Key, ESearchCase::CaseSensitive); });
	if (bAlreadyOnline)
	{
		// Two sessions with one ID would each restore the same items. Only the first is saved.
		Tracked.Load = EPlayerLoad::Blocked;
		UE_LOG(LogDAGameplay, Error, TEXT("Saving: %s is already logged in; this second session can't trade and is never saved."), *Tracked.Key);
		Players.Add(MoveTemp(Tracked));
		return;
	}

	FDAPlayerSaveRecord Record;
	FString Error;
	const EDASaveLoadResult Result = Core->LoadPlayer(Tracked.Key, Record, Error);
	if (Result == EDASaveLoadResult::NotFound)
	{
		Tracked.Load = EPlayerLoad::Ready;
		UE_LOG(LogDAGameplay, Log, TEXT("Saving: %s is new."), *Tracked.Key);
		Players.Add(MoveTemp(Tracked));
		return;
	}
	if (Result != EDASaveLoadResult::Success)
	{
		Tracked.Load = EPlayerLoad::Blocked;
		UE_LOG(LogDAGameplay, Error, TEXT("Saving: %s's save can't be loaded (%s): %s. They can't trade and nothing of theirs is written, so the save is kept as it is."),
			*Tracked.Key, LexToString(Result), *Error);
		Players.Add(MoveTemp(Tracked));
		return;
	}

	UDAInventoryComponent* Inventory = PlayerState.FindComponentByClass<UDAInventoryComponent>();
	UDAWalletComponent* Wallet = PlayerState.FindComponentByClass<UDAWalletComponent>();
	FString ApplyError;
	bool bApplied = Inventory && Wallet;
	if (!bApplied)
	{
		ApplyError = TEXT("the player state has no inventory or wallet");
	}
	if (bApplied)
	{
		const EDAInventoryResult InventoryResult = Inventory->RestoreFromSave(Record.Slots);
		bApplied = InventoryResult == EDAInventoryResult::Success;
		if (!bApplied)
		{
			ApplyError = FString::Printf(TEXT("inventory restore failed (%d)"), static_cast<int32>(InventoryResult));
		}
	}
	if (bApplied && !Wallet->RestoreFromSave(Record.Coins))
	{
		bApplied = false;
		ApplyError = TEXT("coin restore failed");
	}
	for (const FDASaveSection& Section : Record.Sections)
	{
		if (!bApplied)
		{
			break;
		}
		const FPlayerSectionHandler* Handler = PlayerSections.Find(Section.Id);
		if (!Handler || !Handler->Reader)
		{
			Tracked.CarriedSections.Add(Section);
			continue;
		}
		FString SectionError;
		if (!Handler->Reader(PlayerState, Section.Version, Section.Data, SectionError))
		{
			bApplied = false;
			ApplyError = FString::Printf(TEXT("section %s: %s"), *Section.Id.ToString(), *SectionError);
		}
	}

	if (!bApplied)
	{
		Tracked.Load = EPlayerLoad::Blocked;
		UE_LOG(LogDAGameplay, Error, TEXT("Saving: %s's save could not be applied (%s). They can't trade and nothing of theirs is written."), *Tracked.Key, *ApplyError);
		Players.Add(MoveTemp(Tracked));
		return;
	}

	// Their live state now supersedes any record waiting for the next checkpoint.
	Core->UnstagePlayer(Tracked.Key);
	Tracked.Load = EPlayerLoad::Ready;
	UE_LOG(LogDAGameplay, Log, TEXT("Saving: %s restored (revision %lld, %lld coin)."), *Tracked.Key, Record.Revision, Record.Coins);
	Players.Add(MoveTemp(Tracked));
}

bool UDAPersistenceSubsystem::CapturePlayer(const FTrackedPlayer& Tracked, FDAPlayerSaveRecord& OutRecord) const
{
	using namespace DAPersistenceSubsystemPrivate;

	const APlayerState* PlayerState = Tracked.PlayerState.Get();
	const UDAInventoryComponent* Inventory = PlayerState ? PlayerState->FindComponentByClass<UDAInventoryComponent>() : nullptr;
	const UDAWalletComponent* Wallet = PlayerState ? PlayerState->FindComponentByClass<UDAWalletComponent>() : nullptr;
	if (!Inventory || !Wallet)
	{
		return false;
	}

	OutRecord = FDAPlayerSaveRecord();
	OutRecord.PlayerKey = Tracked.Key;
	OutRecord.Slots = Inventory->GetInventory().Slots;
	OutRecord.Coins = Wallet->GetCoins();

	// Saved sections nobody could read are written back exactly as they were.
	OutRecord.Sections = Tracked.CarriedSections;
	for (const FName Id : SortedIds(PlayerSections))
	{
		const FPlayerSectionHandler& Handler = PlayerSections[Id];
		if (!Handler.Writer || ContainsSection(OutRecord.Sections, Id))
		{
			continue;
		}
		FDASaveSection Section;
		Section.Id = Id;
		Section.Version = Handler.Version;
		if (Handler.Writer(*PlayerState, Section.Data))
		{
			OutRecord.Sections.Add(MoveTemp(Section));
		}
	}
	return true;
}

void UDAPersistenceSubsystem::HandleLogout(AGameModeBase* GameMode, AController* Exiting)
{
	if (!GameMode || GameMode->GetWorld() != GetWorld() || !Exiting)
	{
		return;
	}
	LoginGate.Forget(Exiting->PlayerState.Get());
	const int32 Index = Players.IndexOfByPredicate([PlayerState = Exiting->PlayerState](const FTrackedPlayer& Tracked) { return Tracked.PlayerState.Get() == PlayerState; });
	if (Index == INDEX_NONE)
	{
		return;
	}
	const FTrackedPlayer Tracked = Players[Index];
	Players.RemoveAt(Index);

	if (State != EDAPersistenceState::Running || Tracked.Load != EPlayerLoad::Ready)
	{
		return;
	}
	FDAPlayerSaveRecord Record;
	if (!CapturePlayer(Tracked, Record) || !Core->StageLoggedOutPlayer(Record))
	{
		UE_LOG(LogDAGameplay, Error, TEXT("Saving: could not capture %s at logout; their last checkpoint stays."), *Tracked.Key);
		return;
	}
	RequestCheckpointSoon(TEXT("logout"));
}

// ---- Saving ----

void UDAPersistenceSubsystem::RequestCheckpointSoon(const FString& Reason)
{
	UWorld* World = GetWorld();
	if (!World || World->GetTimerManager().IsTimerActive(PendingCheckpointTimer))
	{
		return;
	}
	const double MinGap = GetDefault<UDAPersistenceSettings>()->MinSecondsBetweenCheckpoints;
	const double Wait = MinGap - (FPlatformTime::Seconds() - LastCheckpointSeconds);
	if (Wait <= 0.0)
	{
		SaveNow(Reason);
		return;
	}
	World->GetTimerManager().SetTimer(PendingCheckpointTimer, FTimerDelegate::CreateWeakLambda(this, [this, Reason]()
	{
		SaveNow(Reason);
	}), static_cast<float>(Wait), /*bLoop*/ false);
}

void UDAPersistenceSubsystem::HandleAutosave()
{
	SaveNow(TEXT("autosave"));
}

bool UDAPersistenceSubsystem::SaveNow(const FString& Reason)
{
	DA_SERVER_SCOPE(STAT_DAPersistenceSave, PersistenceSave);
	using namespace DAPersistenceSubsystemPrivate;

	if (State != EDAPersistenceState::Running || !Core.IsValid())
	{
		return false;
	}
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PendingCheckpointTimer);
	}
	LastCheckpointSeconds = FPlatformTime::Seconds();

	// Markets: open regions as they are now; closed ones (failed their checks) and unknown ones exactly as loaded.
	TArray<FDAMarketSaveRecord> MarketRecords;
	TSet<FName> Written;
	if (const UDAMarketSubsystem* Markets = GetMarkets())
	{
		for (const FName RegionId : Markets->GetRegionIds())
		{
			if (!Markets->IsRegionOpen(RegionId))
			{
				continue;
			}
			FDAMarketSaveRecord& Record = MarketRecords.AddDefaulted_GetRef();
			int32 SkippedOrders = 0;
			int32 SkippedClaims = 0;
			if (!Markets->ExportRegion(RegionId, Record, &SkippedOrders, &SkippedClaims))
			{
				UE_LOG(LogDAGameplay, Error, TEXT("Saving: checkpoint (%s) refused: market %s could not be exported."), *Reason, *RegionId.ToString());
				return false;
			}
			if (SkippedOrders > 0 || SkippedClaims > 0)
			{
				UE_LOG(LogDAGameplay, Verbose, TEXT("Saving: market %s: %d orders and %d claims of unsaved players left out."), *RegionId.ToString(), SkippedOrders, SkippedClaims);
			}
			Written.Add(RegionId);
		}
	}
	for (const TPair<FName, FDAMarketSaveRecord>& Pair : CarriedMarkets)
	{
		if (!Written.Contains(Pair.Key))
		{
			MarketRecords.Add(Pair.Value);
		}
	}

	// Online players. A tracked player whose state vanished without a logout can't be captured; saving the
	// markets without them could duplicate or lose what they had in escrow, so the checkpoint is refused.
	TArray<FDAPlayerSaveRecord> Online;
	for (const FTrackedPlayer& Tracked : Players)
	{
		if (Tracked.Load != EPlayerLoad::Ready)
		{
			continue;
		}
		FDAPlayerSaveRecord& Record = Online.AddDefaulted_GetRef();
		if (!CapturePlayer(Tracked, Record))
		{
			UE_LOG(LogDAGameplay, Error, TEXT("Saving: checkpoint (%s) refused: %s is online but their state can't be read (left without a logout?)."), *Reason, *Tracked.Key);
			return false;
		}
	}

	// World sections: unread saved ones as they were, then each registered system's current data.
	TArray<FDASaveSection> Sections = CarriedWorldSections;
	for (const FName Id : SortedIds(WorldSections))
	{
		const FWorldSectionHandler& Handler = WorldSections[Id];
		if (!Handler.Writer || ContainsSection(Sections, Id))
		{
			continue;
		}
		FDASaveSection Section;
		Section.Id = Id;
		Section.Version = Handler.Version;
		if (Handler.Writer(Section.Data))
		{
			Sections.Add(MoveTemp(Section));
		}
	}

	const double Start = FPlatformTime::Seconds();
	const FDAPersistenceCore::FCheckpointResult Result = Core->WriteCheckpoint(MarketRecords, Online, Sections);
	const double Millis = (FPlatformTime::Seconds() - Start) * 1000.0;
	if (Result.Result != EDASaveLoadResult::Success)
	{
		UE_LOG(LogDAGameplay, Error, TEXT("Saving: checkpoint (%s) FAILED (%s): %s. The previous checkpoint is untouched."), *Reason, LexToString(Result.Result), *Result.Error);
		return false;
	}
	if (Result.PlayerFileFailures > 0)
	{
		UE_LOG(LogDAGameplay, Warning, TEXT("Saving: %d player files failed after checkpoint %lld (%s); they are retried next time."), Result.PlayerFileFailures, Result.Revision, *Result.Error);
	}
	UE_LOG(LogDAGameplay, Log, TEXT("Saving: checkpoint %lld (%s): %d markets, %d players, %.1f ms."), Result.Revision, *Reason, MarketRecords.Num(), Result.PlayersWritten, Millis);
	return true;
}

void UDAPersistenceSubsystem::SaveForShutdown(const FString& Reason)
{
	if (State != EDAPersistenceState::Running)
	{
		return;
	}
	if (SaveNow(Reason))
	{
		State = EDAPersistenceState::ShutDown;
	}
}

void UDAPersistenceSubsystem::HandleWorldBeginTearDown(UWorld* InWorld)
{
	if (InWorld == GetWorld())
	{
		SaveForShutdown(TEXT("world shutting down"));
	}
}

void UDAPersistenceSubsystem::HandleEnginePreExit()
{
	SaveForShutdown(TEXT("server exiting"));
}

// ---- Worn gear ----

void UDAPersistenceSubsystem::RegisterWornGear()
{
	// Here rather than at world begin play: a listen server's host logs in before that.
	RegisterPlayerSection(DAEquipmentPersistence::PlayerSectionId, DAEquipmentPersistence::SectionVersion,
		[](const APlayerState& Player, TArray<uint8>& OutData)
		{
			const UDAPersistenceSettings* Settings = GetDefault<UDAPersistenceSettings>();
			const UDAEquipmentComponent* Equipment = Player.FindComponentByClass<UDAEquipmentComponent>();
			if (!Equipment || !Settings->bSaveWornGear)
			{
				return false;
			}
			const TArray<FDASavedGear> Gear = DAEquipmentPersistence::Capture(Equipment->GetEquipment(), Equipment->GetLayout(), Settings->SavedGearSlots);
			if (Gear.IsEmpty())
			{
				return false;
			}
			DAEquipmentPersistence::Write(Gear, OutData);
			return true;
		},
		[](APlayerState& Player, uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError)
		{
			UDAEquipmentComponent* Equipment = Player.FindComponentByClass<UDAEquipmentComponent>();
			if (!Equipment)
			{
				OutError = TEXT("equipment: player has no equipment component");
				return false;
			}
			TArray<FDASavedGear> Gear;
			return DAEquipmentPersistence::Read(SavedVersion, Data, Gear, OutError) && Equipment->RestoreFromSave(Gear, OutError);
		});
}

// ---- Town bank ----

void UDAPersistenceSubsystem::RegisterTownBank()
{
	// Registered early for the same reason as worn gear.
	RegisterPlayerSection(DABankPersistence::PlayerSectionId, DABankPersistence::SectionVersion,
		[](const APlayerState& Player, TArray<uint8>& OutData)
		{
			const UDABankComponent* Bank = Player.FindComponentByClass<UDABankComponent>();
			if (!Bank || !GetDefault<UDAPersistenceSettings>()->bSaveTownBank || DABankPersistence::IsEmpty(Bank->GetVaultInventory(), Bank->GetStoredCoins()))
			{
				return false;
			}
			DABankPersistence::Write(Bank->GetVaultInventory(), Bank->GetStoredCoins(), OutData);
			return true;
		},
		[](APlayerState& Player, uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError)
		{
			UDABankComponent* Bank = Player.FindComponentByClass<UDABankComponent>();
			if (!Bank)
			{
				OutError = TEXT("bank: player has no bank component");
				return false;
			}
			FDASavedBank Saved;
			return DABankPersistence::Read(SavedVersion, Data, Saved, OutError) && Bank->RestoreFromSave(Saved, OutError);
		});
}

// ---- Extension points ----

void UDAPersistenceSubsystem::RegisterPlayerSection(FName SectionId, uint32 Version, FPlayerSectionWriter Writer, FPlayerSectionReader Reader)
{
	if (SectionId.IsNone())
	{
		return;
	}
	FPlayerSectionHandler& Handler = PlayerSections.FindOrAdd(SectionId);
	Handler.Version = Version;
	Handler.Writer = MoveTemp(Writer);
	Handler.Reader = MoveTemp(Reader);
}

void UDAPersistenceSubsystem::RegisterWorldSection(FName SectionId, uint32 Version, FWorldSectionWriter Writer, FWorldSectionReader Reader)
{
	if (SectionId.IsNone())
	{
		return;
	}
	FWorldSectionHandler& Handler = WorldSections.FindOrAdd(SectionId);
	Handler.Version = Version;
	Handler.Writer = MoveTemp(Writer);
	Handler.Reader = MoveTemp(Reader);

	// Registered after the world loaded: hand over its saved data now.
	const int32 CarriedIndex = CarriedWorldSections.IndexOfByPredicate([SectionId](const FDASaveSection& Section) { return Section.Id == SectionId; });
	if (State == EDAPersistenceState::Running && CarriedIndex != INDEX_NONE && Handler.Reader)
	{
		const FDASaveSection& Saved = CarriedWorldSections[CarriedIndex];
		FString Error;
		if (Handler.Reader(Saved.Version, Saved.Data, Error))
		{
			CarriedWorldSections.RemoveAt(CarriedIndex);
		}
		else
		{
			UE_LOG(LogDAGameplay, Error, TEXT("Saving: world section %s could not be applied and is kept unchanged: %s"), *SectionId.ToString(), *Error);
		}
	}
}

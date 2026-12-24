// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Persistence/DALoginGate.h"
#include "Persistence/DASaveRecords.h"
#include "DAPersistenceSubsystem.generated.h"

class AController;
class AGameModeBase;
class APlayerController;
class APlayerState;
class FDAPersistenceCore;
class UDAMarketSubsystem;

/** Where server saving stands. */
UENUM(BlueprintType)
enum class EDAPersistenceState : uint8
{
	/** Turned off in settings, or not a server. Trading is never held back. */
	Disabled,
	/** Waiting to read the saved world. Markets are closed. */
	NotStarted,
	/** Loaded and saving. */
	Running,
	/** The saved world could not be used safely. Markets stay closed and nothing is written, so no data is lost. */
	Blocked,
	/** The final checkpoint was written; nothing more is saved this session. */
	ShutDown,
};

/**
 * Server-side saving of player inventories, worn gear, coin, town banks and regional markets.
 *
 * When it saves:
 *  - On start, before anyone can trade, it reads the saved world, imports each region's orders and claims,
 *    checks every region's conservation ledger and opens only the regions that pass.
 *  - On login it restores the player's inventory, coin, worn gear and town bank. Until that is done the player can't trade.
 *  - On logout the player is captured and a checkpoint follows within MinSecondsBetweenCheckpoints.
 *  - Every AutosaveIntervalSeconds, and on shutdown.
 *
 * Every save is one atomic world checkpoint followed by per-player files (see FDAPersistenceCore for why).
 * Players are keyed by their online unique ID; players with only a per-session fallback ID play normally but
 * nothing of theirs is saved.
 *
 * Other systems add their own data with RegisterPlayerSection / RegisterWorldSection (skills, the NPC
 * simulation). Register before the world begins play. Sections nobody registered are kept and written back.
 *
 * Server only. Configure in Project Settings > Game > DarkAge Server Saving.
 */
UCLASS()
class DAGAMEPLAY_API UDAPersistenceSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Writes a player section. Return false to write nothing for this player. */
	using FPlayerSectionWriter = TFunction<bool(const APlayerState& /*Player*/, TArray<uint8>& /*OutData*/)>;
	/** Applies a saved player section on login. Return false (with a reason) if it can't be applied. */
	using FPlayerSectionReader = TFunction<bool(APlayerState& /*Player*/, uint32 /*SavedVersion*/, const TArray<uint8>& /*Data*/, FString& /*OutError*/)>;
	using FWorldSectionWriter = TFunction<bool(TArray<uint8>& /*OutData*/)>;
	using FWorldSectionReader = TFunction<bool(uint32 /*SavedVersion*/, const TArray<uint8>& /*Data*/, FString& /*OutError*/)>;

	/** The world's persistence subsystem on the server, or null. */
	static UDAPersistenceSubsystem* GetServer(const UObject* WorldContextObject);

	/**
	 * True if this player may trade now: saving is off, or the player's saved state has been loaded (or they are a
	 * new player, or one whose ID is never saved). False while loading, and for a player whose save failed to load.
	 */
	static bool IsPlayerReadyToTrade(const APlayerState* PlayerState);

	/**
	 * True only if saving is running and this player's coin and bags are loaded and written with every checkpoint.
	 * Stricter than IsPlayerReadyToTrade: false when saving is off, for a session-only ID, and for a blocked player.
	 * Anything that moves coin between a player and saved world data (guild treasuries) needs this, or coins could
	 * be duplicated or lost on the next restart.
	 */
	static bool IsPlayerSaved(const APlayerState* PlayerState);

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	UFUNCTION(BlueprintPure, Category = "DA|Saving")
	EDAPersistenceState GetState() const { return State; }

	/** Writes a checkpoint now. False if saving is not running or the write failed (the previous save stays). */
	bool SaveNow(const FString& Reason);

	/**
	 * Adds a system's own data to each player's save. Register in Initialize or OnWorldBeginPlay: players are loaded
	 * once the world has begun play, and a section registered after a player loaded is not applied to them.
	 */
	void RegisterPlayerSection(FName SectionId, uint32 Version, FPlayerSectionWriter Writer, FPlayerSectionReader Reader);
	void RegisterWorldSection(FName SectionId, uint32 Version, FWorldSectionWriter Writer, FWorldSectionReader Reader);

private:
	enum class EPlayerLoad : uint8
	{
		/** Loaded (or new). Saved with every checkpoint. */
		Ready,
		/** Per-session fallback ID. Plays and trades; never saved. */
		Unsaved,
		/** The saved record could not be loaded or applied. Can't trade; never saved, so the record survives. */
		Blocked,
	};

	struct FTrackedPlayer
	{
		TWeakObjectPtr<APlayerState> PlayerState;
		FString Key;
		EPlayerLoad Load = EPlayerLoad::Blocked;
		/** Sections from the save that no registered handler read, written back unchanged. */
		TArray<FDASaveSection> CarriedSections;
	};

	struct FPlayerSectionHandler
	{
		uint32 Version = 0;
		FPlayerSectionWriter Writer;
		FPlayerSectionReader Reader;
	};

	struct FWorldSectionHandler
	{
		uint32 Version = 0;
		FWorldSectionWriter Writer;
		FWorldSectionReader Reader;
	};

	/** What players are wearing, as the player section DAEquipmentPersistence describes. */
	void RegisterWornGear();

	/** What players keep in the town bank, as the player section DABankPersistence describes. */
	void RegisterTownBank();

	bool IsServerWorld() const;
	bool IsSavingEnabledForWorld() const;
	FString GetSaveDirectory() const;

	/** Reads the saved world and opens the markets. Runs once, from world begin play or the first player load. */
	void EnsureStarted();

	void HandlePostLogin(AGameModeBase* GameMode, APlayerController* NewPlayer);
	/** Every subsystem and actor has begun play, so all sections are registered: loads whoever logged in before that. */
	void HandleWorldBegunPlay();
	void HandleLogout(AGameModeBase* GameMode, AController* Exiting);
	void HandleWorldBeginTearDown(UWorld* InWorld);
	void HandleEnginePreExit();
	void HandleAutosave();

	void LoadPlayerIfStarted(APlayerState& PlayerState);
	void LoadPlayer(APlayerState& PlayerState);
	bool CapturePlayer(const FTrackedPlayer& Tracked, FDAPlayerSaveRecord& OutRecord) const;
	FTrackedPlayer* FindTracked(const APlayerState* PlayerState);
	const FTrackedPlayer* FindTracked(const APlayerState* PlayerState) const;

	/** Saves soon after a logout, at most once per MinSecondsBetweenCheckpoints. */
	void RequestCheckpointSoon(const FString& Reason);

	/** Final save, then ShutDown. */
	void SaveForShutdown(const FString& Reason);

	UDAMarketSubsystem* GetMarkets() const;

	EDAPersistenceState State = EDAPersistenceState::Disabled;
	/** Shared, not unique, so this header needs no full type (the deleter is bound where it is made). */
	TSharedPtr<FDAPersistenceCore> Core;

	TArray<FTrackedPlayer> Players;
	/** Players who logged in before the world began play (the host), waiting to be loaded. */
	TDALoginGate<TWeakObjectPtr<APlayerState>> LoginGate;

	/** Saved markets not imported (region gone, or failed its checks). Written back unchanged. */
	TMap<FName, FDAMarketSaveRecord> CarriedMarkets;
	/** Saved world sections no registered handler read (yet). Written back unchanged; a late handler still gets them. */
	TArray<FDASaveSection> CarriedWorldSections;

	TMap<FName, FPlayerSectionHandler> PlayerSections;
	TMap<FName, FWorldSectionHandler> WorldSections;

	FTimerHandle AutosaveTimer;
	FTimerHandle PendingCheckpointTimer;
	double LastCheckpointSeconds = -1.0e9;

	FDelegateHandle PostLoginHandle;
	FDelegateHandle LogoutHandle;
	FDelegateHandle TearDownHandle;
	FDelegateHandle PreExitHandle;
	FDelegateHandle WorldBegunPlayHandle;
};

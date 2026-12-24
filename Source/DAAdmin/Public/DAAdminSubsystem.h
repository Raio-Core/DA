// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "Subsystems/WorldSubsystem.h"
#include "DAAdminCommands.h"
#include "DAAdminTypes.h"
#include "DAAdminSubsystem.generated.h"

class AGameModeBase;
struct FUniqueNetIdRepl;
class APlayerController;

/**
 * Server side of the admin suite, one per game world. Gives every player controller a UDAAdminComponent at login,
 * decides each player's role, runs commands through FDAAdminRegistry, and writes the audit log.
 * On a client world it exists but does nothing.
 */
UCLASS()
class DAADMIN_API UDAAdminSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDAAdminSubsystem* Get(const UObject* WorldContextObject);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	/** The ID used for role grants: the player state's unique net ID as a string, or empty. */
	static FString GetPlayerId(const APlayerController* PlayerController);

	/** Display name for messages and the audit log. */
	static FString GetPlayerName(const APlayerController* PlayerController);

	/**
	 * Server only: tells a remote player why they are being removed, then kicks them. Without the message first the
	 * client only sees "connection lost". False for a local player or when there is no game session.
	 */
	static bool RemovePlayer(APlayerController* PlayerController, const FString& Message);

	/** Works out a player's role from session grants, standing grants and the development rules. Server only. */
	EDAAdminRole ResolveRole(const APlayerController* PlayerController) const;

	/**
	 * Grants a role now and saves it (players with a platform ID keep it across restarts; Player removes the saved
	 * grant). By names who gave it, for the file.
	 */
	void SetSessionRole(APlayerController* PlayerController, EDAAdminRole NewRole, const FString& By = FString());

	/**
	 * Runs one command line on the server. Caller is null for the dedicated server's own console, which counts as
	 * Owner. Writes the audit log. Server only.
	 */
	FDAAdminResult RunCommand(APlayerController* Caller, const FString& Line);

	bool IsServerWorld() const;

	/** Remembers an actor an admin spawned, so "da despawn spawned" can clear them all. */
	void TrackSpawned(AActor* Actor);

	/** Destroys every admin-spawned actor still alive. Returns how many. */
	int32 DestroySpawned();

	/** Sends each staff member with overlays on their labels and HUD lines. Runs on a timer. */
	void PushOverlays();

	/** The prop a staff member is editing with nudge/rot/scale/dup/del. */
	AActor* GetSelected(const APlayerController* PlayerController) const;
	void SetSelected(const APlayerController* PlayerController, AActor* Actor);

	/** Folder for this map's admin files: Saved/DAAdmin/<map>/. */
	FString GetMapSaveDir() const;

	// ---- Moderation (saved in Saved/DAAdmin/Moderation.json) ----

	/** Bans a player ID until Until (FDateTime(0) = permanent) and kicks them if online. */
	void Ban(const FString& PlayerId, const FString& Name, const FString& Reason, const FString& By, FDateTime Until);
	bool Unban(const FString& PlayerIdOrName);

	/** Mutes are saved here and pushed to chat, which refuses the player's lines until the mute runs out. */
	void Mute(const FString& PlayerId, const FString& Name, const FString& Reason, const FString& By, FDateTime Until);
	bool Unmute(const FString& PlayerIdOrName);
	bool IsMuted(const FString& PlayerId) const;

	/** Live (not expired) bans or mutes, as lines for the console. */
	TArray<FString> DescribeSanctions(bool bBans) const;

	/** Saved in-game role grants, as lines. */
	TArray<FString> DescribeSavedRoles() const;

	/** Keeps a loaded asset (an enemy definition) alive while things spawned from it exist. */
	void KeepAlive(UObject* Object);

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	void HandlePostLogin(AGameModeBase* GameMode, APlayerController* NewPlayer);
	void EnsureAdminComponent(APlayerController* PlayerController);
	/** Tells chat how long PlayerId stays muted (0 lifts it), from the saved mutes. */
	void PushMuteToChat(const FString& PlayerId);
	void WriteAudit(APlayerController* Caller, EDAAdminRole Role, const FString& Line, const FDAAdminResult& Result) const;

	/** Roles given in game with "da role", keyed by player ID. Not saved. */
	TMap<FString, EDAAdminRole> SessionRoles;

	FDelegateHandle PostLoginHandle;
	FTimerHandle OverlayTimer;

	void HandlePreLogin(AGameModeBase* GameMode, const FUniqueNetIdRepl& NewPlayer, FString& ErrorMessage);
	void LoadModeration();
	void SaveModeration() const;
	FString ModerationPath() const;

	FDelegateHandle PreLoginHandle;
	TSharedPtr<struct FDAAdminModerationFile> Moderation;
	bool bModerationLoaded = false;

	TArray<TWeakObjectPtr<AActor>> SpawnedActors;
	TMap<TWeakObjectPtr<const APlayerController>, TWeakObjectPtr<AActor>> Selected;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UObject>> KeptAlive;
};

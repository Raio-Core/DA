// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "DAPersistenceSettings.generated.h"

/**
 * Project Settings > Game > DarkAge Server Saving. Saved to Config/DefaultGame.ini.
 * Private to DAGameplay (its DeveloperSettings dependency is private); other modules use UDAPersistenceSubsystem.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DarkAge Server Saving"))
class UDAPersistenceSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	/** Turns server saving off entirely. Markets then open at once and nothing is loaded or written. */
	UPROPERTY(Config, EditAnywhere, Category = "Saving")
	bool bPersistenceEnabled = true;

	/** Save in Play In Editor too, into a separate folder so test sessions never touch a real server's data. */
	UPROPERTY(Config, EditAnywhere, Category = "Saving")
	bool bPersistInPIE = true;

	/** Seconds between automatic checkpoints. 0 turns autosave off (logout and shutdown still save). */
	UPROPERTY(Config, EditAnywhere, Category = "Saving", meta = (ClampMin = "0", UIMin = "0", Units = "s"))
	float AutosaveIntervalSeconds = 300.f;

	/** Shortest gap between checkpoints started by logouts, so a crowd leaving at once costs one write. */
	UPROPERTY(Config, EditAnywhere, Category = "Saving", meta = (ClampMin = "0", UIMin = "0", Units = "s"))
	float MinSecondsBetweenCheckpoints = 2.f;

	/** Folder under the project's Saved folder for a dedicated or listen server. */
	UPROPERTY(Config, EditAnywhere, Category = "Saving")
	FString SaveFolderName = TEXT("DarkAgeServer");

	/** Folder under the project's Saved folder for Play In Editor. */
	UPROPERTY(Config, EditAnywhere, Category = "Saving")
	FString PIESaveFolderName = TEXT("DarkAgeServer_PIE");
};

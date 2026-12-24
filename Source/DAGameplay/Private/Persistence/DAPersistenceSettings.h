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

	/**
	 * Save what players keep in the town bank, items and coin. Off: a bank is emptied by logout and restart.
	 * A bank already in a save is still loaded, but is gone after the next save.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Town Bank")
	bool bSaveTownBank = true;

	/**
	 * Save what players are wearing. Off: worn gear is lost at logout and restart (bags are still saved).
	 * Gear already in a save is still put back on.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Worn Gear")
	bool bSaveWornGear = true;

	/**
	 * Which gear slots are saved, by slot name in the equipment layout. Unticked: whatever is worn there is lost at
	 * logout and restart. A slot that isn't listed is saved, so a new layout slot needs no entry here.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Worn Gear", meta = (EditCondition = "bSaveWornGear"))
	TMap<FName, bool> SavedGearSlots = {
		{ TEXT("Head"), true }, { TEXT("Chest"), true }, { TEXT("Hands"), true }, { TEXT("Legs"), true }, { TEXT("Feet"), true },
		{ TEXT("MainHand"), true }, { TEXT("OffHand"), true }, { TEXT("Neck"), true }, { TEXT("Ring1"), true }, { TEXT("Ring2"), true },
		{ TEXT("Tether1"), true }, { TEXT("Tether2"), true }, { TEXT("Tether3"), true },
	};
};

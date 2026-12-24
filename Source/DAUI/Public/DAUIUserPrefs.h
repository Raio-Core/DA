// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAGraphicsPresets.h"
#include "InputCoreTypes.h"
#include "UObject/Object.h"
#include "DAUIUserPrefs.generated.h"

/** The screen hotkeys the player can rebind, in the order the settings screen lists them. */
UENUM()
enum class EDAUIHotkey : uint8
{
	Interact,
	Character,
	Market,
	Map,
	Bounties,
	Quests,
	Hirelings,
	Build,
	/** Puts away the hint on the HUD. */
	DismissHint,
	/** Try to pick the pocket of the person in front of you (the server judges it). */
	Steal,
	Count UMETA(Hidden),
};

/** Which deaths the player wants explained. */
UENUM()
enum class EDADeathReplayChoice : uint8
{
	Off,
	/** Deaths to enemies and the world. */
	AgainstEnemies,
	/** Deaths to other players too. */
	Always,
	Count UMETA(Hidden),
};

/**
 * The player's own choices for the screens and sound, saved per machine in GameUserSettings.ini (next to the engine's
 * graphics settings). Client only; nothing here reaches the server. Use the class default object:
 * GetMutableDefault<UDAUIUserPrefs>(), then SaveConfig().
 */
UCLASS(Config = GameUserSettings)
class DAUI_API UDAUIUserPrefs : public UObject
{
	GENERATED_BODY()

public:
	UDAUIUserPrefs();

	/** Volumes, 0..1. Master scales every sound; the others reach DAAudio directly, and any sound classes set in Project Settings > DarkAge UI. */
	UPROPERTY(Config) float MasterVolume = 1.f;
	UPROPERTY(Config) float MusicVolume = 0.8f;
	UPROPERTY(Config) float EffectsVolume = 1.f;
	UPROPERTY(Config) float AmbientVolume = 1.f;
	UPROPERTY(Config) float VoiceVolume = 1.f;

	/** Show the tracked quests at the top right of the screen. */
	UPROPERTY(Config) bool bShowQuestTracker = true;

	/** Show the first-hour guide (tracker entry and hints from townspeople) until it is finished. */
	UPROPERTY(Config) bool bShowGuide = true;

	/** Damage numbers over hits, where the project allows them. */
	UPROPERTY(Config) bool bShowDamageNumbers = true;

	/** The camera shakes when blows land. */
	UPROPERTY(Config) bool bCameraShake = true;
	/** Frost creeping in from the screen edges when cold. The icons and meter stay either way. */
	UPROPERTY(Config) bool bShowWeatherFrost = true;

	/** The chat tips on the first cold and the first soaking have been shown on this machine. */
	UPROPERTY(Config) bool bSeenColdTip = false;
	UPROPERTY(Config) bool bSeenWetTip = false;
	// Graphics choices the engine's own settings have no place for. See UDAGraphicsSubsystem.

	/** Set once a preset was picked for this computer or the player pressed Apply, so auto-detect never overrides a choice. */
	UPROPERTY(Config) bool bGraphicsDetected = false;
	UPROPERTY(Config) EDAUpscaler Upscaler = EDAUpscaler::TSR;
	UPROPERTY(Config) bool bPerformanceSavings = true;

	/** The graphics card to run on, -1 = the engine chooses. The name is kept to notice when another one was used. */
	UPROPERTY(Config) int32 GraphicsCardIndex = INDEX_NONE;
	UPROPERTY(Config) FString GraphicsCardName;

	/** Whose killings are played back, where the server's rules send a replay at all. */
	UPROPERTY(Config) EDADeathReplayChoice DeathReplay = EDADeathReplayChoice::AgainstEnemies;

	/** Hotkeys, indexed by EDAUIHotkey. Missing or invalid entries fall back to the defaults. */
	UPROPERTY(Config) TArray<FKey> Hotkeys;

	FKey GetHotkey(EDAUIHotkey Which) const;

	/** Sets Which to Key. If another hotkey already uses Key, the two swap so no key opens two things. */
	void SetHotkey(EDAUIHotkey Which, const FKey& Key);

	void ResetHotkeys();

	static FKey DefaultHotkey(EDAUIHotkey Which);
	static FText HotkeyName(EDAUIHotkey Which);

	static UDAUIUserPrefs& Get() { return *GetMutableDefault<UDAUIUserPrefs>(); }
};

namespace DAUIAudio
{
	/** Applies the saved volumes: Master scales the whole game unless a master class is set; the rest go through the mix. */
	DAUI_API void Apply(const UObject* WorldContext);
}

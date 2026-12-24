// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DADialogue.h"
#include "DAUISubsystem.generated.h"

class ADASimulationNpc;
class APawn;
class APlayerController;
class UDAQuestComponent;
class UDAStallComponent;
class UDAUIBuildMode;
class UDAUIDialogueWindow;
class UDADeathReplayComponent;
class UDAUIDamageNumbers;
class UDAUIDeathReplay;
class UDAUINameplates;
class UDAUIRoot;
class UDAUIHud;
class UDAUITheme;

/**
 * Owns the on-screen window for the local player: creates it once the player state exists, opens it with the screen
 * hotkeys (I character, L quests, B market, M map, J bounties, H hirelings; rebindable in Settings) and closes it with
 * Escape, which opens Settings when nothing is open. Reading a job board opens the Job board tab. Also shows the combat HUD and the
 * interaction prompt: the actor in front of the player that implements IDAInteractable is offered with E.
 * G turns build mode on and off (UDAUIBuildMode); Escape leaves it too.
 * Minimap keys (Project Settings > DarkAge UI - Minimap): N shows/hides it, Shift+N edits its layout, = and - zoom.
 * Names float over nearby NPC bodies, and talking to one opens the talk window when the server's answer arrives; it
 * closes with Farewell, Escape, or by walking away.
 * Runs only where there is a local player, never on a dedicated server.
 */
UCLASS(Config = Game)
class DAUI_API UDAUISubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	/** Opens tab Index, or closes the window if that tab is already showing. */
	void ToggleTab(int32 Index);
	void CloseWindow();
	bool IsWindowOpen() const { return bOpen; }

	/** Edit the minimap's place and size with the mouse, or finish (and save). */
	void SetMinimapLayoutMode(bool bOn);
	bool IsMinimapLayoutMode() const;

	/** Turns build mode on or off, closing any window first. */
	void ToggleBuildMode();
	bool IsBuilding() const;

	/** Hides the talk window and gives input back to the game. */
	void CloseDialogue();
	bool IsDialogueOpen() const { return bDialogueOpen; }

	/** Opens the tab showing PanelClass, or closes the window if that tab is already showing. Does nothing if no tab shows it. */
	void TogglePanel(const UClass* PanelClass);

	/** Opens the tab showing PanelClass (never closes). */
	void OpenPanel(const UClass* PanelClass);

	/** While the settings screen waits for a key to bind, the screen hotkeys are ignored. */
	void SetKeyCaptureActive(bool bActive) { bKeyCapture = bActive; }

protected:
	/** The window class; set a Blueprint subclass here to change the screens. */
	UPROPERTY(Config)
	TSoftClassPtr<UDAUIRoot> RootClass;

private:
	void TryCreate();
	void BindKeys(APlayerController* PC);
	void OpenTab(int32 Index);
	/** Reads the rebindable screen hotkeys (UDAUIUserPrefs) each frame, so a rebind takes effect at once. */
	void PollHotkeys(APlayerController* PC);
	/** Escape: closes the talk window or the open screen, or opens Settings when nothing is open. */
	void HandleEscape();
	void HandleMinimapToggleKey();
	void MinimapZoomIn();
	void MinimapZoomOut();
	void UpdateInteraction();
	void Interact();
	/** Asks the server to pick the pocket of whoever is in front of you. Only the target is sent. */
	void Steal();
	void BindQuests(APlayerController* PC);
	void BindStalls(APlayerController* PC);
	void SetMenuInput(bool bMenu);
	/** Listens for replays, and starts a waiting one when the player wakes. */
	void UpdateDeathReplay(APlayerController* PC);
	void HandleDeathReplay();
	void ForgetDeathReplay();
	/** Closes the talk window when the NPC is gone, dead, or too far away. */
	void CheckDialogueRange();

	UFUNCTION()
	void HandleDialogue(const FDADialogueResult& Dialogue);

	/** Escort news (they follow, they lost you, they arrived) as a HUD toast, whatever screen is open. */
	UFUNCTION()
	void HandleQuestResult(int64 QuestId, EDAQuestResult Result);

	/** A job board answer: hand it to the job board screen and open it. */
	UFUNCTION()
	void HandleBoard(FName Region, const TArray<FDAQuestView>& Offers);

	/** The player used a market stall: open the stall screen on that town. */
	UFUNCTION()
	void HandleStallOpened(FName Town);

	UPROPERTY(Transient)
	TObjectPtr<UDAUIRoot> Root;

	UPROPERTY(Transient)
	TObjectPtr<UDAUIHud> Hud;

	UPROPERTY(Transient)
	TObjectPtr<const UDAUITheme> Theme;

	UPROPERTY(Transient)
	TObjectPtr<UDAUINameplates> Nameplates;

	UPROPERTY(Transient)
	TObjectPtr<UDAUIDamageNumbers> DamageNumbers;

	UPROPERTY(Transient)
	TObjectPtr<UDAUIDeathReplay> DeathReplay;

	TWeakObjectPtr<UDADeathReplayComponent> BoundReplays;
	FDelegateHandle ReplayHandle;
	/** The body the player died in: a replay waits until they have another. */
	TWeakObjectPtr<APawn> DiedAs;
	bool bReplayWaiting = false;

	UPROPERTY(Transient)
	TObjectPtr<UDAUIDialogueWindow> Dialogue;

	UPROPERTY(Transient)
	TObjectPtr<UDAUIBuildMode> BuildMode;

	TWeakObjectPtr<UDAQuestComponent> BoundQuests;
	TWeakObjectPtr<UDAStallComponent> BoundStalls;
	/** The body being talked to, if it is near enough to have one on this machine. */
	TWeakObjectPtr<ADASimulationNpc> DialogueNpc;
	bool bDialogueOpen = false;

	/** The actor the prompt currently offers. Weak: it can be destroyed between ticks. */
	TWeakObjectPtr<AActor> InteractTarget;
	float SecondsSinceInteractScan = 0.f;

	TWeakObjectPtr<APlayerController> BoundController;
	bool bOpen = false;
	bool bKeysBound = false;
	bool bKeyCapture = false;
};

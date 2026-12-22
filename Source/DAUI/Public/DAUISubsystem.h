// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DADialogue.h"
#include "DAUISubsystem.generated.h"

class ADASimulationNpc;
class APlayerController;
class UDAQuestComponent;
class UDAUIDialogueWindow;
class UDAUINameplates;
class UDAUIRoot;
class UDAUIHud;
class UDAUITheme;

/**
 * Owns the on-screen window for the local player: creates it once the player state exists, opens it with
 * the I (character), B (market), M (map) and J (bounties) keys and closes it with Escape. Also shows the combat HUD and the
 * interaction prompt: the actor in front of the player that implements IDAInteractable is offered with E.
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

	/** Hides the talk window and gives input back to the game. */
	void CloseDialogue();
	bool IsDialogueOpen() const { return bDialogueOpen; }

	/** Tab order of the default window. */
	static constexpr int32 CharacterTab = 0;
	static constexpr int32 MarketTab = 2;
	static constexpr int32 BankTab = 3;
	static constexpr int32 MapTab = 4;
	static constexpr int32 BountyTab = 5;

protected:
	/** The window class; set a Blueprint subclass here to change the screens. */
	UPROPERTY(Config)
	TSoftClassPtr<UDAUIRoot> RootClass;

private:
	void TryCreate();
	void BindKeys(APlayerController* PC);
	void OpenTab(int32 Index);
	void ToggleCharacter() { ToggleTab(CharacterTab); }
	void ToggleMarket() { ToggleTab(MarketTab); }
	void ToggleMap() { ToggleTab(MapTab); }
	void ToggleBounties() { ToggleTab(BountyTab); }
	void HandleMinimapToggleKey();
	void MinimapZoomIn();
	void MinimapZoomOut();
	void UpdateInteraction();
	void Interact();
	void BindQuests(APlayerController* PC);
	void SetMenuInput(bool bMenu);
	/** Closes the talk window when the NPC is gone, dead, or too far away. */
	void CheckDialogueRange();

	UFUNCTION()
	void HandleDialogue(const FDADialogueResult& Dialogue);

	UPROPERTY(Transient)
	TObjectPtr<UDAUIRoot> Root;

	UPROPERTY(Transient)
	TObjectPtr<UDAUIHud> Hud;

	UPROPERTY(Transient)
	TObjectPtr<const UDAUITheme> Theme;

	UPROPERTY(Transient)
	TObjectPtr<UDAUINameplates> Nameplates;

	UPROPERTY(Transient)
	TObjectPtr<UDAUIDialogueWindow> Dialogue;

	TWeakObjectPtr<UDAQuestComponent> BoundQuests;
	/** The body being talked to, if it is near enough to have one on this machine. */
	TWeakObjectPtr<ADASimulationNpc> DialogueNpc;
	bool bDialogueOpen = false;

	/** The actor the prompt currently offers. Weak: it can be destroyed between ticks. */
	TWeakObjectPtr<AActor> InteractTarget;
	float SecondsSinceInteractScan = 0.f;

	TWeakObjectPtr<APlayerController> BoundController;
	bool bOpen = false;
	bool bKeysBound = false;
};

// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DAUIHud.generated.h"

class ADAPlayerState;
class UAbilitySystemComponent;
class UDAUIMinimap;
class UDAUIPartyFrame;
class UDAUIWeatherWidget;
class UProgressBar;
class UTextBlock;
class UVerticalBox;
class UDAUIEscortMarker;

/**
 * The always-on combat HUD: health (with shield), stamina, how much the carried shield can still take, mana when the character has any, a dodge indicator that
 * lights while the invulnerability window is open, the interaction prompt and the party frame (top left). Read-only: it polls the local
 * player's ability system and never changes anything. Created by UDAUISubsystem.
 */
UCLASS()
class DAUI_API UDAUIHud : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Shown below the crosshair as a key cap and a label, for example [E] Talk to Mira. An empty Prompt hides it. */
	void SetInteractionPrompt(const FText& Key, const FText& Prompt);
	void SetInteractionPrompt(const FText& Prompt) { SetInteractionPrompt(FText::GetEmpty(), Prompt); }

	/** Shows a transient notification toast near the bottom-center of the HUD. */
	UFUNCTION(BlueprintCallable, Category = "DA|UI")
	void PushToast(const FText& Message, float DurationSeconds = 3.5f);

	/** The corner minimap, or null before the HUD is built. */
	UDAUIMinimap* GetMinimap() const { return Minimap; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	UPROPERTY(Transient) TObjectPtr<UProgressBar> HealthBar;
	UPROPERTY(Transient) TObjectPtr<UProgressBar> ShieldBar;
	UPROPERTY(Transient) TObjectPtr<UProgressBar> StaminaBar;
	UPROPERTY(Transient) TObjectPtr<UProgressBar> PostureBar;
	UPROPERTY(Transient) TObjectPtr<UProgressBar> ManaBar;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> HealthText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> StaminaText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> PostureText;
	/** The carried shield's durability. ShieldBar above is the magical ward on top of health, not this. */
	UPROPERTY(Transient) TObjectPtr<UProgressBar> ShieldDurabilityBar;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ShieldDurabilityText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> DodgeText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> CombatStatusText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SupplyText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> PromptText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> PromptKeyText;
	UPROPERTY(Transient) TObjectPtr<UWidget> PromptKeyCap;
	UPROPERTY(Transient) TObjectPtr<UWidget> PromptBox;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> HintText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> HintKeyText;
	UPROPERTY(Transient) TObjectPtr<UWidget> HintBox;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ToastText;
	UPROPERTY(Transient) TObjectPtr<UWidget> ToastBox;
	/** Top-right list: the first-hour guide's step while it runs, then the quests the player is working on. */
	UPROPERTY(Transient) TObjectPtr<UWidget> TrackerBox;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> TrackerTitle;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> TrackerList;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ControlsText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> WorldClockText;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> LockOnBox;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> LockOnNameText;
	UPROPERTY(Transient) TObjectPtr<UProgressBar> LockOnHealthBar;
	UPROPERTY(Transient) TObjectPtr<UDAUIMinimap> Minimap;
	UPROPERTY(Transient) TObjectPtr<UDAUIPartyFrame> PartyFrame;
	/** Cold, wet and warm signs beside the stamina bar, and frost on the screen edges. */
	UPROPERTY(Transient) TObjectPtr<UDAUIWeatherWidget> WeatherSigns;
	/** The next step of an escort, with an arrow to it. Hides itself when there is none. */
	UPROPERTY(Transient) TObjectPtr<UDAUIEscortMarker> EscortMarker;

	float ToastTimeRemaining = 0.f;
	float SecondsSinceTrackerUpdate = 1000.f;
	/** What the tracker last drew, so it only rebuilds when something changed. */
	FString TrackerSignature;

	void UpdateTracker();
	void UpdateShieldDurability(const ADAPlayerState& PlayerState, const UAbilitySystemComponent& AbilitySystem);

	/** The guide's one-line hint, if there is one to show. */
	void UpdateHint(float DeltaSeconds);
};

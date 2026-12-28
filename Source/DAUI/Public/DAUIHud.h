// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DAUIHudLogic.h"
#include "DAUIHud.generated.h"

class ADAPlayerState;
class UAbilitySystemComponent;
class UBorder;
class UDAUIEscortMarker;
class UDAUIMinimap;
class UDAUIPartyFrame;
class UDAUIWeatherWidget;
class UImage;
class UMaterialInstanceDynamic;
class UProgressBar;
class UTextBlock;
class UVerticalBox;

/**
 * The always-on DarkAge RPG HUD:
 * - Bottom-left sculpted Alchemical Vitality Orb (driven by live liquid shader when BasicRPGUIStarterKit is present,
 *   with built-in crimson crest fallback, low-health cardiac pulse, and ward shimmer) paired with layered dark-iron
 *   combat gauges featuring smooth damage/stamina drain ghost trails and 25% tick hash marks.
 * - Bottom-center Forged-Hex Tactical Action Dock (5 hexagonal slots with radial cooldown sweeps, live shield/bandage/
 *   poultice item icons, stack badges, and keycaps).
 * - Top-center World Chronicle Plaque & Boss/Target Lock-On Plate with cleaned display names and damage trail bar.
 * - Right-edge Quest Tracker, Interaction Prompt, Guide Hints, Toasts, Corner Minimap, and Top-Left Party Frame.
 *
 * Purely read-only client presentation: polls replicated ADAPlayerState / AbilitySystem attributes and never mutates gameplay state.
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
	// ---- Sculpted Vitality Orb ----
	UPROPERTY(Transient) TObjectPtr<UImage> OrbBackImage;
	UPROPERTY(Transient) TObjectPtr<UImage> OrbLiquidImage;
	UPROPERTY(Transient) TObjectPtr<UProgressBar> OrbFallbackBar;
	UPROPERTY(Transient) TObjectPtr<UImage> OrbGlassImage;
	UPROPERTY(Transient) TObjectPtr<UImage> OrbFrameImage;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> VitalityOrbMID;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> OrbValueText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> OrbSubText;

	// ---- Layered Combat Gauges & Damage/Drain Ghost Trails ----
	UPROPERTY(Transient) TObjectPtr<UProgressBar> HealthTrailBar;
	UPROPERTY(Transient) TObjectPtr<UProgressBar> HealthBar;
	UPROPERTY(Transient) TObjectPtr<UProgressBar> ShieldBar;
	UPROPERTY(Transient) TObjectPtr<UProgressBar> StaminaTrailBar;
	UPROPERTY(Transient) TObjectPtr<UProgressBar> StaminaBar;
	UPROPERTY(Transient) TObjectPtr<UProgressBar> PostureBar;
	UPROPERTY(Transient) TObjectPtr<UWidget> ManaRow;
	UPROPERTY(Transient) TObjectPtr<UProgressBar> ManaBar;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ManaText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> HealthText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> StaminaText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> PostureText;
	/** The carried shield's durability. ShieldBar above is the magical ward on top of health, not this. */
	UPROPERTY(Transient) TObjectPtr<UWidget> ShieldDurabilityRow;
	UPROPERTY(Transient) TObjectPtr<UProgressBar> ShieldDurabilityBar;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ShieldDurabilityText;
	UPROPERTY(Transient) TObjectPtr<UBorder> CombatStatusPill;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> CombatStatusText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> DodgeText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SupplyText;

	// ---- Forged-Hex Tactical Action Dock (0=Dodge, 1=Guard, 2=Bandage, 3=Poultice, 4=LockOn) ----
	UPROPERTY(Transient) TArray<TObjectPtr<UImage>> HexFrameImages;
	UPROPERTY(Transient) TArray<TObjectPtr<UImage>> HexIconImages;
	UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> HexGlyphTexts;
	UPROPERTY(Transient) TArray<TObjectPtr<UImage>> HexCooldownImages;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> HexCooldownMIDs;
	UPROPERTY(Transient) TArray<TObjectPtr<UBorder>> HexBadgePills;
	UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> HexBadgeTexts;

	// ---- Prompts, Banners, Tracker & Overlays ----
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
	UPROPERTY(Transient) TObjectPtr<UWidget> LockOnBox;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> LockOnNameText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> LockOnHpText;
	UPROPERTY(Transient) TObjectPtr<UProgressBar> LockOnTrailBar;
	UPROPERTY(Transient) TObjectPtr<UProgressBar> LockOnHealthBar;
	UPROPERTY(Transient) TObjectPtr<UDAUIMinimap> Minimap;
	UPROPERTY(Transient) TObjectPtr<UDAUIPartyFrame> PartyFrame;
	/** Cold, wet and warm signs beside the stamina bar, and frost on the screen edges. */
	UPROPERTY(Transient) TObjectPtr<UDAUIWeatherWidget> WeatherSigns;
	/** The next step of an escort, with an arrow to it. Hides itself when there is none. */
	UPROPERTY(Transient) TObjectPtr<UDAUIEscortMarker> EscortMarker;

	DAUIHudLogic::FDATrailingBarState HealthTrailState;
	DAUIHudLogic::FDATrailingBarState StaminaTrailState;
	DAUIHudLogic::FDATrailingBarState LockOnTrailState;
	TWeakObjectPtr<AActor> LastLockOnTarget;
	float HudElapsedSeconds = 0.f;
	float DodgePeakCooldown = 0.f;
	FName CachedShieldIconId;
	bool bStaticHexIconsLoaded = false;

	float ToastTimeRemaining = 0.f;
	float SecondsSinceTrackerUpdate = 1000.f;
	/** What the tracker last drew, so it only rebuilds when something changed. */
	FString TrackerSignature;

	void UpdateTracker();
	void UpdateShieldDurability(const ADAPlayerState& PlayerState, const UAbilitySystemComponent& AbilitySystem);
	void UpdateTacticalHexDock(
		const ADAPlayerState& PlayerState,
		const UAbilitySystemComponent& AbilitySystem,
		DAUIHudLogic::EDodgeState DodgeState,
		float DodgeCooldownRemaining,
		bool bHasLockOn);

	/** The guide's one-line hint, if there is one to show. */
	void UpdateHint(float DeltaSeconds);
};

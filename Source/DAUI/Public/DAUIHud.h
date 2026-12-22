// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DAUIHud.generated.h"

class UDAUIMinimap;
class UDAUIPartyFrame;
class UProgressBar;
class UTextBlock;
class UVerticalBox;

/**
 * The always-on combat HUD: health (with shield), stamina, mana when the character has any, a dodge indicator that
 * lights while the invulnerability window is open, the interaction prompt and the party frame (top left). Read-only: it polls the local
 * player's ability system and never changes anything. Created by UDAUISubsystem.
 */
UCLASS()
class DAUI_API UDAUIHud : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Text under the crosshair, for example "[E] Talk to Mira". Empty hides it. */
	void SetInteractionPrompt(const FText& Prompt);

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
	UPROPERTY(Transient) TObjectPtr<UTextBlock> DodgeText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> CombatStatusText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SupplyText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> PromptText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ToastText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ControlsText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> WorldClockText;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> LockOnBox;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> LockOnNameText;
	UPROPERTY(Transient) TObjectPtr<UProgressBar> LockOnHealthBar;
	UPROPERTY(Transient) TObjectPtr<UDAUIMinimap> Minimap;
	UPROPERTY(Transient) TObjectPtr<UDAUIPartyFrame> PartyFrame;

	float ToastTimeRemaining = 0.f;
};

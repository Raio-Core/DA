// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DAUIHud.generated.h"

class UDAUIMinimap;
class UProgressBar;
class UTextBlock;

/**
 * The always-on combat HUD: health (with shield), stamina, mana when the character has any, a dodge indicator that
 * lights while the invulnerability window is open, the interaction prompt and the corner minimap (UDAUIMinimap).
 * Read-only: it polls the local player's ability system and never changes anything. Created by UDAUISubsystem.
 */
UCLASS()
class DAUI_API UDAUIHud : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Text under the crosshair, for example "[E] Talk to Mira". Empty hides it. */
	void SetInteractionPrompt(const FText& Prompt);

	/** The corner minimap, or null when Project Settings > DarkAge UI turns it off. */
	UDAUIMinimap* GetMinimap() const { return Minimap; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	UPROPERTY(Transient) TObjectPtr<UProgressBar> HealthBar;
	UPROPERTY(Transient) TObjectPtr<UProgressBar> ShieldBar;
	UPROPERTY(Transient) TObjectPtr<UProgressBar> StaminaBar;
	UPROPERTY(Transient) TObjectPtr<UProgressBar> ManaBar;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> HealthText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> StaminaText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> DodgeText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> PromptText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> CompassText;
	UPROPERTY(Transient) TObjectPtr<UDAUIMinimap> Minimap;
};

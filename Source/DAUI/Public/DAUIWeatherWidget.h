// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DAUIWeatherWidget.generated.h"

class UDAWeatherStatusComponent;

/**
 * Tells the player why their stamina is shrinking: cold, wet and hot signs and an exposure meter beside the stamina
 * bar, frost on the screen edges that swells with each breath, and a chat tip the first time. Covers the whole screen
 * and draws itself, so no art is needed. Look and thresholds: Project Settings > DarkAge UI > Weather.
 *
 * Reads the owner's UDAWeatherStatusComponent and changes nothing in the game. Created by UDAUIHud.
 * To see it without waiting for winter: DA.UI.PreviewChill 0.8 and DA.UI.PreviewWetness 0.5 in the console (-1 = off).
 */
UCLASS()
class DAUI_API UDAUIWeatherWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** The bar the signs sit beside (when the settings ask for that). */
	void SetStaminaBar(UWidget* InBar) { StaminaBar = InBar; }

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	const UDAWeatherStatusComponent* FindStatus();
	void UpdateOrigin(const FGeometry& MyGeometry);
	/** Sends the chat tips. Only for real exposure, never for the preview. */
	void UpdateTips(float Chill, float Wetness);
	bool SendTip(const FText& Tip) const;

	TWeakObjectPtr<UWidget> StaminaBar;
	TWeakObjectPtr<const UDAWeatherStatusComponent> CachedStatus;
	float SecondsToSearch = 0.f;

	/** What the signs offset from, in this widget's own space. */
	FVector2D SignOrigin = FVector2D::ZeroVector;
	bool bHasOrigin = false;

	/** Eased towards the server's numbers, which arrive once a second. */
	float ShownChill = 0.f;
	float ShownWetness = 0.f;
	bool bShownNearFire = false;
	bool bShownHotFood = false;
	double BreathClock = 0.0;

	bool bColdTipDone = false;
	bool bWetTipDone = false;

	FSlateBrush FillBrush;
	FSlateBrush DiscBrush;
};

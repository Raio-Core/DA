// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Combat/DACombatFeedback.h"
#include "DAUIDamageNumbers.generated.h"

class UCanvasPanel;
class UTextBlock;

/**
 * Damage numbers over the hits UDACombatFeedbackSubsystem plays. Looks and limits are in Project Settings > DarkAge
 * Combat > Feedback; the player's own switch is in Settings > Interface. Created by UDAUISubsystem under the HUD.
 */
UCLASS()
class DAUI_API UDAUIDamageNumbers : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	struct FNumber
	{
		FVector Location = FVector::ZeroVector;
		FDADamageNumberStyle Style;
		int32 Damage = 0;
		float Age = 0.f;
		/** Which way it drifts, so numbers from quick blows don't cover each other. */
		float Side = 1.f;
	};

	void HandleHit(const FDAHitFeedback& Hit, bool bTaken);
	void Dress(UTextBlock& Label, const FNumber& Number) const;

	UPROPERTY(Transient) TObjectPtr<UCanvasPanel> Canvas;
	/** One label per number, in the same order; the rest are hidden. */
	UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> Pool;

	TArray<FNumber> Numbers;
	FDelegateHandle HitHandle;
	float NextSide = 1.f;
};

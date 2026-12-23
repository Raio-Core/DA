// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DANpcTypes.h"
#include "DAUIEscortMarker.generated.h"

class ADASimulationNpc;
class UTextBlock;

/**
 * One line at the top of the HUD while the player has an NPC to walk somewhere: an arrow that turns towards the next
 * place to go, what to do there, and how far it is. Reads the quest log view only. The HUD drives it through Refresh,
 * because a collapsed widget does not tick.
 */
UCLASS()
class DAUI_API UDAUIEscortMarker : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Looks at the log again and turns the arrow; hides the line when there is no escort to walk. */
	void Refresh(float DeltaSeconds);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	/** The escorted NPC's body on this machine, looked up a couple of times a second. */
	const ADASimulationNpc* FindBody(FDANpcId Npc, float DeltaSeconds);

	UPROPERTY(Transient) TObjectPtr<UTextBlock> StepText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> DistanceText;

	TWeakObjectPtr<ADASimulationNpc> Body;
	float SecondsSinceSearch = 1000.f;
	float ArrowAngle = 0.f;
};

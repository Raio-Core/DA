// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAUIWidgets.h"
#include "DAUIMapPanel.generated.h"

class UCanvasPanel;
class UTextBlock;

/**
 * A basic map: a picture (Project Settings > Game > DarkAge UI) with your own position and facing, the market
 * regions, the zone risk areas (safe, borderland, wilds) and the places you have discovered. Other players are deliberately not shown.
 * Read-only; it only looks at level actors the client already has.
 */
UCLASS()
class DAUI_API UDAUIMapPanel : public UDAUIPanel
{
	GENERATED_BODY()

public:
	virtual FText GetTabTitle() const override;
	virtual void OnPanelShown() override;

protected:
	virtual UWidget* BuildLayout(UWidgetTree& Tree) override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	/** Rebuilds zones and markers from the level. Cheap, and only done when the screen opens. */
	void RebuildStatic();
	void UpdatePlayer();

	FVector2D WorldToMapPixels(const FVector& World, bool& bInside) const;

	UPROPERTY(Transient) TObjectPtr<UCanvasPanel> Canvas;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> PlayerMarker;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> CoordText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> RegionText;

	bool bNeedsRebuild = true;

	FVector2D MapSize = FVector2D(560.0, 480.0);
	FVector2D WorldMin = FVector2D(-100000.0, -100000.0);
	FVector2D WorldMax = FVector2D(100000.0, 100000.0);
};

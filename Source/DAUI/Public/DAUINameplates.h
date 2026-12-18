// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DAUINameplates.generated.h"

class ADASimulationNpc;
class UCanvasPanel;
class UTextBlock;

/**
 * Names floating over nearby NPC bodies ("Edda Wainwright, Barrow tanner"), faded by distance. Client only and
 * read-only: it reads the replicated title on each ADASimulationNpc. Tuning is in Project Settings > DarkAge UI >
 * Nameplates. Created by UDAUISubsystem under the HUD.
 */
UCLASS()
class DAUI_API UDAUINameplates : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	/** Picks which bodies get a name (nearest, in range, alive, visible). A few times a second. */
	void Rescan();
	void EnsurePool(int32 Count);

	UPROPERTY(Transient) TObjectPtr<UCanvasPanel> Canvas;
	UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> Pool;

	TArray<TWeakObjectPtr<ADASimulationNpc>> Shown;
	float SecondsSinceScan = 1.f;
};

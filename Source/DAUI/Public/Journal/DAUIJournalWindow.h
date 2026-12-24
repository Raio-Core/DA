// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DAUIJournalWindow.generated.h"

class UButton;
class UDADiscoveryComponent;
class UDAUISlotButton;
class UTextBlock;
class UVerticalBox;

/**
 * The journal of discoveries: collections and the places in them on the left, the open page on the right. Reads the
 * local player's replicated journal and sends nothing. Opened and closed by UDAUIJournalSubsystem.
 */
UCLASS()
class DAUI_API UDAUIJournalWindow : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Opens on Page, or on the last page read when Page is none. */
	void ShowFor(UDADiscoveryComponent* InJournal, FName Page);
	void Hide();
	bool IsShown() const { return bShown; }

	/** The journal changed: draw it again on the next tick. */
	void MarkDirty() { bDirty = true; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	UFUNCTION()
	void HandleRowClicked(UDAUISlotButton* Button);

	UFUNCTION()
	void HandleCloseClicked();

	void Redraw();

	UPROPERTY(Transient) TObjectPtr<UTextBlock> SummaryText;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> RowList;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> PageTitle;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> PageBody;
	UPROPERTY(Transient) TObjectPtr<UButton> CloseButton;

	TWeakObjectPtr<UDADiscoveryComponent> Journal;
	/** The place behind each row button, by its Index. */
	TArray<FName> RowPlaces;
	FName OpenPage;
	bool bShown = false;
	bool bDirty = false;
};

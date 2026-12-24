// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DAUIBuildPanel.generated.h"

class UTextBlock;

/** The lines build mode shows. An empty line takes no room. */
struct FDAUIBuildLines
{
	FText Title;
	FText Cost;
	bool bCanPay = true;
	/** Why it cannot go there, or the server's last answer. */
	FText Problem;
	FText Plot;
	FText Keys;
};

/** Small box at the bottom of the screen while building: the chosen piece, its cost, what is wrong, the plot and the keys. */
UCLASS()
class DAUI_API UDAUIBuildPanel : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetLines(const FDAUIBuildLines& Lines);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CostText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ProblemText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PlotText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> KeysText;
};

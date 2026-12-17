// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAUIWidgets.h"
#include "DAUIBountyPanel.generated.h"

class UTextBlock;
class UVerticalBox;

/**
 * Infamy and bounties as far as the server shows them to clients: each player's tier and whether a bounty is on
 * them (the same data as a nameplate). Bounty sizes and funders stay on the server, and there is no client
 * request to post or claim a bounty yet, so this screen is read-only. A full board needs a new validated
 * server read and a post request first.
 */
UCLASS()
class DAUI_API UDAUIBountyPanel : public UDAUIPanel
{
	GENERATED_BODY()

public:
	virtual FText GetTabTitle() const override;
	virtual void OnPanelShown() override;

protected:
	virtual UWidget* BuildLayout(UWidgetTree& Tree) override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void Redraw();

	UPROPERTY(Transient) TObjectPtr<UTextBlock> StandingText;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> WantedList;

	float SecondsSinceRedraw = 1000.f;
};

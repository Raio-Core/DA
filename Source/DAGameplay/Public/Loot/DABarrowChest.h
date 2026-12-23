// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "World/DATreasureSite.h"
#include "DABarrowChest.generated.h"

/**
 * A locked chest of grave goods in ruins, hills and crypts. Opened with the Lockpicking skill
 * (FDADndWorldLogic::TryPickLock); set RequiredItemId to make players bring picks, which the roll can use up or break.
 */
UCLASS(Blueprintable, meta = (DisplayName = "DA Barrow Chest"))
class DAGAMEPLAY_API ADABarrowChest : public ADATreasureSite
{
	GENERATED_BODY()

public:
	ADABarrowChest();

protected:
	virtual FDADiceRollResult RollToOpen(int32 Modifier, FRandomStream& Stream, bool& bOutToolSpent) const override;
	virtual FText GetClosedPrompt() const override;
	virtual FText GetOpenPrompt() const override;
	virtual FText GetCheckName() const override;
};

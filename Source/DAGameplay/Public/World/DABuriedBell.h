// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "World/DATreasureSite.h"
#include "DABuriedBell.generated.h"

/**
 * A parish bell buried before the Sundering. Dug up once, for good, with the Mining skill; the finder keeps its metal
 * and whatever was laid in the ground with it. No finder's coin: nobody is there to pay it.
 */
UCLASS(Blueprintable, meta = (DisplayName = "DA Buried Bell"))
class DAGAMEPLAY_API ADABuriedBell : public ADATreasureSite
{
	GENERATED_BODY()

public:
	ADABuriedBell();

	UFUNCTION(BlueprintPure, Category = "World|Bell")
	const FText& GetBellName() const { return BellName; }

	UFUNCTION(BlueprintPure, Category = "World|Bell")
	const FText& GetInscriptionText() const { return InscriptionText; }

protected:
	virtual FText GetClosedPrompt() const override;
	virtual FText GetOpenPrompt() const override;
	virtual FText GetCheckName() const override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World|Bell")
	FText BellName = NSLOCTEXT("DarkAge", "DefaultBellName", "Old Parish Bell");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World|Bell")
	FText InscriptionText = NSLOCTEXT("DarkAge", "DefaultBellInscription", "Cast in peace, buried before the Sundering.");
};

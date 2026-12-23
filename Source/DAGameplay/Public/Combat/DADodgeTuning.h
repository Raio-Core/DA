// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Items/DAWeaponTypes.h"
#include "DADodgeTuning.generated.h"

/** How one armour class changes the dodge. Each number multiplies the matching one in Combat|Dodge; 1 = unchanged. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDADodgeScale
{
	GENERATED_BODY()

	FDADodgeScale() = default;
	FDADodgeScale(float InDistance, float InStaminaCost) : Distance(InDistance), StaminaCost(InStaminaCost) {}

	/** How far the roll carries. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dodge", meta = (ClampMin = "0.0"))
	float Distance = 1.f;

	/** What it costs. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dodge", meta = (ClampMin = "0.0"))
	float StaminaCost = 1.f;

	/** How long the invulnerability window stays open. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dodge", meta = (ClampMin = "0.0"))
	float InvulnerabilitySeconds = 1.f;

	/** How long until the next dodge. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dodge", meta = (ClampMin = "0.0"))
	float CooldownSeconds = 1.f;
};

/** The dodge by heaviest worn armour class: light gear rolls as set, mail and plate roll shorter and pay more. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDADodgeArmourScales
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dodge")
	FDADodgeScale Unarmoured;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dodge")
	FDADodgeScale Cloth;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dodge")
	FDADodgeScale Leather = FDADodgeScale(0.95f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dodge")
	FDADodgeScale Mail = FDADodgeScale(0.85f, 1.2f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dodge")
	FDADodgeScale Plate = FDADodgeScale(0.7f, 1.35f);

	const FDADodgeScale& Get(EDAArmourClass Armour) const;
};

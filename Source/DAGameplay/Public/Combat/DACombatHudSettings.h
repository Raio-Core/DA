// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DACombatHudSettings.generated.h"

/** When the HUD shows how much the carried shield can still take. */
UENUM(BlueprintType)
enum class EDAShieldHudVisibility : uint8
{
	Never,
	/** Whenever a shield is in hand. */
	WhileCarried,
	/** Only while the guard is up. */
	WhileGuarding,
	/** While the guard is up, and all the time once the shield is low. */
	WhileGuardingOrLow,
};

/** What the combat HUD shows. Project Settings > Game > DarkAge Combat > HUD. Cosmetic: only clients read it. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDACombatHudSettings
{
	GENERATED_BODY()

	static const FDACombatHudSettings& Get();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Shield")
	EDAShieldHudVisibility ShieldDurability = EDAShieldHudVisibility::WhileCarried;

	/** The shield's name and "62 / 100" above the bar. Off = the bar alone. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Shield")
	bool bShowShieldNumbers = true;

	/** At or below this part of full durability the bar turns to its warning colour. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Shield", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ShieldLowFraction = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Shield")
	FLinearColor ShieldColor = FLinearColor(0.62f, 0.64f, 0.68f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Shield")
	FLinearColor ShieldLowColor = FLinearColor(0.9f, 0.3f, 0.2f);
};

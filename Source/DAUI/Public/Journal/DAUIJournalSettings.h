// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "InputCoreTypes.h"
#include "DAUIJournalSettings.generated.h"

/** Project Settings > Game > DarkAge UI - Journal. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DarkAge UI - Journal"))
class DAUI_API UDAUIJournalSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return FName(TEXT("Game")); }

	/** Opens and closes the journal of discoveries. */
	UPROPERTY(Config, EditAnywhere, Category = "Keys")
	FKey JournalKey = EKeys::K;

	/** How long the banner stays up for each discovery. */
	UPROPERTY(Config, EditAnywhere, Category = "Banner", meta = (ClampMin = "1.0", UIMax = "15.0", Units = "s"))
	float BannerSeconds = 5.f;
};

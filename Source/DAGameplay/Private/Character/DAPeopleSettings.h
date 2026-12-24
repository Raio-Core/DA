// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "UObject/SoftObjectPtr.h"
#include "DAPeopleSettings.generated.h"

class UMaterialInterface;

/** Project Settings > Game > DarkAge People: what people's skin, hair and eyes are made of. See FDAPeopleLooks. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DarkAge People"))
class UDAPeopleSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UDAPeopleSettings();

	virtual FName GetCategoryName() const override { return FName(TEXT("Game")); }

	/** Made by scripts/editor/make_own_materials.py. They read custom primitive data: 0 head height, 1-3 skin, 4-6 hair, 7-9 eyes,
	 * 10 one when the skin must paint the eyes itself. It always paints the brows. */
	UPROPERTY(Config, EditAnywhere, Category = "Materials")
	TSoftObjectPtr<UMaterialInterface> Skin;

	UPROPERTY(Config, EditAnywhere, Category = "Materials")
	TSoftObjectPtr<UMaterialInterface> Eyes;

	/** For the lashes, brows and shading shells around the eyes, which are solid sheets without the pack's missing textures. */
	UPROPERTY(Config, EditAnywhere, Category = "Materials")
	TSoftObjectPtr<UMaterialInterface> Hidden;

	/** Only slots whose material is built on one of these are replaced. */
	UPROPERTY(Config, EditAnywhere, Category = "Materials")
	TArray<FString> DemoMaterials;

	/** Repeat a colour to make it more common. */
	UPROPERTY(Config, EditAnywhere, Category = "Colours")
	TArray<FLinearColor> SkinTones;

	UPROPERTY(Config, EditAnywhere, Category = "Colours")
	TArray<FLinearColor> HairColours;

	UPROPERTY(Config, EditAnywhere, Category = "Colours")
	TArray<FLinearColor> EyeColours;

	/** The middle of the head is this far below the top of the body. */
	UPROPERTY(Config, EditAnywhere, Category = "Colours", meta = (Units = "cm"))
	float HeadBelowTop = 11.5f;
};

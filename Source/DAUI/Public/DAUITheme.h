// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Fonts/SlateFontInfo.h"
#include "Styling/SlateBrush.h"
#include "DAUITheme.generated.h"

/**
 * The look of every screen, as data. Fill one in the editor from the purchased UI kits (frames, slots, buttons,
 * bars, fonts) and point UDAUISubsystem's ThemeAsset at it; nothing in C++ names a pack. Any entry left empty
 * falls back to the plain built-in look, so a half-filled theme works.
 *
 * A brush counts as set when it has a texture (Resource Object). Use Draw As = Box with margins for 9-slice frames.
 * Keep each pack's licence file next to its textures under Content/ThirdParty.
 */
UCLASS(BlueprintType)
class DAUI_API UDAUITheme : public UDataAsset
{
	GENERATED_BODY()

public:
	/** Behind the whole window. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Window")
	FSlateBrush WindowFrame;

	/** Behind each bag, gear and list slot. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Slots")
	FSlateBrush SlotNormal;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Slots")
	FSlateBrush SlotHovered;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Slots")
	FSlateBrush SlotPressed;
	/** Used for the selected slot, row or tab. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Slots")
	FSlateBrush SlotSelected;

	/** Fonts. Leave the Font Object empty to keep the engine default. Size is set per use. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fonts")
	FSlateFontInfo BodyFont;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fonts")
	FSlateFontInfo BoldFont;

	/** HUD bars: one background and one fill each. Fill tint comes from the brush. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD")
	FSlateBrush BarBackground;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD")
	FSlateBrush HealthFill;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD")
	FSlateBrush StaminaFill;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD")
	FSlateBrush ShieldFill;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD")
	FSlateBrush ManaFill;

	/** Minimap (corner of the HUD): behind the map and over its edge. Project Settings > DarkAge UI - Minimap can override both. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minimap")
	FSlateBrush MinimapBackground;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minimap")
	FSlateBrush MinimapFrame;

	static bool IsSet(const FSlateBrush& Brush) { return Brush.GetResourceObject() != nullptr; }
	bool HasSlotBrushes() const { return IsSet(SlotNormal); }
	bool HasFont(const FSlateFontInfo& Font) const { return Font.FontObject != nullptr; }
};

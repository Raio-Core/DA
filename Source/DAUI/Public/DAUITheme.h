// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Fonts/SlateFontInfo.h"
#include "Styling/SlateBrush.h"
#include "DAUITheme.generated.h"

class UMaterialInterface;

/**
 * The look of every screen, as data. Fill one in the editor from procedural or purchased UI kits (frames, slots,
 * buttons, bars, orbs, hex slots, fonts) and point UDAUISettings's Theme at it; nothing in C++ hard-requires a pack.
 * Any entry left empty falls back to the built-in dark-iron and umber look, so a partial theme works cleanly.
 *
 * A brush counts as set when it has a texture or material (Resource Object). Use Draw As = Box with margins for
 * 9-slice frames. Purchased packs stay gitignored under Content/_rainstoryRPGUI or Content/ThirdParty.
 */
UCLASS(BlueprintType)
class DAUI_API UDAUITheme : public UDataAsset
{
	GENERATED_BODY()

public:
	/** Behind the whole window (9-slice ornate dark-iron & umber frame). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Window")
	FSlateBrush WindowFrame;

	/** Behind each bag, gear and list slot. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Slots")
	FSlateBrush SlotNormal;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Slots")
	FSlateBrush SlotHovered;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Slots")
	FSlateBrush SlotPressed;
	/** Used for the selected slot, row or active tab. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Slots")
	FSlateBrush SlotSelected;

	/** Fonts. Leave the Font Object empty to keep the engine default. Size is set per use. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fonts")
	FSlateFontInfo BodyFont;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fonts")
	FSlateFontInfo BoldFont;

	/** HUD bars: recessed trough, fills, and optional 25% tick notch overlay. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD")
	FSlateBrush BarBackground;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD")
	FSlateBrush HealthFill;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD")
	FSlateBrush StaminaFill;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD")
	FSlateBrush PostureFill;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD")
	FSlateBrush ShieldFill;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD")
	FSlateBrush ManaFill;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD")
	FSlateBrush BarTickOverlay;

	/** Dark vignette banner with tarnished-gold hairlines for HUD plaques, clock, lock-on plate and prompts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD")
	FSlateBrush HeaderBanner;

	/** Sculpted vitality orb assembly (backplate, specular glass lens, forged iron ring, and optional liquid shader). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Orb")
	FSlateBrush OrbBackplate;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Orb")
	FSlateBrush OrbGlass;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Orb")
	FSlateBrush OrbFrame;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Orb")
	TSoftObjectPtr<UMaterialInterface> VitalityOrbMaterial;

	/** Forged hexagonal tactical quick-action slots and optional radial cooldown sweep shader. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|HexDock")
	FSlateBrush HexSlotFrame;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|HexDock")
	FSlateBrush HexSlotGlass;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|HexDock")
	TSoftObjectPtr<UMaterialInterface> CooldownSweepMaterial;

	/** Minimap (corner of the HUD): behind the map and over its edge (square 9-slice or circular iron ring). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minimap")
	FSlateBrush MinimapBackground;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minimap")
	FSlateBrush MinimapFrame;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minimap")
	FSlateBrush MinimapCircleFrame;

	static bool IsSet(const FSlateBrush& Brush) { return Brush.GetResourceObject() != nullptr; }
	bool HasSlotBrushes() const { return IsSet(SlotNormal); }
	bool HasFont(const FSlateFontInfo& Font) const { return Font.FontObject != nullptr; }
};

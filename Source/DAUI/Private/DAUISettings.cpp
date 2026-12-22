// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUISettings.h"

UDAUISettings::UDAUISettings()
{
	// Written by the editor next to the other game settings.
	CategoryName = FName(TEXT("Game"));
}

FLinearColor UDAUISettings::GetZoneRiskColor(EDAZoneRiskTier Tier, EDAColorBlindMode Mode)
{
	switch (Mode)
	{
	case EDAColorBlindMode::Deuteranopia:
	case EDAColorBlindMode::Protanopia:
		switch (Tier)
		{
		case EDAZoneRiskTier::Safe:    return FLinearColor(0.20f, 0.55f, 0.90f, 0.30f); // Blue
		case EDAZoneRiskTier::Partial: return FLinearColor(0.95f, 0.80f, 0.20f, 0.30f); // Yellow
		default:                       return FLinearColor(0.80f, 0.35f, 0.10f, 0.30f); // Vermilion
		}
	case EDAColorBlindMode::Tritanopia:
		switch (Tier)
		{
		case EDAZoneRiskTier::Safe:    return FLinearColor(0.15f, 0.70f, 0.65f, 0.30f); // Teal
		case EDAZoneRiskTier::Partial: return FLinearColor(0.90f, 0.55f, 0.70f, 0.30f); // Rose
		default:                       return FLinearColor(0.85f, 0.15f, 0.15f, 0.30f); // Red
		}
	case EDAColorBlindMode::HighContrast:
		switch (Tier)
		{
		case EDAZoneRiskTier::Safe:    return FLinearColor(0.10f, 0.90f, 0.90f, 0.38f); // Cyan
		case EDAZoneRiskTier::Partial: return FLinearColor(1.00f, 0.85f, 0.00f, 0.38f); // Gold
		default:                       return FLinearColor(1.00f, 0.15f, 0.55f, 0.38f); // Magenta
		}
	case EDAColorBlindMode::Default:
	default:
		switch (Tier)
		{
		case EDAZoneRiskTier::Safe:    return FLinearColor(0.2f, 0.7f, 0.3f, 0.30f);
		case EDAZoneRiskTier::Partial: return FLinearColor(0.85f, 0.65f, 0.15f, 0.30f);
		default:                       return FLinearColor(0.85f, 0.2f, 0.15f, 0.30f);
		}
	}
}

FLinearColor UDAUISettings::GetEnemyMarkerColor(EDAColorBlindMode Mode)
{
	switch (Mode)
	{
	case EDAColorBlindMode::Deuteranopia:
	case EDAColorBlindMode::Protanopia:
		return FLinearColor(0.90f, 0.40f, 0.05f, 1.0f);
	case EDAColorBlindMode::Tritanopia:
		return FLinearColor(0.90f, 0.15f, 0.25f, 1.0f);
	case EDAColorBlindMode::HighContrast:
		return FLinearColor(1.0f, 0.15f, 0.60f, 1.0f);
	case EDAColorBlindMode::Default:
	default:
		return FLinearColor(0.90f, 0.20f, 0.15f, 1.0f);
	}
}

// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "DAAdminBuildSettings.generated.h"

class UDAAdminPanel;
class UDAAdminPrefabSet;

/**
 * Project Settings > Game > DarkAge Admin Tools: the admin panel and the grey-box building helpers.
 * Kept apart from UDAAdminSettings (roles and core commands) so the two can change independently.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DarkAge Admin Tools"))
class DAADMIN_API UDAAdminBuildSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	/** Most admin blocks and prefabs alive on a server at once; the oldest go first. */
	UPROPERTY(Config, EditAnywhere, Category = "Building", meta = (ClampMin = "1"))
	int32 MaxBlocks = 500;

	/** Prefabs the prefab command can place, on top of (or replacing) the built-in grey-box ones. */
	UPROPERTY(Config, EditAnywhere, Category = "Building")
	TSoftObjectPtr<UDAAdminPrefabSet> PrefabSet;

	/** Starting grid (cm) and yaw step (degrees). Each admin can change theirs with the grid command. */
	UPROPERTY(Config, EditAnywhere, Category = "Building", meta = (ClampMin = "0", Units = "cm"))
	float DefaultGridSize = 50.f;

	UPROPERTY(Config, EditAnywhere, Category = "Building", meta = (ClampMin = "0"))
	float DefaultYawStep = 15.f;

	/** The panel DA.AdminPanel opens. A Blueprint subclass of UDAAdminPanel can restyle it. Unset uses the C++ panel. */
	UPROPERTY(Config, EditAnywhere, Category = "Panel")
	TSoftClassPtr<UDAAdminPanel> PanelClass;
};

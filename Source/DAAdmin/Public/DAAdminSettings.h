// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "DAAdminTypes.h"
#include "DAAdminSettings.generated.h"

class UDAAdminPanel;
class UDAAdminPrefabSet;

/** A config change to one command's required role. */
USTRUCT(BlueprintType)
struct DAADMIN_API FDAAdminRoleOverride
{
	GENERATED_BODY()

	/** Command name, lower case (give, tp, block...). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Admin")
	FString Command;

	/** None keeps the built-in role. Commands that change the game never drop below Moderator. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Admin")
	EDAAdminRole Role = EDAAdminRole::None;
};

/**
 * Project Settings > Game > DarkAge Admin. Who gets admin roles, limits, and the panel and prefab assets.
 * None of this matters in Shipping: the admin suite is compiled out there (WITH_DA_ADMIN=0).
 *
 * Roles on a dedicated server come only from Grants, -DAAdminIds=<id>,<id> on the server command line, or a
 * session grant by another admin. The local-host and editor rules only ever apply to the player on the machine
 * running the game (standalone, listen-server host, or Play In Editor).
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DarkAge Admin"))
class DAADMIN_API UDAAdminSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UDAAdminSettings();

	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	/** Master switch for development builds. Off means nobody has any role. Also off with -DANoAdmin. */
	UPROPERTY(Config, EditAnywhere, Category = "Roles")
	bool bEnabled = true;

	/** Player IDs and their roles. IDs are the unique net IDs the whoami command prints. */
	UPROPERTY(Config, EditAnywhere, Category = "Roles")
	TArray<FDAAdminGrant> Grants;

	/** The player on the machine running the game (standalone or listen-server host) gets LocalHostRole. */
	UPROPERTY(Config, EditAnywhere, Category = "Roles")
	bool bGrantLocalHost = true;

	UPROPERTY(Config, EditAnywhere, Category = "Roles", meta = (EditCondition = "bGrantLocalHost"))
	EDAAdminRole LocalHostRole = EDAAdminRole::Developer;

	/** Every player in a Play In Editor session gets EditorRole (handy for multi-client PIE). */
	UPROPERTY(Config, EditAnywhere, Category = "Roles")
	bool bGrantEveryoneInEditor = true;

	UPROPERTY(Config, EditAnywhere, Category = "Roles", meta = (EditCondition = "bGrantEveryoneInEditor"))
	EDAAdminRole EditorRole = EDAAdminRole::Developer;

	/** Raise or lower the role a command needs. */
	UPROPERTY(Config, EditAnywhere, Category = "Roles")
	TArray<FDAAdminRoleOverride> RoleOverrides;

	/** Commands each player may send per second, and how many at once. Refused commands count too. */
	UPROPERTY(Config, EditAnywhere, Category = "Limits", meta = (ClampMin = "0.5"))
	float CommandsPerSecond = 4.f;

	UPROPERTY(Config, EditAnywhere, Category = "Limits", meta = (ClampMin = "1"))
	float CommandBurst = 8.f;

	/** Most admin building blocks alive on the server at once. */
	UPROPERTY(Config, EditAnywhere, Category = "Building", meta = (ClampMin = "1"))
	int32 MaxBlocks = 500;

	/** Prefabs the prefab command can place. */
	UPROPERTY(Config, EditAnywhere, Category = "Building")
	TSoftObjectPtr<UDAAdminPrefabSet> PrefabSet;

	/** Starting building grid (cm) and yaw step (degrees). Each admin can change theirs with the grid command. */
	UPROPERTY(Config, EditAnywhere, Category = "Building", meta = (ClampMin = "0"))
	float DefaultGridSize = 50.f;

	UPROPERTY(Config, EditAnywhere, Category = "Building", meta = (ClampMin = "0"))
	float DefaultYawStep = 15.f;

	/** The panel to open with DA.Admin.Panel. A Blueprint subclass of UDAAdminPanel can restyle it. Unset uses the C++ panel. */
	UPROPERTY(Config, EditAnywhere, Category = "Panel")
	TSoftClassPtr<UDAAdminPanel> PanelClass;

	/** Draw watched views on screen when the panel is closed. */
	UPROPERTY(Config, EditAnywhere, Category = "Panel")
	bool bShowWatchOnScreen = true;
};

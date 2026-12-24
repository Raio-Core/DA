// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Guilds/DAGuildTypes.h"
#include "Territory/DAKeepTypes.h"
#include "Territory/DATerritoryTax.h"
#include "Territory/DATerritoryTypes.h"
#include "DAGuildSettings.generated.h"

/**
 * Project Settings > Game > DarkAge Guilds. Saved to Config/DefaultGame.ini. Guild, territory and tax rules are read when
 * the world starts; Keep rules as they are used.
 * Private to DAGameplay (its DeveloperSettings dependency is private); other modules use FDAKeepRules::Get() and UDAGuildSubsystem.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DarkAge Guilds"))
class UDAGuildSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	/** Members, names and what each rank may do. A GuildRulesAsset set in the ini replaces these. */
	UPROPERTY(Config, EditAnywhere, Category = "Guilds", meta = (ShowOnlyInnerProperties))
	FDAGuildRules Guilds;

	/** Claims, upkeep, siege windows and capture points. A TerritoryRulesAsset set in the ini replaces these. */
	UPROPERTY(Config, EditAnywhere, Category = "Territory", meta = (ShowOnlyInnerProperties))
	FDATerritoryRules Territory;

	/** Keep strength, damage and repair. */
	UPROPERTY(Config, EditAnywhere, Category = "Keeps", meta = (ShowOnlyInnerProperties))
	FDAKeepRules Keeps;

	/** What a guild takes from the towns on its land. */
	UPROPERTY(Config, EditAnywhere, Category = "Taxes", meta = (ShowOnlyInnerProperties))
	FDATaxRules Taxes;
};

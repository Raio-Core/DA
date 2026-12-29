// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Economy/DAEconomyAudit.h"
#include "Economy/DAMarketStabiliser.h"
#include "Economy/DATradeWatch.h"
#include "Engine/DeveloperSettings.h"
#include "DAFairEconomySettings.generated.h"

/**
 * Project Settings > Game > DarkAge Fair Economy: the economy watch (journal audits, holder reconciliation, market
 * invariants, the trade watch) and the market stabilisers. Every weight and curve is here; nothing is a fixed rule
 * in code.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DarkAge Fair Economy"))
class UDAFairEconomySettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	/** Run the audits and the trade watch. The journal always records; this only turns checking it off. */
	UPROPERTY(Config, EditAnywhere, Category = "Watch")
	bool bWatchEnabled = true;

	/** Real seconds between audits. Each audit closes one journal window. */
	UPROPERTY(Config, EditAnywhere, Category = "Watch", meta = (ClampMin = "5.0", Units = "s"))
	float AuditIntervalSeconds = 60.f;

	/** Write a warning to the server log when a flag opens. */
	UPROPERTY(Config, EditAnywhere, Category = "Watch")
	bool bLogOpenedFlags = true;

	/** Real seconds between stabiliser rounds (fee controller and caravans). */
	UPROPERTY(Config, EditAnywhere, Category = "Stabilisers", meta = (ClampMin = "10.0", Units = "s"))
	float StabiliserIntervalSeconds = 300.f;

	UPROPERTY(Config, EditAnywhere, Category = "Audit", meta = (ShowOnlyInnerProperties))
	FDAEconomyAuditRules Audit;

	UPROPERTY(Config, EditAnywhere, Category = "Trade watch", meta = (ShowOnlyInnerProperties))
	FDATradeWatchRules Trades;

	UPROPERTY(Config, EditAnywhere, Category = "Stabilisers", meta = (ShowOnlyInnerProperties))
	FDAMarketStabiliserRules Stabilisers;

	static const UDAFairEconomySettings& Get() { return *GetDefault<UDAFairEconomySettings>(); }
};

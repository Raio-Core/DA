// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "VillageHealth/DAVillageHealthTypes.h"
#include "DAVillageHealthSettings.generated.h"

class UStaticMesh;

/**
 * Project Settings > Game > DarkAge Village Health. Tuning only; the rules are C++.
 * The server half (levels from the simulation) and the client half (smoke, bell, markers, crows) read the same object.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DarkAge Village Health"))
class DALIVELIHOODS_API UDAVillageHealthSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	// ---- Server ----

	/** Off: no village-health state is computed or replicated, and the world shows no tells. */
	UPROPERTY(Config, EditAnywhere, Category = "Server")
	bool bEnabled = true;

	/** Real seconds between server passes. Levels move slowly; this is only how often they are read. */
	UPROPERTY(Config, EditAnywhere, Category = "Server", meta = (ClampMin = "1.0", Units = "s"))
	float PassSeconds = 5.f;

	UPROPERTY(Config, EditAnywhere, Category = "Server")
	FDAVillageHealthRules Rules;

	// ---- Client ----

	/** Real seconds between client refreshes of smoke, mills, markers and crows. */
	UPROPERTY(Config, EditAnywhere, Category = "Client", meta = (ClampMin = "0.1", Units = "s"))
	float ClientRefreshSeconds = 1.f;

	/** Most bell tolls for one burst of deaths. */
	UPROPERTY(Config, EditAnywhere, Category = "Client|Bell", meta = (ClampMin = "0", UIMax = "12"))
	int32 MaxTolls = 5;

	/** Real seconds between tolls. */
	UPROPERTY(Config, EditAnywhere, Category = "Client|Bell", meta = (ClampMin = "0.5", Units = "s"))
	float TollIntervalSeconds = 3.f;

	/**
	 * Meshes for markers. TODO(art): a white wooden cross for wells and fields, a pale salt ring for the Rootrot edge.
	 * Empty falls back to engine basic shapes so markers can be seen in grey-box.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Client|Markers")
	TSoftObjectPtr<UStaticMesh> CrossMesh;

	UPROPERTY(Config, EditAnywhere, Category = "Client|Markers")
	TSoftObjectPtr<UStaticMesh> SaltRingMesh;

	/** TODO(art): a rag or banner tied to a pole at the gate, for a village asking for help (village plight). */
	UPROPERTY(Config, EditAnywhere, Category = "Client|Markers")
	TSoftObjectPtr<UStaticMesh> PleaBannerMesh;

	/** TODO(art): a scorched patch and charred timbers where raiders burnt a house (village plight). */
	UPROPERTY(Config, EditAnywhere, Category = "Client|Markers")
	TSoftObjectPtr<UStaticMesh> ScorchMesh;

	/** Crows: settlements at or above this distress draw flocks. */
	UPROPERTY(Config, EditAnywhere, Category = "Client|Crows", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float CrowDistressThreshold = 0.2f;

	/** Bird count far from any distressed settlement, as a share of the normal count. */
	UPROPERTY(Config, EditAnywhere, Category = "Client|Crows", meta = (ClampMin = "0.0", ClampMax = "2.0"))
	float CalmCrowDensity = 0.5f;

	/** Bird count over a fully distressed settlement, as a share of the normal count. */
	UPROPERTY(Config, EditAnywhere, Category = "Client|Crows", meta = (ClampMin = "0.0", ClampMax = "4.0"))
	float PeakCrowDensity = 1.5f;

	/** A distressed settlement is felt this far beyond its radius. */
	UPROPERTY(Config, EditAnywhere, Category = "Client|Crows", meta = (ClampMin = "0.0", Units = "cm"))
	float CrowRangeCm = 15000.f;
};

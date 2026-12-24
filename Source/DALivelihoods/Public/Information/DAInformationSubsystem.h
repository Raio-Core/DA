// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Information/DASurveyMaps.h"
#include "Information/DATradeHearsay.h"
#include "Interaction/DAServerInteraction.h"
#include "Subsystems/WorldSubsystem.h"
#include "DAInformationSubsystem.generated.h"

class ADAPlayerState;
class APlayerState;

/** Save sections the information subsystem registers. Bump a version and add a migration when a layout changes. */
namespace DAInformationSections
{
	inline const FName Hearsay = TEXT("DATradeHearsay");
	constexpr uint32 HearsayVersion = 1;
	inline const FName SurveyLoose = TEXT("DASurveyLoose");
	constexpr uint32 SurveyLooseVersion = 1;
	inline const FName SurveyPlayer = TEXT("DASurveyMaps");
	constexpr uint32 SurveyPlayerVersion = 1;
}

/**
 * Information as a physical, stale commodity, on the server.
 *
 * Trade hearsay: every SnapshotIntervalWorldHours each market's prices are noted and sent down the trade roads; they
 * arrive hours later at the next towns and spread, blurring, from there. Players bring word of the last market they
 * stood in. Tellers (ADAHearsayTeller: a tavern-keeper, a caravan camp) repeat what their town has heard.
 *
 * Survey maps: ADASurveyCairn draws a map from what is really there; the map's contents follow the inked map item
 * from bag to bag (FDASurveyMapLibrary::Reconcile) and go stale with world time.
 *
 * Saved: world section DATradeHearsay (boards and news on the road), world section DASurveyLoose (maps waiting to be
 * picked up, next map ID), player section DASurveyMaps (the maps a player carries). Nothing is replicated: players
 * hear and read it as chat lines.
 */
UCLASS()
class DALIVELIHOODS_API UDAInformationSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDAInformationSubsystem* Get(const UObject* WorldContextObject);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	/** Runs a pass now: snapshots due, travellers, news on the road, map bookkeeping. */
	void RunPass();

	/** Server: Teller repeats up to LinesPerTelling prices Region has heard, as chat lines to Player. Returns lines spoken. */
	int32 TellHearsay(ADAPlayerState& Player, const FString& TellerName, FName Region);

	/**
	 * Server: Player surveys from a cairn. Uses one blank sheet, adds one inked map, writes its contents from the world
	 * around Centre, trains cartography and reads the new map to them.
	 */
	EDAInteractResult SurveyAt(ADAPlayerState& Player, const FVector2D& Centre, float RadiusCm, const FString& PlaceName);

	/** Server: reads Player the maps they carry, newest first, at most MaxMaps. Returns maps read. */
	int32 ReadMapsTo(ADAPlayerState& Player, int32 MaxMaps = 2);

	/** Every surveyable feature in the world right now (gathering nodes, survey landmarks). */
	void GatherSurveyFeatures(TArray<FDASurveyFeature>& OutFeatures) const;

	FDATradeHearsayNetwork& GetHearsay() { return Hearsay; }
	FDASurveyMapLibrary& GetSurveyMaps() { return SurveyMaps; }
	double GetWorldHours() const;

private:
	struct FTravellerState
	{
		FName LastRegion;
		FDAMarketSnapshot CarriedWord;
	};

	void BuildRoutes();
	void SendLine(ADAPlayerState& Player, const FString& Speaker, const FString& Text) const;
	FName HolderKeyOf(const APlayerState* Player) const;

	FDATradeHearsayNetwork Hearsay;
	FDASurveyMapLibrary SurveyMaps;
	TMap<TWeakObjectPtr<const APlayerState>, FTravellerState> Travellers;
	double NextSnapshotHours = -1.0;
	int32 SnapshotRotation = 0;
	bool bRoutesBuilt = false;
	FTimerHandle PassTimer;
};

// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DANpcTypes.h"
#include "Forensics/DAForensicsReading.h"
#include "World/DAWeather.h"
#include "Subsystems/WorldSubsystem.h"
#include "DANpcDeathSiteRecorder.generated.h"

struct FDADeathRecord;

/**
 * Turns NPC deaths into graves that players can inspect, and gives the death-site records the world clock.
 *
 * Server only. Listens to UDANpcSimulationSubsystem::OnNpcEvent; each Died event becomes a grave record with the NPC's
 * name and calling, the cause (killed, starved, old age) and, when a player did it, that player's weapon and trail.
 * Also tells the death sites the weather (rain and snow wash tracks away) and the daylight, from the world environment.
 */
UCLASS(Config = Game)
class DASIMULATION_API UDANpcDeathSiteRecorder : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	/** The record for an NPC death, before killer details. Pure, for tests. */
	static FDADeathRecord MakeGraveRecord(const FDANpcRecord& Npc, const FDANpcEvent& Event, const FString& Title);

	/** The death-site weather for a world weather state. Pure, for tests. */
	static EDAForensicWeather MapWeather(EDAWeatherState State);

protected:
	/**
	 * Weather region that death sites read rain and snow from. None = the first region with weather. Config:
	 * [/Script/DASimulation.DANpcDeathSiteRecorder] WeatherRegion=...
	 */
	UPROPERTY(Config)
	FName WeatherRegion;

private:
	UFUNCTION()
	void HandleNpcEvent(const FDANpcEvent& Event);

	/** The online player behind Person, or null. */
	AActor* FindPlayerKiller(const FDAPersonRef& Person) const;
};

// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DALivelihoods.h"
#include "DALivelihoodSettings.h"
#include "DALivelihoodTime.h"
#include "DANpcSimulationSubsystem.h"
#include "Engine/World.h"
#include "Modules/ModuleManager.h"

DEFINE_LOG_CATEGORY(LogDALivelihoods);

double DALivelihoodTime::GetWorldHours(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World)
	{
		return 0.0;
	}
	const UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(WorldContextObject);
	if (Sim && Sim->IsSimulationRunning())
	{
		return Sim->GetSimTimeSeconds() / 3600.0;
	}
	return World->GetTimeSeconds() * GetDefault<UDALivelihoodSettings>()->FallbackTimeRatio / 3600.0;
}

IMPLEMENT_MODULE(FDefaultModuleImpl, DALivelihoods);

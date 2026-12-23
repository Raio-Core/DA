// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAAdmin.h"
#include "DAAdminCommands.h"
#include "Modules/ModuleManager.h"

DEFINE_LOG_CATEGORY(LogDAAdmin);

namespace DAAdminBuiltins
{
	void RegisterAll(FDAAdminRegistry& Registry);
	void RegisterWorld(FDAAdminRegistry& Registry);
	void RegisterSpawning(FDAAdminRegistry& Registry);
	void RegisterOverlays(FDAAdminRegistry& Registry);
	void RegisterInspect(FDAAdminRegistry& Registry);
	void RegisterBuild(FDAAdminRegistry& Registry);
	void RegisterModeration(FDAAdminRegistry& Registry);
	void RegisterExtraViews(FDAAdminRegistry& Registry);
	void RegisterExtraRules(FDAAdminRegistry& Registry);
	void RegisterPrefabs(FDAAdminRegistry& Registry);
	void RegisterExploration(FDAAdminRegistry& Registry);
	void RegisterTowns(FDAAdminRegistry& Registry);
	void RegisterDungeons(FDAAdminRegistry& Registry);
}

class FDAAdminModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		DAAdminBuiltins::RegisterAll(FDAAdminRegistry::Get());
		DAAdminBuiltins::RegisterWorld(FDAAdminRegistry::Get());
		DAAdminBuiltins::RegisterSpawning(FDAAdminRegistry::Get());
		DAAdminBuiltins::RegisterOverlays(FDAAdminRegistry::Get());
		DAAdminBuiltins::RegisterInspect(FDAAdminRegistry::Get());
		DAAdminBuiltins::RegisterBuild(FDAAdminRegistry::Get());
		DAAdminBuiltins::RegisterModeration(FDAAdminRegistry::Get());
		DAAdminBuiltins::RegisterExtraViews(FDAAdminRegistry::Get());
		DAAdminBuiltins::RegisterExtraRules(FDAAdminRegistry::Get());
		DAAdminBuiltins::RegisterPrefabs(FDAAdminRegistry::Get());
		DAAdminBuiltins::RegisterExploration(FDAAdminRegistry::Get());
		DAAdminBuiltins::RegisterTowns(FDAAdminRegistry::Get());
		DAAdminBuiltins::RegisterDungeons(FDAAdminRegistry::Get());
	}

	virtual void ShutdownModule() override
	{
		FDAAdminRegistry::Get().Reset();
	}
};

IMPLEMENT_MODULE(FDAAdminModule, DAAdmin);

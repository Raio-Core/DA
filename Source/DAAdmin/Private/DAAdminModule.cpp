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
}

class FDAAdminModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		DAAdminBuiltins::RegisterAll(FDAAdminRegistry::Get());
		DAAdminBuiltins::RegisterWorld(FDAAdminRegistry::Get());
		DAAdminBuiltins::RegisterSpawning(FDAAdminRegistry::Get());
	}

	virtual void ShutdownModule() override
	{
		FDAAdminRegistry::Get().Reset();
	}
};

IMPLEMENT_MODULE(FDAAdminModule, DAAdmin);

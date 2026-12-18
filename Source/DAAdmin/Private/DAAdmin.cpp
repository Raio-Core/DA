// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAAdmin.h"

#include "Modules/ModuleManager.h"

#if WITH_DA_ADMIN
#include "DAAdminBuiltins.h"
#include "DAAdminComponent.h"
#include "DAAdminPanel.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#endif

DEFINE_LOG_CATEGORY(LogDAAdmin);

/**
 * Registers the client-side console commands that forward to the server:
 *   DA.Admin <command line>      any admin command, e.g. "DA.Admin give Iron_Ore 5"
 *   DA.Admin.<Name> [args]       one per built-in command, for tab completion (DA.Admin.Tp 0 0 200)
 *   DA.Admin.Panel               opens or closes the admin panel
 * They only send text; the server decides whether the player may run anything. None exist in Shipping.
 */
class FDAAdminModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
#if WITH_DA_ADMIN
		IConsoleManager& Console = IConsoleManager::Get();
		Commands.Add(Console.RegisterConsoleCommand(TEXT("DA.Admin"),
			TEXT("DA.Admin <command> [args]: runs a DarkAge admin command on the server (try: DA.Admin help)."),
			FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&FDAAdminModule::Forward, FString()), ECVF_Default));
		Commands.Add(Console.RegisterConsoleCommand(TEXT("DA.Admin.Panel"), TEXT("Opens or closes the DarkAge admin panel."),
			FConsoleCommandWithWorldDelegate::CreateStatic(&FDAAdminModule::TogglePanel), ECVF_Default));
		for (const FDAAdminCommandSpec& Spec : DAAdminBuiltins::GetSpecs())
		{
			FString Name = Spec.Name;
			Name[0] = FChar::ToUpper(Name[0]);
			Commands.Add(Console.RegisterConsoleCommand(*(FString(TEXT("DA.Admin.")) + Name), *FString::Printf(TEXT("%s: %s"), *Spec.Usage, *Spec.Help),
				FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&FDAAdminModule::Forward, Spec.Name), ECVF_Default));
		}
#endif
	}

	virtual void ShutdownModule() override
	{
#if WITH_DA_ADMIN
		for (IConsoleObject* Command : Commands)
		{
			if (Command)
			{
				IConsoleManager::Get().UnregisterConsoleObject(Command);
			}
		}
		Commands.Reset();
#endif
	}

private:
#if WITH_DA_ADMIN
	static void Forward(const TArray<FString>& Args, UWorld* World, FString CommandName)
	{
		APlayerController* Controller = GEngine ? GEngine->GetFirstLocalPlayerController(World) : nullptr;
		UDAAdminComponent* Admin = UDAAdminComponent::FindFor(Controller);
		if (!Admin)
		{
			UE_LOG(LogDAAdmin, Warning, TEXT("Admin: no admin channel for this player yet (not connected, or the server has no admin suite)."));
			return;
		}
		TArray<FString> Words;
		if (!CommandName.IsEmpty())
		{
			Words.Add(CommandName);
		}
		for (const FString& Arg : Args)
		{
			// Keep spaces inside one argument: the console has already split the line.
			Words.Add(Arg.Contains(TEXT(" ")) ? FString::Printf(TEXT("\"%s\""), *Arg) : Arg);
		}
		if (Words.IsEmpty())
		{
			Words.Add(TEXT("help"));
		}
		Admin->RequestCommand(FString::Join(Words, TEXT(" ")));
	}

	static void TogglePanel(UWorld* World)
	{
		UDAAdminPanel::Toggle(World);
	}

	TArray<IConsoleObject*> Commands;
#endif
};

IMPLEMENT_MODULE(FDAAdminModule, DAAdmin);

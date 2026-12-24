// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUIChatSubsystem.h"

#include "Components/InputComponent.h"
#include "DAPlayerState.h"
#include "DAUIChatBox.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Interaction/DAServerInteraction.h"

bool UDAUIChatSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	return Super::ShouldCreateSubsystem(Outer) && !IsRunningDedicatedServer() && !IsRunningCommandlet();
}

bool UDAUIChatSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UDAUIChatSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UDAUIChatSubsystem, STATGROUP_Tickables);
}

void UDAUIChatSubsystem::Deinitialize()
{
	if (ChatBox)
	{
		ChatBox->RemoveFromParent();
		ChatBox = nullptr;
	}
	SlashHandlers.Reset();
	Super::Deinitialize();
}

void UDAUIChatSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!bEnabled)
	{
		return;
	}
	// Same pattern as UDAUISubsystem: the controller and player state arrive at different times and can change on travel.
	APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (!PC || !PC->IsLocalController())
	{
		return;
	}
	if (BoundController.Get() != PC)
	{
		if (ChatBox)
		{
			ChatBox->RemoveFromParent();
			ChatBox = nullptr;
		}
		BoundController = nullptr;
		bKeysBound = false;
	}
	if (!ChatBox && Cast<ADAPlayerState>(PC->PlayerState))
	{
		TryCreate(PC);
	}
	if (ChatBox && PC->InputComponent && !bKeysBound)
	{
		BindKeys(PC);
	}
}

void UDAUIChatSubsystem::TryCreate(APlayerController* PC)
{
	TSubclassOf<UDAUIChatBox> Class = ChatBoxClass.IsNull() ? nullptr : ChatBoxClass.LoadSynchronous();
	if (!Class)
	{
		Class = UDAUIChatBox::StaticClass();
	}
	ChatBox = CreateWidget<UDAUIChatBox>(PC, Class);
	if (!ChatBox)
	{
		return;
	}
	// Above the HUD (10), below the main window (50), so the inventory and market cover it.
	ChatBox->AddToViewport(20);
	BoundController = PC;
	if (!SlashHandlers.Contains(TEXT("dowse")))
	{
		RegisterSlashCommand(TEXT("dowse"), [WeakThis = TWeakObjectPtr<UDAUIChatSubsystem>(this)](const FString& Args)
		{
			const APlayerController* Controller = WeakThis.IsValid() ? WeakThis->BoundController.Get() : nullptr;
			UDAInteractionComponent* Interaction = UDAInteractionComponent::FindFor(Controller ? Controller->GetPawn() : nullptr);
			if (Interaction)
			{
				Interaction->RequestDowse();
			}
			return Interaction != nullptr;
		});
	}
}

void UDAUIChatSubsystem::BindKeys(APlayerController* PC)
{
	bKeysBound = true;
	// Raw key bindings next to the Enhanced Input contexts, like the window keys. While the input line has focus it
	// takes the keyboard, so typing "i" or "m" doesn't open the inventory or map.
	PC->InputComponent->BindKey(EKeys::Enter, IE_Pressed, this, &UDAUIChatSubsystem::OpenEmpty);
	PC->InputComponent->BindKey(EKeys::Slash, IE_Pressed, this, &UDAUIChatSubsystem::OpenWithSlash);
	// The input line normally takes Escape itself; this catches the case where it lets the key through.
	PC->InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &UDAUIChatSubsystem::CloseChat);
}

void UDAUIChatSubsystem::OpenChat(const FString& Prefill)
{
	if (ChatBox && !ChatBox->IsInputOpen())
	{
		ChatBox->OpenInput(Prefill);
	}
}

void UDAUIChatSubsystem::CloseChat()
{
	if (ChatBox && ChatBox->IsInputOpen())
	{
		ChatBox->CloseInput();
	}
}

void UDAUIChatSubsystem::RegisterSlashCommand(const FString& Command, TFunction<bool(const FString& Args)> Handler)
{
	const FString Key = Command.ToLower();
	if (!Key.IsEmpty() && Handler)
	{
		SlashHandlers.Add(Key, MoveTemp(Handler));
	}
}

void UDAUIChatSubsystem::UnregisterSlashCommand(const FString& Command)
{
	SlashHandlers.Remove(Command.ToLower());
}

bool UDAUIChatSubsystem::TryHandleSlashCommand(const FString& Command, const FString& Args)
{
	if (const TFunction<bool(const FString&)>* Handler = SlashHandlers.Find(Command.ToLower()))
	{
		if ((*Handler)(Args))
		{
			return true;
		}
	}
	if (OnUnhandledSlashCommand.IsBound())
	{
		// A Blueprint listener owns it (and says so itself if it doesn't know it either).
		OnUnhandledSlashCommand.Broadcast(Command, Args);
		return true;
	}
	return false;
}

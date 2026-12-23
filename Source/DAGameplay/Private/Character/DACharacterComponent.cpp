// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Character/DACharacterComponent.h"
#include "Character/DACharacterCreation.h"
#include "Character/DACharacterSubsystem.h"
#include "DAGameplay.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/IConsoleManager.h"
#include "Net/UnrealNetwork.h"

namespace DACharacterComponentPrivate
{
	/** Enough for someone hunting for a free name; far too few to probe the name list or flood the server. */
	constexpr int32 MaxRequestsPerMinute = 20;
}

UDACharacterComponent::UDACharacterComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UDACharacterComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UDACharacterComponent, Profile);
}

void UDACharacterComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (const APlayerState* PlayerState = Cast<APlayerState>(GetOwner()); PlayerState && PlayerState->HasAuthority() && HasCharacter())
	{
		if (UDACharacterSubsystem* Characters = UDACharacterSubsystem::GetServer(this))
		{
			Characters->HandlePlayerLeft(*PlayerState, Profile);
		}
	}
	Super::EndPlay(EndPlayReason);
}

void UDACharacterComponent::RequestCreateCharacter(const FDACharacterRequest& Request)
{
	if (GetOwner() && GetOwner()->HasAuthority())
	{
		ServerCreateCharacter_Implementation(Request);
	}
	else
	{
		ServerCreateCharacter(Request);
	}
}

void UDACharacterComponent::ServerCreateCharacter_Implementation(const FDACharacterRequest& Request)
{
	const UWorld* World = GetWorld();
	APlayerState* PlayerState = Cast<APlayerState>(GetOwner());
	UDACharacterSubsystem* Characters = UDACharacterSubsystem::GetServer(this);
	if (!World || !PlayerState || !Characters)
	{
		return;
	}
	const double Now = World->GetTimeSeconds();
	if (Now - RequestWindowStart >= 60.0)
	{
		RequestWindowStart = Now;
		RequestsThisWindow = 0;
	}
	if (++RequestsThisWindow > DACharacterComponentPrivate::MaxRequestsPerMinute)
	{
		// One answer when the limit is reached, then silence, so a flood isn't answered with a flood.
		if (RequestsThisWindow == DACharacterComponentPrivate::MaxRequestsPerMinute + 1)
		{
			ClientCreateResult(EDACharacterCreateResult::TooManyRequests);
		}
		return;
	}
	ClientCreateResult(Characters->CreateCharacter(*PlayerState, Request));
}

void UDACharacterComponent::ClientCreateResult_Implementation(EDACharacterCreateResult Result)
{
	UE_LOG(LogDAGameplay, Log, TEXT("Characters: creation result: %s"), *UEnum::GetValueAsString(Result));
	OnCreateResult.Broadcast(Result);
}

void UDACharacterComponent::ServerSetProfile(const FDACharacterProfile& InProfile)
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}
	Profile = InProfile;
	OnCharacterChanged.Broadcast();
}

void UDACharacterComponent::OnRep_Profile()
{
	OnCharacterChanged.Broadcast();
}

#if !UE_BUILD_SHIPPING

/** For testing until the creation screen exists. Goes through the same request as the screen will. */
static FAutoConsoleCommandWithWorldAndArgs CmdDACharacterCreate(
	TEXT("da.Character.Create"),
	TEXT("da.Character.Create <Name> <Homeland> <Female|Male> [Height=100] [Slot=Option ...]. Use _ for a space in the name."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		const APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
		UDACharacterComponent* Character = Controller && Controller->PlayerState
			? Controller->PlayerState->FindComponentByClass<UDACharacterComponent>() : nullptr;
		if (!Character || Args.Num() < 3)
		{
			UE_LOG(LogDAGameplay, Warning, TEXT("Usage: da.Character.Create <Name> <Homeland> <Female|Male> [Height=100] [Slot=Option ...]"));
			return;
		}
		FDACharacterRequest Request;
		Request.CharacterName = Args[0].Replace(TEXT("_"), TEXT(" "));
		Request.Homeland = FName(*Args[1]);
		Request.Look = FDACharacterCreation::ParseLookArgs(MakeArrayView(Args).RightChop(2));
		Character->RequestCreateCharacter(Request);
	}));

static FAutoConsoleCommand CmdDACharacterOptions(
	TEXT("da.Character.Options"),
	TEXT("Lists the homelands and look options character creation offers."),
	FConsoleCommandDelegate::CreateLambda([]()
	{
		const FDACharacterCreationData& Data = FDACharacterCreation::GetData();
		for (const FDAHomelandDef& Homeland : Data.Homelands)
		{
			UE_LOG(LogDAGameplay, Display, TEXT("Homeland %s: %s"), *Homeland.Id.ToString(), *Homeland.Description);
		}
		for (const FDALookSlotDef& SlotDef : Data.Slots)
		{
			for (const FDALookOptionDef& Option : SlotDef.Options)
			{
				const FString Limit = FString::JoinBy(Option.Homelands, TEXT(", "), [](FName Id) { return Id.ToString(); });
				UE_LOG(LogDAGameplay, Display, TEXT("%s=%s  %s%s"), *SlotDef.Id.ToString(), *Option.Id.ToString(), *Option.Name,
					Limit.IsEmpty() ? TEXT("") : *FString::Printf(TEXT(" (only %s)"), *Limit));
			}
		}
	}));

#endif

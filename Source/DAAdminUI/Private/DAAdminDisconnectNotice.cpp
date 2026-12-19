// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAAdminDisconnectNotice.h"
#include "Engine/Engine.h"
#include "Engine/NetDriver.h"
#include "Misc/MessageDialog.h"
#include "UObject/UObjectGlobals.h"

void UDAAdminDisconnectNotice::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	if (GEngine)
	{
		FailureHandle = GEngine->OnNetworkFailure().AddUObject(this, &UDAAdminDisconnectNotice::HandleNetworkFailure);
	}
	MapHandle = FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &UDAAdminDisconnectNotice::HandleMapLoaded);
}

void UDAAdminDisconnectNotice::Deinitialize()
{
	if (GEngine)
	{
		GEngine->OnNetworkFailure().Remove(FailureHandle);
	}
	FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(MapHandle);
	Super::Deinitialize();
}

FString UDAAdminDisconnectNotice::ReasonToShow(ENetworkFailure::Type FailureType, const FString& ErrorString)
{
	// Only a failure the server sent on purpose carries a reason written for the player (ban, kick, refused login).
	return FailureType == ENetworkFailure::FailureReceived ? ErrorString.TrimStartAndEnd() : FString();
}

void UDAAdminDisconnectNotice::HandleNetworkFailure(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type FailureType, const FString& ErrorString)
{
	if (NetDriver && NetDriver->IsServer())
	{
		return;
	}
	if (World && World->GetGameInstance() && World->GetGameInstance() != GetGameInstance())
	{
		return;
	}
	const FString Reason = ReasonToShow(FailureType, ErrorString);
	if (!Reason.IsEmpty())
	{
		Pending = Reason;
	}
}

void UDAAdminDisconnectNotice::HandleMapLoaded(UWorld* World)
{
	if (Pending.IsEmpty() || !World || World->GetGameInstance() != GetGameInstance())
	{
		return;
	}
	const FText Message = FText::FromString(Pending);
	Pending.Reset();
	FMessageDialog::Open(EAppMsgType::Ok, Message);
}

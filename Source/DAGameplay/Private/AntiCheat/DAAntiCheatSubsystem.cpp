// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "AntiCheat/DAAntiCheatSubsystem.h"
#include "AntiCheat/DAAntiCheatProvider.h"
#include "AntiCheat/DAAntiCheatSettings.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Features/IModularFeatures.h"

namespace DAAntiCheatPrivate
{
	IDAAntiCheatProvider* FindProvider()
	{
		IModularFeatures& Features = IModularFeatures::Get();
		const FName Name = IDAAntiCheatProvider::GetFeatureName();
		return Features.IsModularFeatureAvailable(Name) ? &Features.GetModularFeature<IDAAntiCheatProvider>(Name) : nullptr;
	}
}

UDAAntiCheatSubsystem* UDAAntiCheatSubsystem::GetServer(const UObject* WorldContextObject)
{
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	UDAAntiCheatSubsystem* Subsystem = World ? World->GetSubsystem<UDAAntiCheatSubsystem>() : nullptr;
	return (Subsystem && Subsystem->IsServerWorld()) ? Subsystem : nullptr;
}

bool UDAAntiCheatSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
#if WITH_SERVER_CODE
	return Super::ShouldCreateSubsystem(Outer);
#else
	return false;
#endif
}

bool UDAAntiCheatSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

bool UDAAntiCheatSubsystem::IsServerWorld() const
{
	const UWorld* World = GetWorld();
	return World && World->GetNetMode() != NM_Client;
}

void UDAAntiCheatSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (!IsServerWorld())
	{
		return;
	}
	Reports.Reset(UDAAntiCheatSettings::Get().ReportCapacity);
	if (IDAAntiCheatProvider* Provider = DAAntiCheatPrivate::FindProvider())
	{
		Provider->ServerBegin(InWorld);
		bProviderStarted = true;
	}
}

void UDAAntiCheatSubsystem::Deinitialize()
{
	if (bProviderStarted)
	{
		bProviderStarted = false;
		IDAAntiCheatProvider* Provider = DAAntiCheatPrivate::FindProvider();
		UWorld* World = GetWorld();
		if (Provider && World)
		{
			Provider->ServerEnd(*World);
		}
	}
	Super::Deinitialize();
}

EDACheatVerdict UDAAntiCheatSubsystem::ValidateMovement(const FDAMovementSample& Move)
{
	return EDACheatVerdict::Allow;
}

EDACheatVerdict UDAAntiCheatSubsystem::ValidateHit(const FDAHitSample& Hit)
{
	return EDACheatVerdict::Allow;
}

EDACheatVerdict UDAAntiCheatSubsystem::ValidateTransaction(const FDATransactionSample& Transaction)
{
	return EDACheatVerdict::Allow;
}

double UDAAntiCheatSubsystem::ScoreAnomaly(const AActor* Player, EDAAnomalyMetric Metric, double Observed, double Expected, double Variance)
{
	return 0.0;
}

void UDAAntiCheatSubsystem::SubmitReport(const FDACheatReport& Report)
{
	if (!IsServerWorld())
	{
		return;
	}
	Reports.Push(Report);
	if (bProviderStarted && Report.Check != EDACheatCheck::ThirdParty)
	{
		if (IDAAntiCheatProvider* Provider = DAAntiCheatPrivate::FindProvider())
		{
			Provider->OnReport(Report);
		}
	}
}

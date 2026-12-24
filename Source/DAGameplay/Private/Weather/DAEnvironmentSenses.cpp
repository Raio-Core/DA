// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Weather/DAEnvironmentSenses.h"
#include "Engine/World.h"

namespace DAEnvironmentSensesPrivate
{
	constexpr float MinSenseScale = 0.05f;
	constexpr float MaxAimSpreadDegrees = 15.f;

	float SanitizeScale(float Value)
	{
		return FMath::IsFinite(Value) ? FMath::Clamp(Value, MinSenseScale, 1.f) : 1.f;
	}
}

float FDAEnvironmentSenses::GetAimSpread(float WeaponProjectileSpeed) const
{
	if (AimSpreadDegrees <= 0.f || WeaponProjectileSpeed <= 0.f)
	{
		return 0.f;
	}
	return AimSpreadDegrees * FMath::Clamp(SpreadReferenceSpeed / WeaponProjectileSpeed, 0.5f, 3.f);
}

bool UDAEnvironmentSensesSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld();
}

void UDAEnvironmentSensesSubsystem::Deinitialize()
{
	Provider.Reset();
	ProviderOwner.Reset();
	Super::Deinitialize();
}

FDAEnvironmentSenses UDAEnvironmentSensesSubsystem::GetSenses(const UObject* WorldContextObject, const FVector& Location)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	const UDAEnvironmentSensesSubsystem* Self = World ? World->GetSubsystem<UDAEnvironmentSensesSubsystem>() : nullptr;
	if (!Self || !Self->Provider)
	{
		return FDAEnvironmentSenses();
	}
	return Sanitize(Self->Provider(Location));
}

void UDAEnvironmentSensesSubsystem::RegisterProvider(const UObject* Owner, FProvider InProvider)
{
	Provider = MoveTemp(InProvider);
	ProviderOwner = Owner;
}

void UDAEnvironmentSensesSubsystem::UnregisterProvider(const UObject* Owner)
{
	if (ProviderOwner.Get() == Owner)
	{
		Provider.Reset();
		ProviderOwner.Reset();
	}
}

FDAEnvironmentSenses UDAEnvironmentSensesSubsystem::Sanitize(const FDAEnvironmentSenses& In)
{
	using namespace DAEnvironmentSensesPrivate;
	FDAEnvironmentSenses Out;
	Out.Sight = SanitizeScale(In.Sight);
	Out.Hearing = SanitizeScale(In.Hearing);
	Out.Notice = SanitizeScale(In.Notice);
	Out.ProjectileSpeed = SanitizeScale(In.ProjectileSpeed);
	Out.AimSpreadDegrees = FMath::IsFinite(In.AimSpreadDegrees) ? FMath::Clamp(In.AimSpreadDegrees, 0.f, MaxAimSpreadDegrees) : 0.f;
	Out.SpreadReferenceSpeed = FMath::IsFinite(In.SpreadReferenceSpeed) ? FMath::Max(1.f, In.SpreadReferenceSpeed) : Out.SpreadReferenceSpeed;
	return Out;
}

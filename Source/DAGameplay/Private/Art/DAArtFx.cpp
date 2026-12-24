// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Art/DAArtFx.h"

#include "Art/DAPlaceholderArtRules.h"
#include "Components/AudioComponent.h"
#include "Components/SceneComponent.h"
#include "GameFramework/Actor.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "UObject/UnrealType.h"

namespace DAArtFxPrivate
{
	/** An effect asset class, the component that plays it and the component property that holds the asset. */
	struct FEffectKind
	{
		const TCHAR* AssetClass;
		const TCHAR* ComponentClass;
		const TCHAR* AssetProperty;
	};

	// Both found by name: Niagara so DAGameplay needs no Niagara dependency, Cascade so nothing breaks if the engine
	// drops its headers. A kind whose classes are not loaded is skipped.
	const FEffectKind EffectKinds[] = {
		{ TEXT("/Script/Niagara.NiagaraSystem"), TEXT("/Script/Niagara.NiagaraComponent"), TEXT("Asset") },
		{ TEXT("/Script/Engine.ParticleSystem"), TEXT("/Script/Engine.ParticleSystemComponent"), TEXT("Template") },
	};

	const FEffectKind* FindEffectKind(const UObject* Asset)
	{
		if (!Asset)
		{
			return nullptr;
		}
		for (const FEffectKind& Kind : EffectKinds)
		{
			const UClass* AssetClass = FindObject<UClass>(nullptr, Kind.AssetClass);
			if (AssetClass && Asset->IsA(AssetClass))
			{
				return &Kind;
			}
		}
		return nullptr;
	}
}

int32 FDAArtFx::ClassDepth(const UClass* Class)
{
	int32 Depth = 0;
	for (const UClass* Step = Class; Step && Step != AActor::StaticClass(); Step = Step->GetSuperClass())
	{
		++Depth;
	}
	return Depth;
}

FString FDAArtFx::ReadProperty(const AActor& Actor, FName PropertyName, bool& bOutFound, bool& bOutNumeric, double& OutNumber)
{
	bOutFound = false;
	bOutNumeric = false;
	OutNumber = 0.0;
	if (PropertyName.IsNone())
	{
		return FString();
	}
	const FProperty* Property = FindFProperty<FProperty>(Actor.GetClass(), PropertyName);
	if (!Property)
	{
		return FString();
	}
	bOutFound = true;
	const void* ValuePtr = Property->ContainerPtrToValuePtr<void>(&Actor);
	if (const FNumericProperty* Numeric = CastField<FNumericProperty>(Property); Numeric && !Numeric->IsEnum())
	{
		bOutNumeric = true;
		OutNumber = Numeric->IsFloatingPoint() ? Numeric->GetFloatingPointPropertyValue(ValuePtr) : static_cast<double>(Numeric->GetSignedIntPropertyValue(ValuePtr));
	}
	else if (const FBoolProperty* BoolProperty = CastField<FBoolProperty>(Property))
	{
		bOutNumeric = true;
		OutNumber = BoolProperty->GetPropertyValue(ValuePtr) ? 1.0 : 0.0;
	}
	FString Exported;
	Property->ExportTextItem_InContainer(Exported, &Actor, nullptr, nullptr, PPF_None);
	return Exported;
}

bool FDAArtFx::PropertyMatches(const AActor& Actor, FName PropertyName, const FString& Wanted)
{
	if (PropertyName.IsNone())
	{
		return true;
	}
	bool bFound = false;
	bool bNumeric = false;
	double Number = 0.0;
	const FString Text = ReadProperty(Actor, PropertyName, bFound, bNumeric, Number);
	return bFound && FDAPlaceholderArtRules::ValueMatches(Text, Wanted);
}

bool FDAArtFx::IsEffectAsset(const UObject* Asset)
{
	return DAArtFxPrivate::FindEffectKind(Asset) != nullptr;
}

USceneComponent* FDAArtFx::SpawnEffect(UObject* Asset, USceneComponent* Parent, const FVector& WorldLocation, const FVector& Scale, bool bOneShot)
{
	AActor* Owner = Parent ? Parent->GetOwner() : nullptr;
	if (!Owner || !IsEffectAsset(Asset))
	{
		return nullptr;
	}
	const DAArtFxPrivate::FEffectKind* Kind = DAArtFxPrivate::FindEffectKind(Asset);
	UClass* ComponentClass = Kind ? FindObject<UClass>(nullptr, Kind->ComponentClass) : nullptr;
	FObjectPropertyBase* AssetProperty = ComponentClass ? FindFProperty<FObjectPropertyBase>(ComponentClass, Kind->AssetProperty) : nullptr;
	if (!AssetProperty || !ComponentClass->IsChildOf(USceneComponent::StaticClass()))
	{
		return nullptr;
	}
	USceneComponent* Made = NewObject<USceneComponent>(Owner, ComponentClass, NAME_None, RF_Transient);
	// Set before the component registers, so it activates with the asset already in place.
	AssetProperty->SetObjectPropertyValue_InContainer(Made, Asset);
	if (FBoolProperty* AutoDestroy = FindFProperty<FBoolProperty>(ComponentClass, TEXT("bAutoDestroy")))
	{
		AutoDestroy->SetPropertyValue_InContainer(Made, bOneShot);
	}
	Made->bAutoActivate = true;
	Made->SetMobility(EComponentMobility::Movable);
	Made->SetUsingAbsoluteScale(true);
	Made->SetupAttachment(Parent);
	Made->RegisterComponent();
	Made->SetWorldLocationAndRotation(WorldLocation, Parent->GetComponentQuat());
	Made->SetWorldScale3D(Scale);
	return Made;
}

UAudioComponent* FDAArtFx::MakeSound(USoundBase* Sound, USoundAttenuation* Attenuation, USceneComponent* Parent, const FVector& WorldLocation,
	float Volume, float FalloffCm, bool bAutoDestroy)
{
	AActor* Owner = Parent ? Parent->GetOwner() : nullptr;
	if (!Owner || !Sound)
	{
		return nullptr;
	}
	UAudioComponent* Audio = NewObject<UAudioComponent>(Owner, NAME_None, RF_Transient);
	Audio->SetSound(Sound);
	Audio->bAutoActivate = false;
	Audio->bAutoDestroy = bAutoDestroy;
	Audio->bAllowSpatialization = true;
	Audio->VolumeMultiplier = Volume;
	if (Attenuation)
	{
		Audio->AttenuationSettings = Attenuation;
	}
	else
	{
		Audio->bOverrideAttenuation = true;
		Audio->AttenuationOverrides.bAttenuate = true;
		Audio->AttenuationOverrides.bSpatialize = true;
		Audio->AttenuationOverrides.FalloffDistance = FMath::Max(100.f, FalloffCm);
		// Full volume within the first sixth, then the fall-off: close enough to hear the crackle, quiet a street away.
		Audio->AttenuationOverrides.AttenuationShapeExtents = FVector(FMath::Max(50.f, FalloffCm / 6.f), 0.f, 0.f);
	}
	Audio->SetMobility(EComponentMobility::Movable);
	Audio->SetupAttachment(Parent);
	Audio->RegisterComponent();
	Audio->SetWorldLocation(WorldLocation);
	return Audio;
}

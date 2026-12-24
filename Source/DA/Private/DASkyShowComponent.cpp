// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DASkyShowComponent.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "DASkySettings.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "World/DAWeather.h"
#include "World/DAWorldEnvironment.h"
#include "World/DAWorldEnvironmentSettings.h"

namespace DASkyShowComponentPrivate
{
	/** Far past the edge of the map and its sea, and still well inside the depth range. */
	constexpr double DomeRadius = 4000000.0;
	constexpr double RingRadii[] = {250.0, 700.0, 1900.0};

	static FLinearColor Pack(const FVector& Direction, float W)
	{
		return FLinearColor(static_cast<float>(Direction.X), static_cast<float>(Direction.Y), static_cast<float>(Direction.Z), W);
	}
}

UStaticMeshComponent* UDASkyShowComponent::AddShell(const TCHAR* MeshPath, UMaterialInterface* Material, double RadiusCm)
{
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, MeshPath);
	AActor* Owner = GetOwner();
	if (!Mesh || !Material || !Owner)
	{
		return nullptr;
	}
	UStaticMeshComponent* Shell = NewObject<UStaticMeshComponent>(Owner, NAME_None, RF_Transient);
	Shell->SetMobility(EComponentMobility::Movable);
	Shell->SetUsingAbsoluteLocation(true);
	Shell->SetUsingAbsoluteRotation(true);
	Shell->SetUsingAbsoluteScale(true);
	Shell->SetStaticMesh(Mesh);
	Shell->SetMaterial(0, Material);
	Shell->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Shell->SetCanEverAffectNavigation(false);
	Shell->SetCastShadow(false);
	Shell->bAffectDynamicIndirectLighting = false;
	Shell->bAffectDistanceFieldLighting = false;
	Shell->bVisibleInRayTracing = false;
	Shell->SetWorldScale3D(FVector(RadiusCm / FMath::Max(1.0, Mesh->GetBounds().BoxExtent.X)));
	Shell->RegisterComponent();
	return Shell;
}

void UDASkyShowComponent::Build()
{
	using namespace DASkyShowComponentPrivate;
	bBuilt = true;
	UWorld* World = GetWorld();
	const UDASkySettings* Settings = GetDefault<UDASkySettings>();
	if (!World)
	{
		return;
	}

	if (const UMaterialParameterCollection* Collection = Settings->SharedValues.LoadSynchronous())
	{
		Shared = World->GetParameterCollectionInstance(Collection);
	}

	if (Settings->bNightSky && Shared)
	{
		Dome = AddShell(TEXT("/Engine/EngineSky/SM_SkySphere.SM_SkySphere"), Settings->NightSkyMaterial.LoadSynchronous(), DomeRadius);
	}

	if (Settings->bFallingRainAndSnow)
	{
		if (UMaterialInterface* Falling = Settings->FallingMaterial.LoadSynchronous())
		{
			for (int32 Index = 0; Index < UE_ARRAY_COUNT(RingRadii); ++Index)
			{
				UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(Falling, this);
				if (UStaticMeshComponent* Ring = AddShell(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), Material, RingRadii[Index]))
				{
					Material->SetScalarParameterValue(TEXT("Radius"), static_cast<float>(RingRadii[Index]));
					// Taller than wide, so the rain does not end in mid-air when looking up.
					Ring->SetWorldScale3D(Ring->GetComponentScale() * FVector(1.0, 1.0, 2.5));
					Ring->SetTranslucentSortPriority(-Index);
					Ring->SetVisibility(false);
					Rings.Add(Ring);
					RingMaterials.Add(Material);
				}
			}
		}
	}

	if (Settings->bClouds)
	{
		if (UMaterialInterface* Cloudy = Settings->CloudMaterial.LoadSynchronous())
		{
			for (TActorIterator<AVolumetricCloud> It(World); It; ++It)
			{
				Clouds = It->FindComponentByClass<UVolumetricCloudComponent>();
				break;
			}
			if (!Clouds && GetOwner())
			{
				Clouds = NewObject<UVolumetricCloudComponent>(GetOwner(), NAME_None, RF_Transient);
				Clouds->RegisterComponent();
			}
			if (Clouds)
			{
				CloudMaterial = UMaterialInstanceDynamic::Create(Cloudy, this);
				Clouds->SetMaterial(CloudMaterial);
				Clouds->SetLayerBottomAltitude(Settings->CloudBottomKm);
				Clouds->SetLayerHeight(Settings->CloudHeightKm);
				Clouds->SetViewSampleCountScale(Settings->CloudQuality);
			}
		}
	}
}

void UDASkyShowComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	for (UStaticMeshComponent* Ring : Rings)
	{
		if (Ring)
		{
			Ring->DestroyComponent();
		}
	}
	Rings.Reset();
	RingMaterials.Reset();
	if (Dome)
	{
		Dome->DestroyComponent();
		Dome = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

bool UDASkyShowComponent::IsUnderRoof(const FVector& Eye)
{
	const UWorld* World = GetWorld();
	const double Now = World->GetTimeSeconds();
	if (Now >= NextRoofCheck)
	{
		NextRoofCheck = Now + 0.25;
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(DASkyRoof), false);
		if (const APlayerController* Player = World->GetFirstPlayerController())
		{
			Params.AddIgnoredActor(Player->GetPawn());
		}
		bRoofed = World->LineTraceSingleByChannel(Hit, Eye, Eye + FVector(0.0, 0.0, 3000.0), ECC_Visibility, Params);
	}
	return bRoofed;
}

void UDASkyShowComponent::ShowClouds(const FDAWeatherLook& Look)
{
	if (!CloudMaterial)
	{
		return;
	}
	const UDASkySettings* Settings = GetDefault<UDASkySettings>();
	for (const FDACloudControl& Control : Settings->CloudControls)
	{
		const float Amount = Control.Follows == EDACloudDriver::Cover ? Look.CloudCover
			: Control.Follows == EDACloudDriver::Storm ? FMath::Max(Look.Lightning, Look.Rain * 0.6f)
			: Control.Follows == EDACloudDriver::Wind ? Look.Wind
			: Lightning;
		CloudMaterial->SetScalarParameterValue(Control.Parameter, FMath::Lerp(Control.AtNone, Control.AtFull, FMath::Clamp(Amount, 0.f, 1.f)));
	}
}

void UDASkyShowComponent::ShowFalling(const FDAWeatherLook& Look, const FVector& Eye)
{
	const float Amount = FMath::Max(Look.Rain, Look.Snow);
	const bool bAny = Amount > 0.01f;
	const bool bUnderRoof = bAny && Rings.Num() > 0 && IsUnderRoof(Eye);
	for (int32 Index = 0; Index < Rings.Num(); ++Index)
	{
		// Indoors only the farthest ring is left, for what is seen through a door or a window.
		const bool bShow = bAny && (!bUnderRoof || Index == Rings.Num() - 1);
		Rings[Index]->SetVisibility(bShow);
		if (bShow)
		{
			Rings[Index]->SetWorldLocation(Eye);
			Rings[Index]->SetWorldRotation(FRotator(-FMath::Clamp(Look.Wind, 0.f, 1.f) * (Look.Snow > Look.Rain ? 24.f : 14.f), 35.f, 0.f));
			RingMaterials[Index]->SetScalarParameterValue(TEXT("Rain"), Look.Rain);
			RingMaterials[Index]->SetScalarParameterValue(TEXT("Snow"), Look.Snow);
		}
	}
}

void UDASkyShowComponent::Show(const ADAWorldEnvironment& Environment, const FDASkyState& Sky, const FDAWeatherLook& Look)
{
	using namespace DASkyShowComponentPrivate;
	if (!bBuilt)
	{
		Build();
	}
	const UDASkySettings* Settings = GetDefault<UDASkySettings>();
	const FDASkyShowRules& Rules = Settings->Show;
	const FDAWorldTimeRules& Time = GetDefault<UDAWorldEnvironmentSettings>()->Time;
	const double WorldSeconds = Environment.GetWorldSeconds();
	const double Clock = WorldSeconds / FMath::Max(0.01, static_cast<double>(Environment.GetTimeRatio()));

	// A long gap or a step back is a load or an admin's skip: nobody saw what fell in between.
	const double Hours = (WorldSeconds - LastWorldSeconds) / 3600.0;
	Ground = LastWorldSeconds < 0.0 || Hours < 0.0 || Hours > 6.0
		? FDASkyShow::StartingGround(Look, Sky.Season)
		: FDASkyShow::Weather(Rules, Ground, Look, Sky.Season, Sky.Daylight, static_cast<float>(Hours));
	LastWorldSeconds = WorldSeconds;
	Lightning = FDASkyShow::LightningAt(Rules, Clock, Look.Lightning) * Settings->LightningStrength;

	FVector Eye = FVector::ZeroVector;
	if (const APlayerController* Player = GetWorld()->GetFirstPlayerController(); Player && Player->PlayerCameraManager)
	{
		Eye = Player->PlayerCameraManager->GetCameraLocation();
	}
	if (Dome)
	{
		Dome->SetWorldLocation(Eye);
	}
	ShowClouds(Look);
	ShowFalling(Look, Eye);

	if (!Shared)
	{
		return;
	}
	const FQuat Stars = FDASkyShow::StarRotation(Time, Sky, Environment.GetSkyDayFraction());
	Shared->SetVectorParameterValue(TEXT("StarX"), Pack(Stars.GetAxisX(), 0.f));
	Shared->SetVectorParameterValue(TEXT("StarY"), Pack(Stars.GetAxisY(), 0.f));
	Shared->SetVectorParameterValue(TEXT("StarZ"), Pack(Stars.GetAxisZ(), 0.f));
	Shared->SetVectorParameterValue(TEXT("SunDirection"), Pack(Sky.SunDirection, Sky.Daylight));
	Shared->SetVectorParameterValue(TEXT("MoonDirection"), Pack(Sky.MoonDirection, Sky.MoonIllumination));
	const float Strength = FDASkyShow::ShowerStrength(Rules, Sky, Time.DaysPerYear);
	for (int32 Slot = 0; Slot < FDASkyShow::MeteorSlots; ++Slot)
	{
		const FDAMeteor Meteor = FDASkyShow::MeteorAt(Rules, Clock, Slot, Strength);
		Shared->SetVectorParameterValue(*FString::Printf(TEXT("Meteor%dFrom"), Slot), Pack(Meteor.From, Meteor.Brightness));
		Shared->SetVectorParameterValue(*FString::Printf(TEXT("Meteor%dTo"), Slot), Pack(Meteor.To, Meteor.Progress));
	}
	const FVector4f Shares = FDASkyShow::SeasonShares(Sky.DayOfYear, Sky.WorldHour / 24.f, Time.DaysPerYear);
	Shared->SetVectorParameterValue(TEXT("Seasons"), FLinearColor(Shares.X, Shares.Y, Shares.Z, Shares.W));
	Shared->SetScalarParameterValue(TEXT("Night"), 1.f - FMath::SmoothStep(0.f, 0.35f, Sky.Daylight));
	Shared->SetScalarParameterValue(TEXT("CloudCover"), Look.CloudCover);
	Shared->SetScalarParameterValue(TEXT("Lightning"), Lightning);
	Shared->SetScalarParameterValue(TEXT("Snow"), Ground.Snow);
	Shared->SetScalarParameterValue(TEXT("Wet"), Ground.Wet);
	Shared->SetScalarParameterValue(TEXT("Wind"), Look.Wind);
}

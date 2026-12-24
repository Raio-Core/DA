// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Information/DASurveyLandmark.h"
#include "Components/SceneComponent.h"

ADASurveyLandmark::ADASurveyLandmark()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

FDASurveyFeature ADASurveyLandmark::GetSurveyFeature() const
{
	FDASurveyFeature Feature;
	Feature.FeatureKey = GetFName();
	Feature.Kind = Kind;
	Feature.Detail = Detail;
	const FVector Where = GetActorLocation();
	Feature.Location = FVector2D(Where.X, Where.Y);
	Feature.bActive = bLandmarkActive;
	return Feature;
}

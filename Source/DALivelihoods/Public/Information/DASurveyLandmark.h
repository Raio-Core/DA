// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Information/DASurveyMaps.h"
#include "DASurveyLandmark.generated.h"

/**
 * A place a surveyor can mark that isn't a gathering node: a ford, a Rootrot outbreak, a camp spot, a spring. Place it
 * in the level and pick its Kind. Server code turns it on and off (a Rootrot patch burned out, a ford washed away), and
 * maps drawn before the change go on showing it until they are redrawn. Server only; it has no look of its own.
 */
UCLASS(Blueprintable, meta = (DisplayName = "DA Survey Landmark"))
class DALIVELIHOODS_API ADASurveyLandmark : public AActor
{
	GENERATED_BODY()

public:
	ADASurveyLandmark();

	/** What surveyors see here right now. */
	FDASurveyFeature GetSurveyFeature() const;

	/** Server: the landmark is there (true) or gone (false). */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Survey")
	void SetLandmarkActive(bool bActive) { bLandmarkActive = bActive; }

	UFUNCTION(BlueprintPure, Category = "Survey")
	bool IsLandmarkActive() const { return bLandmarkActive; }

protected:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survey")
	EDASurveyFeatureKind Kind = EDASurveyFeatureKind::Ford;

	/** Extra wording for the mark, for example the river's name. Optional. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survey")
	FName Detail;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survey")
	bool bLandmarkActive = true;
};

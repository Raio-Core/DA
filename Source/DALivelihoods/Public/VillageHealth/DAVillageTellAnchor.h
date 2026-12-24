// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DAVillageTellAnchor.generated.h"

class USoundAttenuation;
class USoundBase;

/** What a tell anchor shows. */
UENUM(BlueprintType)
enum class EDAVillageTellKind : uint8
{
	/** House chimneys: people at home with food in the pot. */
	Hearth,
	/** The smithy chimney and ringing: smiths at work. */
	Smithy,
	/** Any workshop yard: carpenters, smiths, tanners and cooks at work. */
	Workshop,
	/** The mill wheel and threshing floor: grain in store and fields in growth. */
	Mill,
	/** The parish bell: tolls once for each new death. */
	Bell,
};

/**
 * Place one at a chimney, smithy, workshop, mill wheel or bell tower. On every screen (never on a dedicated server) it is
 * driven by its settlement's replicated health; the server never reads it.
 *
 * Built-in behaviour (add the components in a Blueprint child):
 *  - every FX component (Niagara or Cascade) gets the float parameter IntensityParameter (0 to 1), and is switched off
 *    below ActiveThreshold. TODO(art): smoke systems that read "Intensity".
 *  - a Rotating Movement component turns at its own rate times the level (the mill wheel).
 *  - Bell: TollSound plays once per toll. TODO(art): a bell sound and attenuation.
 * OnIntensityChanged and OnBellToll let a Blueprint do anything else.
 */
UCLASS(Blueprintable)
class DALIVELIHOODS_API ADAVillageTellAnchor : public AActor
{
	GENERATED_BODY()

public:
	ADAVillageTellAnchor();

	UFUNCTION(BlueprintPure, Category = "Village Tells")
	EDAVillageTellKind GetTellKind() const { return TellKind; }

	/** The settlement region this anchor follows (resolved to the nearest settlement at begin play when left empty). */
	UFUNCTION(BlueprintPure, Category = "Village Tells")
	FName GetSettlementRegion() const { return SettlementRegion; }

	/** Client: sets the level (0 to 1). Called by UDAVillageTellsSubsystem. */
	void ApplyIntensity(float Value);

	/** Client: tolls Count times, TollIntervalSeconds apart. Ignored by anchors that are not bells. */
	void Toll(int32 Count, float TollIntervalSeconds);

	UFUNCTION(BlueprintPure, Category = "Village Tells")
	float GetIntensity() const { return Intensity; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** The level changed. 0 to 1. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Village Tells")
	void OnIntensityChanged(float NewIntensity);

	/** One toll of the bell (TollNumber counts from 1 in this burst). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Village Tells")
	void OnBellToll(int32 TollNumber);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Village Tells")
	EDAVillageTellKind TellKind = EDAVillageTellKind::Hearth;

	/** The settlement's region (ADASettlement Region). Empty = the nearest settlement. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Village Tells")
	FName SettlementRegion;

	/** FX float parameter set to the level. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Village Tells")
	FName IntensityParameter = TEXT("Intensity");

	/** FX components switch off below this level (a cold chimney, an idle smithy). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Village Tells", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ActiveThreshold = 0.05f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Village Tells|Bell")
	TObjectPtr<USoundBase> TollSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Village Tells|Bell")
	TObjectPtr<USoundAttenuation> TollAttenuation;

private:
	void PlayNextToll();

	float Intensity = -1.f;
	bool bHaveBaseRotation = false;
	FRotator BaseRotationRate = FRotator::ZeroRotator;
	int32 TollsLeft = 0;
	int32 TollsPlayed = 0;
	FTimerHandle TollTimer;
};

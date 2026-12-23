// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Performance/DAPerformanceSettings.h"
#include "DAUIMinimapCapture.generated.h"

class USceneCaptureComponent2D;
class UTextureRenderTarget2D;

/**
 * A top-down orthographic camera that draws the ground around the player into a small texture, for the minimap's
 * live ground view. Spawned by UDAUIMinimap on the local machine only: not replicated, not saved, never on a
 * dedicated server. It renders at most a few times a second, only while the minimap keeps feeding it a view, and
 * only when that view has changed (Project Settings > DarkAge Performance > Minimap).
 */
UCLASS(NotPlaceable, Transient)
class DAUI_API ADAUIMinimapCapture : public AActor
{
	GENERATED_BODY()

public:
	ADAUIMinimapCapture();

	/**
	 * Creates the texture and sets how often to render. bLit uses the final lit picture (follows day and night);
	 * otherwise the unlit surface colours, which stay readable at night and are cheaper.
	 */
	void Configure(int32 Resolution, float IntervalSeconds, float HeightCm, bool bLit);

	/**
	 * Where to look: Centre on the ground, WidthCm from the left edge to the right, TopHeadingDeg at the top of the
	 * picture, and Aspect (width / height) of the minimap so the picture is not stretched. Call every frame the
	 * minimap is drawn; the camera stops rendering soon after the calls stop.
	 */
	void SetView(const FVector& Centre, double WidthCm, double TopHeadingDeg, double Aspect);

	UTextureRenderTarget2D* GetRenderTarget() const { return RenderTarget; }

	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY(VisibleAnywhere, Category = "Minimap")
	TObjectPtr<USceneCaptureComponent2D> Capture;

	UPROPERTY(Transient)
	TObjectPtr<UTextureRenderTarget2D> RenderTarget;

	int32 Resolution = 512;
	float IntervalSeconds = 0.1f;
	float HeightCm = 50000.f;
	float SecondsSinceCapture = 0.f;
	/** Time since SetView last ran; the minimap is hidden (its tick stopped) once this grows. */
	float SecondsSinceView = 1000.f;
	FDAPerformanceRules::FMinimapView CapturedView;
	FDAPerformanceRules::FMinimapView WantedView;
	/** The first picture, and the first after a resize, are always taken. */
	bool bForceCapture = true;
};

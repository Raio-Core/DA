// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DAUIMinimapCapture.generated.h"

class USceneCaptureComponent2D;
class UTextureRenderTarget2D;

/**
 * A top-down orthographic camera that draws the area around the player into a small texture for the minimap.
 * Spawned by UDAUIMinimap on the local machine only: it is not replicated, not saved and never exists on a dedicated
 * server. It renders a few times a second instead of every frame to keep the cost down.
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

	/** Where to look: Centre on the ground, RadiusCm to each edge, TopHeadingDeg at the top of the picture. */
	void SetView(const FVector& Centre, float RadiusCm, float TopHeadingDeg);

	/** Stop rendering while the minimap is hidden. */
	void SetCapturing(bool bInCapturing) { bCapturing = bInCapturing; }

	UTextureRenderTarget2D* GetRenderTarget() const { return RenderTarget; }

	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY(VisibleAnywhere, Category = "Minimap")
	TObjectPtr<USceneCaptureComponent2D> Capture;

	UPROPERTY(Transient)
	TObjectPtr<UTextureRenderTarget2D> RenderTarget;

	float IntervalSeconds = 0.1f;
	float HeightCm = 50000.f;
	float SecondsSinceCapture = 0.f;
	bool bCapturing = true;
	bool bHasView = false;
};

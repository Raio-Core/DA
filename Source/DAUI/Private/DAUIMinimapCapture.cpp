// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUIMinimapCapture.h"

#include "Components/SceneCaptureComponent2D.h"
#include "Engine/TextureRenderTarget2D.h"

ADAUIMinimapCapture::ADAUIMinimapCapture()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
	bReplicates = false;
	SetCanBeDamaged(false);
	SetActorEnableCollision(false);

	Capture = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("Capture"));
	RootComponent = Capture;
	Capture->ProjectionType = ECameraProjectionMode::Orthographic;
	Capture->OrthoWidth = 12000.f;
	Capture->bCaptureEveryFrame = false;
	Capture->bCaptureOnMovement = false;
	Capture->CaptureSource = ESceneCaptureSource::SCS_BaseColor;
	// Seen from straight above, fog and sky only wash the picture out.
	Capture->ShowFlags.SetFog(false);
	Capture->ShowFlags.SetVolumetricFog(false);
	Capture->ShowFlags.SetAtmosphere(false);
	Capture->ShowFlags.SetMotionBlur(false);
}

void ADAUIMinimapCapture::Configure(int32 Resolution, float InIntervalSeconds, float InHeightCm, bool bLit)
{
	IntervalSeconds = FMath::Max(0.02f, InIntervalSeconds);
	HeightCm = FMath::Max(1000.f, InHeightCm);

	const int32 Pixels = FMath::Clamp(Resolution, 64, 2048);
	RenderTarget = NewObject<UTextureRenderTarget2D>(this, TEXT("MinimapTarget"), RF_Transient);
	// Unlit surface colour is linear, so it goes in a float target; the lit LDR picture is ready to show as 8-bit.
	RenderTarget->RenderTargetFormat = bLit ? ETextureRenderTargetFormat::RTF_RGBA8 : ETextureRenderTargetFormat::RTF_RGBA16f;
	RenderTarget->ClearColor = FLinearColor(0.55f, 0.47f, 0.33f, 1.f);
	RenderTarget->InitAutoFormat(Pixels, Pixels);
	RenderTarget->UpdateResourceImmediate(true);

	Capture->CaptureSource = bLit ? ESceneCaptureSource::SCS_FinalColorLDR : ESceneCaptureSource::SCS_BaseColor;
	Capture->TextureTarget = RenderTarget;
	SecondsSinceCapture = IntervalSeconds;
}

void ADAUIMinimapCapture::SetView(const FVector& Centre, float RadiusCm, float TopHeadingDeg)
{
	// Looking straight down, the picture's top is the camera's yaw direction and its right is east of that.
	SetActorLocationAndRotation(Centre + FVector(0.0, 0.0, HeightCm), FRotator(-90.0, TopHeadingDeg, 0.0));
	Capture->OrthoWidth = FMath::Max(100.f, RadiusCm * 2.f);
	bHasView = true;
}

void ADAUIMinimapCapture::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	SecondsSinceCapture += DeltaSeconds;
	if (!bCapturing || !bHasView || !RenderTarget || SecondsSinceCapture < IntervalSeconds)
	{
		return;
	}
	SecondsSinceCapture = 0.f;
	Capture->CaptureScene();
}

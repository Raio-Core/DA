// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUIMinimapCapture.h"

#include "Components/SceneCaptureComponent2D.h"
#include "DAUIMinimapExtraLogic.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Performance/DAPerformanceSettings.h"

namespace
{
	/** Stop rendering this long after the minimap stops asking (hidden, collapsed or gone). */
	constexpr float StopAfterSeconds = 0.5f;
}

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

void ADAUIMinimapCapture::Configure(int32 InResolution, float InIntervalSeconds, float InHeightCm, bool bLit)
{
	Resolution = FMath::Clamp(InResolution, 64, 2048);
	IntervalSeconds = FMath::Max(0.02f, InIntervalSeconds);
	HeightCm = FMath::Max(1000.f, InHeightCm);

	RenderTarget = NewObject<UTextureRenderTarget2D>(this, TEXT("MinimapGroundTarget"), RF_Transient);
	// Unlit surface colour is linear, so it goes in a float target; the lit LDR picture is ready to show as 8-bit.
	RenderTarget->RenderTargetFormat = bLit ? ETextureRenderTargetFormat::RTF_RGBA8 : ETextureRenderTargetFormat::RTF_RGBA16f;
	RenderTarget->ClearColor = FLinearColor(0.25f, 0.22f, 0.17f, 1.f);
	RenderTarget->InitAutoFormat(Resolution, Resolution);
	RenderTarget->UpdateResourceImmediate(true);

	Capture->CaptureSource = bLit ? ESceneCaptureSource::SCS_FinalColorLDR : ESceneCaptureSource::SCS_BaseColor;
	Capture->TextureTarget = RenderTarget;
	if (!bLit && FDAPerformanceRules::IsEnabled() && GetDefault<UDAPerformanceSettings>()->Minimap.bSkipLightingWhenUnlit)
	{
		// The surface-colour picture shows none of this.
		Capture->ShowFlags.SetDynamicShadows(false);
		Capture->ShowFlags.SetGlobalIllumination(false);
		Capture->ShowFlags.SetLumenGlobalIllumination(false);
		Capture->ShowFlags.SetLumenReflections(false);
		Capture->ShowFlags.SetAmbientOcclusion(false);
	}
	SecondsSinceCapture = IntervalSeconds;
}

void ADAUIMinimapCapture::SetView(const FVector& Centre, double WidthCm, double TopHeadingDeg, double Aspect)
{
	// Looking straight down, the picture's top is the camera's yaw direction and its right is east of that.
	SetActorLocationAndRotation(Centre + FVector(0.0, 0.0, HeightCm), FRotator(-90.0, TopHeadingDeg, 0.0));
	Capture->OrthoWidth = static_cast<float>(FMath::Max(100.0, WidthCm));

	// A non-square minimap gets a texture of the same shape, so the ground is not stretched.
	if (RenderTarget)
	{
		int32 Width = 0;
		int32 Height = 0;
		DAUIMinimapLogic::GroundTargetSize(Resolution, Aspect, Width, Height);
		if (Width != RenderTarget->SizeX || Height != RenderTarget->SizeY)
		{
			RenderTarget->ResizeTarget(Width, Height);
			bForceCapture = true; // The new texture is empty.
		}
	}
	WantedView.Centre = Centre;
	WantedView.WidthCm = WidthCm;
	WantedView.HeadingDegrees = TopHeadingDeg;
	SecondsSinceView = 0.f;
}

void ADAUIMinimapCapture::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	SecondsSinceCapture += DeltaSeconds;
	SecondsSinceView += DeltaSeconds;
	if (!RenderTarget || SecondsSinceView > StopAfterSeconds || SecondsSinceCapture < IntervalSeconds)
	{
		return;
	}
	if (!bForceCapture && FDAPerformanceRules::IsEnabled()
		&& !FDAPerformanceRules::NeedsMinimapPicture(GetDefault<UDAPerformanceSettings>()->Minimap, CapturedView, WantedView, SecondsSinceCapture, IntervalSeconds))
	{
		return;
	}
	SecondsSinceCapture = 0.f;
	bForceCapture = false;
	CapturedView = WantedView;
	Capture->CaptureScene();
}

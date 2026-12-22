// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Wildlife/DAAmbientBird.h"
#include "Animation/AnimSequenceBase.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Misc/PackageName.h"
#include "Wildlife/DACreatureLooks.h"
#include "Wildlife/DAWildlifeSettings.h"

namespace DAAmbientBirdPrivate
{
	uint32 Next(uint32& Roll)
	{
		Roll = Roll * 1664525u + 1013904223u;
		return Roll >> 8;
	}

	float Unit(uint32& Roll)
	{
		return static_cast<float>(Next(Roll) & 0xFFFF) / 65535.f;
	}
}

ADAAmbientBird::ADAAmbientBird()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = false;
	SetCanBeDamaged(false);

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Body = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(RootComponent);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetGenerateOverlapEvents(false);
	Body->bEnableUpdateRateOptimizations = true;
	Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	Body->bComponentUseFixedSkelBounds = true;
}

bool ADAAmbientBird::InitLook(const FDABirdLook& Look, uint32 Seed)
{
	if (Look.Mesh.IsNull() || !FPackageName::DoesPackageExist(Look.Mesh.GetLongPackageName()))
	{
		return false;
	}
	USkeletalMesh* Mesh = Look.Mesh.LoadSynchronous();
	if (!Mesh)
	{
		return false;
	}
	const FDAAmbientBirdRules& Rules = GetDefault<UDAWildlifeSettings>()->Birds;
	Body->SetSkeletalMesh(Mesh);
	Body->SetRelativeRotation(FRotator(0.f, Look.MeshYaw, 0.f));
	Body->SetRelativeScale3D(FVector(Look.Scale));
	Body->LDMaxDrawDistance = Rules.DrawDistance;
	Body->SetCachedMaxDrawDistance(Rules.DrawDistance);
	Body->SetCastShadow(Rules.bCastShadows);
	for (const TSoftObjectPtr<UAnimSequenceBase>& Idle : Look.IdleAnims)
	{
		if (UAnimSequenceBase* Clip = Idle.LoadSynchronous())
		{
			IdleAnims.Add(Clip);
		}
	}
	WalkAnim = Look.WalkAnim.LoadSynchronous();
	TakeOffAnim = Look.TakeOffAnim.LoadSynchronous();
	FlyAnim = Look.FlyAnim.LoadSynchronous();
	GlideAnim = Look.GlideAnim.LoadSynchronous();
	LandAnim = Look.LandAnim.LoadSynchronous();
	Roll = Seed | 1u;
	return FlyAnim != nullptr;
}

void ADAAmbientBird::Play(UAnimSequenceBase* Clip, bool bLoop, bool bRandomStart)
{
	if (!Clip || Clip == CurrentClip)
	{
		return;
	}
	CurrentClip = Clip;
	Body->PlayAnimation(Clip, bLoop);
	if (bRandomStart)
	{
		if (UAnimSingleNodeInstance* Node = Body->GetSingleNodeInstance())
		{
			Node->SetPosition(DAAmbientBirdPrivate::Unit(Roll) * Clip->GetPlayLength(), false);
		}
	}
}

void ADAAmbientBird::FlyTo(const FVector& End, bool bLand)
{
	const FDAAmbientBirdRules& Rules = GetDefault<UDAWildlifeSettings>()->Birds;
	const double Now = GetWorld()->GetTimeSeconds();
	FlightStart = GetActorLocation();
	FlightEnd = End;
	const float Distance = FVector::Dist(FlightStart, FlightEnd);
	FlightSeconds = FMath::Max(1.f, Distance / FMath::Max(10.f, Rules.FlySpeed));
	FlightTime = 0.f;
	// Short hops stay low; long flights climb to the cruising height.
	FlightArc = FMath::Min(Rules.FlyHeight, Distance * 0.35f);
	bLandAtEnd = bLand;
	bPlayedLand = false;
	bStrolling = false;
	State = EDAAmbientBirdState::Flying;
	SetActorTickInterval(0.f);
	CurrentClip = nullptr;
	if (TakeOffAnim)
	{
		Play(TakeOffAnim, false);
		TakeOffEndsAt = Now + TakeOffAnim->GetPlayLength();
	}
	else
	{
		Play(FlyAnim, true);
		TakeOffEndsAt = Now;
	}
}

void ADAAmbientBird::Land(double Now)
{
	const FDAAmbientBirdRules& Rules = GetDefault<UDAWildlifeSettings>()->Birds;
	State = EDAAmbientBirdState::Grounded;
	SetActorLocation(FlightEnd);
	SetActorRotation(FRotator(0.f, GetActorRotation().Yaw, 0.f));
	GroundedUntil = Now + FMath::FRandRange(Rules.GroundedSecondsMin, FMath::Max(Rules.GroundedSecondsMin, Rules.GroundedSecondsMax));
	NextChoiceAt = Now + (LandAnim ? LandAnim->GetPlayLength() : 0.f);
	// Sitting birds only need a few looks a second.
	SetActorTickInterval(0.2f);
}

void ADAAmbientBird::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const double Now = GetWorld()->GetTimeSeconds();
	if (State == EDAAmbientBirdState::Flying)
	{
		TickFlying(DeltaSeconds, Now);
	}
	else
	{
		TickGrounded(Now);
	}
}

void ADAAmbientBird::TickFlying(float DeltaSeconds, double Now)
{
	FlightTime += DeltaSeconds;
	const float T = FMath::Clamp(FlightTime / FlightSeconds, 0.f, 1.f);
	const FVector Previous = GetActorLocation();
	FVector Position = FMath::Lerp(FlightStart, FlightEnd, T);
	Position.Z += FMath::Sin(T * PI) * FlightArc;
	SetActorLocation(Position);
	const FVector Heading = (Position - Previous).GetSafeNormal2D();
	if (!Heading.IsNearlyZero())
	{
		SetActorRotation(FRotator(0.f, Heading.Rotation().Yaw, 0.f));
	}

	if (Now >= TakeOffEndsAt && T < 0.8f)
	{
		// Flap while climbing, glide on the way down.
		Play(T < 0.5f || !GlideAnim ? FlyAnim.Get() : GlideAnim.Get(), true);
	}
	if (bLandAtEnd && !bPlayedLand && T >= 0.85f && LandAnim)
	{
		bPlayedLand = true;
		Play(LandAnim, false);
	}
	if (T >= 1.f)
	{
		if (bLandAtEnd)
		{
			Land(Now);
		}
		else
		{
			Destroy();
		}
	}
}

void ADAAmbientBird::TickGrounded(double Now)
{
	const FDAAmbientBirdRules& Rules = GetDefault<UDAWildlifeSettings>()->Birds;
	if (bStrolling)
	{
		const FVector Location = GetActorLocation();
		const FVector ToTarget = StrollTarget - Location;
		const float Step = Rules.WalkSpeed * GetActorTickInterval();
		if (ToTarget.Size2D() <= Step)
		{
			SetActorLocation(StrollTarget);
			bStrolling = false;
		}
		else
		{
			SetActorLocation(Location + ToTarget.GetSafeNormal() * Step);
		}
		return;
	}
	if (Now < NextChoiceAt)
	{
		return;
	}
	using namespace DAAmbientBirdPrivate;
	// Mostly idle (look around, peck, preen); now and then a short strut over flat ground.
	if (WalkAnim && Unit(Roll) < 0.3f)
	{
		const float Angle = Unit(Roll) * 2.f * PI;
		const float Distance = Rules.StrollDistance * (0.4f + 0.6f * Unit(Roll));
		StrollTarget = GetActorLocation() + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * Distance;
		SetActorRotation(FRotator(0.f, FMath::RadiansToDegrees(Angle), 0.f));
		bStrolling = true;
		Play(WalkAnim, true);
		NextChoiceAt = Now + Distance / FMath::Max(1.f, Rules.WalkSpeed);
		return;
	}
	if (IdleAnims.Num() > 0)
	{
		UAnimSequenceBase* Clip = IdleAnims[Next(Roll) % static_cast<uint32>(IdleAnims.Num())];
		CurrentClip = nullptr; // Replay even if it is the same clip.
		Play(Clip, true, false);
		NextChoiceAt = Now + Clip->GetPlayLength();
	}
	else
	{
		NextChoiceAt = Now + 2.0;
	}
}

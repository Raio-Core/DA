// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Animation/DALookAt.h"

FDALookAtLimits::FDALookAtLimits()
{
	// UE5 mannequin.
	HeadBones.Emplace(TEXT("neck_01"), 0.25f);
	HeadBones.Emplace(TEXT("neck_02"), 0.25f);
	HeadBones.Emplace(TEXT("head"), 0.5f);
	// Character Creator rigs.
	HeadBones.Emplace(TEXT("CC_Base_NeckTwist01"), 0.4f);
	HeadBones.Emplace(TEXT("CC_Base_Head"), 0.6f);

	EyeBones.Add(TEXT("CC_Base_L_Eye"));
	EyeBones.Add(TEXT("CC_Base_R_Eye"));
	EyeBones.Add(TEXT("FACIAL_L_Eye"));
	EyeBones.Add(TEXT("FACIAL_R_Eye"));
}

FDALookAngles FDALookAtMath::AnglesTo(const FVector& Eye, float FacingYawDegrees, const FVector& Target)
{
	const double DX = Target.X - Eye.X;
	const double DY = Target.Y - Eye.Y;
	const double DZ = Target.Z - Eye.Z;
	const double Flat = FMath::Sqrt(DX * DX + DY * DY);
	if (Flat <= 1.e-3 && FMath::Abs(DZ) <= 1.e-3)
	{
		return FDALookAngles();
	}
	const double WorldYaw = FMath::RadiansToDegrees(FMath::Atan2(DY, DX));
	const float Yaw = static_cast<float>(FMath::UnwindDegrees(WorldYaw - static_cast<double>(FacingYawDegrees)));
	const float Pitch = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(DZ, Flat)));
	return FDALookAngles(Yaw, Pitch);
}

bool FDALookAtMath::CanReach(const FDALookAngles& Desired, const FDALookAtLimits& Limits, float YawScale)
{
	const float Scale = FMath::Clamp(YawScale, 0.f, 1.f);
	const float MaxYaw = Limits.MaxHeadYaw * Scale + Limits.MaxEyeYaw + Limits.ReleaseMargin;
	const float MaxPitch = Limits.MaxHeadPitch + Limits.MaxEyePitch + Limits.ReleaseMargin;
	return FMath::Abs(Desired.Yaw) <= MaxYaw && FMath::Abs(Desired.Pitch) <= MaxPitch;
}

void FDALookAtMath::Split(const FDALookAngles& Desired, const FDALookAtLimits& Limits, float YawScale, FDALookAngles& OutHead, FDALookAngles& OutEyes)
{
	const float HeadYaw = Limits.MaxHeadYaw * FMath::Clamp(YawScale, 0.f, 1.f);
	OutHead.Yaw = FMath::Clamp(Desired.Yaw, -HeadYaw, HeadYaw);
	OutHead.Pitch = FMath::Clamp(Desired.Pitch, -Limits.MaxHeadPitch, Limits.MaxHeadPitch);
	OutEyes.Yaw = FMath::Clamp(Desired.Yaw - OutHead.Yaw, -Limits.MaxEyeYaw, Limits.MaxEyeYaw);
	OutEyes.Pitch = FMath::Clamp(Desired.Pitch - OutHead.Pitch, -Limits.MaxEyePitch, Limits.MaxEyePitch);
}

FDALookAngles FDALookAtMath::StepToward(const FDALookAngles& Current, const FDALookAngles& Target, float Smoothing, float MaxDegreesPerSecond, float DeltaSeconds)
{
	if (DeltaSeconds <= 0.f)
	{
		return Current;
	}
	const float Alpha = FMath::Clamp(DeltaSeconds * FMath::Max(0.f, Smoothing), 0.f, 1.f);
	const float MaxStep = FMath::Max(0.f, MaxDegreesPerSecond) * DeltaSeconds;
	auto Axis = [Alpha, MaxStep](float From, float To)
	{
		const float Gap = To - From;
		// Close enough: land on the target so a held look does not drift forever by tiny amounts.
		if (FMath::Abs(Gap) <= 0.05f)
		{
			return To;
		}
		return From + FMath::Clamp(Gap * Alpha, -MaxStep, MaxStep);
	};
	return FDALookAngles(Axis(Current.Yaw, Target.Yaw), Axis(Current.Pitch, Target.Pitch));
}

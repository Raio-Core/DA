// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DABodySounds.h"

namespace DABodySoundsPrivate
{
	template <typename TEnum>
	FString Name(TEnum Value)
	{
		return StaticEnum<TEnum>()->GetNameStringByValue(static_cast<int64>(Value));
	}
}

const FDASoundSlot& FDAFootstepSounds::Get(EDAStepKind Kind) const
{
	switch (Kind)
	{
	case EDAStepKind::Jog: return Jog;
	case EDAStepKind::Run: return Run;
	case EDAStepKind::Jump: return Jump;
	case EDAStepKind::Land: return Land;
	default: return Walk;
	}
}

const FDASoundSlot& FDAVoiceSounds::Get(EDAVoiceLine Line) const
{
	switch (Line)
	{
	case EDAVoiceLine::Hurt: return Hurt;
	case EDAVoiceLine::Death: return Death;
	case EDAVoiceLine::Breath: return Breath;
	default: return Dodge;
	}
}

EDASwingWeight FDABodySoundRules::SwingWeight(EDAWeaponKind Kind, bool bHeavy, const TMap<EDAWeaponKind, EDASwingWeight>& Weights, bool bHeavyStepsUp)
{
	EDASwingWeight Weight = EDASwingWeight::Medium;
	if (const EDASwingWeight* Chosen = Weights.Find(Kind))
	{
		Weight = *Chosen;
	}
	else
	{
		switch (Kind)
		{
		case EDAWeaponKind::Unarmed:
		case EDAWeaponKind::Dagger: Weight = EDASwingWeight::Light; break;
		case EDAWeaponKind::Axe: Weight = EDASwingWeight::Heavy; break;
		case EDAWeaponKind::Bow: Weight = EDASwingWeight::Shot; break;
		default: break;
		}
	}
	if (bHeavy && bHeavyStepsUp)
	{
		if (Weight == EDASwingWeight::Light) { return EDASwingWeight::Medium; }
		if (Weight == EDASwingWeight::Medium) { return EDASwingWeight::Heavy; }
	}
	return Weight;
}

EDAStepKind FDABodySoundRules::Gait(float Speed, float JogSpeed, float RunSpeed)
{
	return Speed >= RunSpeed ? EDAStepKind::Run : (Speed >= JogSpeed ? EDAStepKind::Jog : EDAStepKind::Walk);
}

TOptional<EDAFootSurface> FDABodySoundRules::SurfaceFromNames(TConstArrayView<FString> Names, TConstArrayView<FDASurfaceNameRule> Rules)
{
	for (const FDASurfaceNameRule& Rule : Rules)
	{
		if (Rule.NameContains.IsEmpty())
		{
			continue;
		}
		for (const FString& Name : Names)
		{
			if (Name.Contains(Rule.NameContains, ESearchCase::IgnoreCase))
			{
				return Rule.Surface;
			}
		}
	}
	return {};
}

EDAFootSurface FDABodySoundRules::InWeather(EDAFootSurface Surface, float Rain, float Snow, float MudFromRain, float SnowFromSnow)
{
	if (Snow > 0.f && Snow >= SnowFromSnow)
	{
		return EDAFootSurface::Snow;
	}
	const bool bSoft = Surface == EDAFootSurface::Grass || Surface == EDAFootSurface::Dirt || Surface == EDAFootSurface::Leaves;
	return bSoft && Rain > 0.f && Rain >= MudFromRain ? EDAFootSurface::Mud : Surface;
}

EDAFootSurface FDABodySoundRules::StandIn(EDAFootSurface Surface)
{
	switch (Surface)
	{
	case EDAFootSurface::Grass: return EDAFootSurface::Leaves;
	case EDAFootSurface::Leaves:
	case EDAFootSurface::Mud:
	case EDAFootSurface::Sand:
	case EDAFootSurface::Gravel: return EDAFootSurface::Dirt;
	case EDAFootSurface::Snow: return EDAFootSurface::Sand;
	case EDAFootSurface::Metal: return EDAFootSurface::Stone;
	default: return Surface;
	}
}

EDAImpactMaterial FDABodySoundRules::ImpactOn(EDAFootSurface Surface)
{
	switch (Surface)
	{
	case EDAFootSurface::Stone:
	case EDAFootSurface::Gravel: return EDAImpactMaterial::Stone;
	case EDAFootSurface::Wood: return EDAImpactMaterial::Wood;
	case EDAFootSurface::Metal: return EDAImpactMaterial::Metal;
	default: return EDAImpactMaterial::Earth;
	}
}

TArray<FName> FDABodySoundRules::VoiceOrder(TConstArrayView<FName> Voices, uint32 Seed)
{
	TArray<FName> Order;
	for (int32 Index = 0; Index < Voices.Num(); ++Index)
	{
		Order.Add(Voices[static_cast<int32>((Seed + static_cast<uint32>(Index)) % static_cast<uint32>(Voices.Num()))]);
	}
	return Order;
}

FName FDABodySoundRules::SwingId(EDASwingWeight Weight)
{
	return FName(*(TEXT("Swing.") + DABodySoundsPrivate::Name(Weight)));
}

FName FDABodySoundRules::ImpactId(EDAImpactMaterial Material)
{
	return FName(*(TEXT("Impact.") + DABodySoundsPrivate::Name(Material)));
}

FName FDABodySoundRules::ParryId()
{
	return FName(TEXT("Impact.Parry"));
}

FName FDABodySoundRules::StepId(EDAFootSurface Surface, EDAStepKind Kind)
{
	return FName(*FString::Printf(TEXT("Step.%s.%s"), *DABodySoundsPrivate::Name(Surface), *DABodySoundsPrivate::Name(Kind)));
}

FName FDABodySoundRules::ArmourId(EDAArmourClass Armour)
{
	return FName(*(TEXT("Armour.") + DABodySoundsPrivate::Name(Armour)));
}

FName FDABodySoundRules::VoiceId(FName Voice, EDAVoiceLine Line)
{
	return FName(*FString::Printf(TEXT("Voice.%s.%s"), *Voice.ToString(), *DABodySoundsPrivate::Name(Line)));
}

bool FDABreath::Update(float StaminaFraction, float Threshold, float Recovered)
{
	bWinded = StaminaFraction < Threshold || (bWinded && StaminaFraction < FMath::Max(Threshold, Recovered));
	return bWinded;
}

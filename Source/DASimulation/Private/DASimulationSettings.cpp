// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DASimulationSettings.h"
#include "Animation/AnimInstance.h"
#include "Engine/SkeletalMesh.h"

UDASimulationSettings::UDASimulationSettings()
{
	SectionName = TEXT("DarkAge Simulation");

	// The template mannequins, so bodies show up before any character pack is chosen.
	const TSoftClassPtr<UAnimInstance> Unarmed(FSoftObjectPath(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed.ABP_Unarmed_C")));
	FDANpcBodyLook Manny;
	Manny.Mesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple")));
	Manny.AnimClass = Unarmed;
	Manny.Sex = EDANpcLookSex::Male;
	FDANpcBodyLook Quinn;
	Quinn.Mesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple.SKM_Quinn_Simple")));
	Quinn.AnimClass = Unarmed;
	Quinn.Sex = EDANpcLookSex::Female;
	DefaultBodyLooks = { Manny, Quinn };
}

const FDANpcBodyLook* UDASimulationSettings::PickDefaultBodyLook(int64 NpcIdValue) const
{
	int64 TotalWeight = 0;
	for (const FDANpcBodyLook& Look : DefaultBodyLooks)
	{
		TotalWeight += FMath::Max(0, Look.Weight);
	}
	if (TotalWeight <= 0)
	{
		return nullptr;
	}
	// Scramble the ID so neighbours (consecutive IDs) don't alternate in a pattern.
	uint64 Z = static_cast<uint64>(NpcIdValue) + 0x9E3779B97F4A7C15ull;
	Z = (Z ^ (Z >> 30)) * 0xBF58476D1CE4E5B9ull;
	Z = (Z ^ (Z >> 27)) * 0x94D049BB133111EBull;
	Z ^= Z >> 31;
	int64 Roll = static_cast<int64>(Z % static_cast<uint64>(TotalWeight));
	for (const FDANpcBodyLook& Look : DefaultBodyLooks)
	{
		Roll -= FMath::Max(0, Look.Weight);
		if (Roll < 0)
		{
			return &Look;
		}
	}
	return nullptr;
}

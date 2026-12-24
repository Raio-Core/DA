// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Territory/DAKeepTypes.h"
#include "Guilds/DAGuildSettings.h"

FDAKeepRules::FDAKeepRules()
{
	const auto Tier = [this](const FText& Name, int32 MinPieces, int32 Health)
	{
		FDAKeepTier& Entry = Tiers.AddDefaulted_GetRef();
		Entry.DisplayName = Name;
		Entry.MinPieces = MinPieces;
		Entry.Health = Health;
	};
	Tier(NSLOCTEXT("DAKeep", "Holdfast", "Holdfast"), 40, 60000);
	Tier(NSLOCTEXT("DAKeep", "Keep", "Keep"), 200, 150000);
	Tier(NSLOCTEXT("DAKeep", "GreatKeep", "Great keep"), 600, 300000);

	RepairMaterials.Emplace(FName(TEXT("Item_Stone")), 1);
	RepairMaterials.Emplace(FName(TEXT("Item_Plank")), 1);
}

const FDAKeepRules& FDAKeepRules::Get()
{
	return GetDefault<UDAGuildSettings>()->Keeps;
}

const FDAKeepTier* FDAKeepRules::FindTier(int32 NumPieces) const
{
	const FDAKeepTier* Best = nullptr;
	for (const FDAKeepTier& Tier : Tiers)
	{
		if (NumPieces >= FMath::Max(1, Tier.MinPieces) && (!Best || Tier.MinPieces > Best->MinPieces))
		{
			Best = &Tier;
		}
	}
	return Best;
}

float FDAKeepRules::GetMaxHealth(int32 NumPieces) const
{
	const FDAKeepTier* Tier = FindTier(NumPieces);
	if (!Tier)
	{
		for (const FDAKeepTier& Other : Tiers)
		{
			Tier = !Tier || Other.MinPieces < Tier->MinPieces ? &Other : Tier;
		}
	}
	return Tier ? static_cast<float>(FMath::Max(1, Tier->Health)) : 1.f;
}

float FDAKeepRules::GetDamage(float WeaponDamage, const TOptional<EDADamageType>& Type, bool bHeavy) const
{
	if (!FMath::IsFinite(WeaponDamage) || WeaponDamage <= 0.f)
	{
		return 0.f;
	}
	float Share = SlashMultiplier;
	switch (Type.Get(EDADamageType::Slash))
	{
	case EDADamageType::Pierce: Share = PierceMultiplier; break;
	case EDADamageType::Blunt: Share = BluntMultiplier; break;
	case EDADamageType::Arcane: Share = ArcaneMultiplier; break;
	default: break;
	}
	return FMath::Max(0.f, WeaponDamage * Share * (bHeavy ? HeavyMultiplier : 1.f));
}

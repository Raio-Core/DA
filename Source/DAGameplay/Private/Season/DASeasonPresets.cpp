// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Season/DASeasonPresets.h"

#define LOCTEXT_NAMESPACE "DASeason"

namespace DASeasonPresetsPrivate
{
	bool IsUsable(float Value)
	{
		return Value >= 0.f && FMath::IsFinite(Value);
	}

	void Name(FDASeasonRuleSet& Rule, EDASeasonRulePreset Preset, const FText& DisplayName, const FText& Description)
	{
		Rule.Infamy.SeasonId = FName(*(FString(TEXT("Preset_")) + FDASeasonPresets::GetName(Preset)));
		Rule.Infamy.DisplayName = DisplayName;
		Rule.Infamy.Description = Description;
	}
}

// ---- FDASeasonRuleSet ----

FDASeasonRuleSet FDASeasonRuleSet::FromAsset(const UDAPvPSeasonRule* Rule)
{
	FDASeasonRuleSet Result;
	if (Rule)
	{
		Result.Infamy = Rule->Modifiers;
		Result.Loot = Rule->Loot;
		Result.Damage = Rule->Damage;
	}
	return Result;
}

bool FDASeasonRuleSet::Validate(FString& OutError) const
{
	using DASeasonPresetsPrivate::IsUsable;
	const FDAPvPSeasonModifiers& I = Infamy;
	for (const float Value : { I.InfamyGainMultiplier, I.SafeZoneGapMultiplier, I.PartialZoneGapMultiplier, I.FullZoneGapMultiplier,
		I.SafeZoneFlatBonus, I.PartialZoneFlatBonus, I.FullZoneFlatBonus, I.DecayMultiplier, I.BountyRewardMultiplier })
	{
		if (!IsUsable(Value))
		{
			OutError = TEXT("Infamy multipliers and bonuses must be 0 or more.");
			return false;
		}
	}
	return Loot.Validate(OutError) && Damage.Validate(OutError);
}

// ---- FDASeasonPresets ----

FDASeasonRuleSet FDASeasonPresets::Make(EDASeasonRulePreset Preset)
{
	using DASeasonPresetsPrivate::Name;
	FDASeasonRuleSet Rule;
	switch (Preset)
	{
	case EDASeasonRulePreset::BloodMoon:
		Name(Rule, Preset, LOCTEXT("BloodMoonName", "Blood Moon"),
			LOCTEXT("BloodMoonDesc", "Preying on the weak in the borderland is twice as infamous, and the guard pays more for outlaws."));
		Rule.Infamy.PartialZoneGapMultiplier = 2.f;
		Rule.Infamy.BountyRewardMultiplier = 1.5f;
		break;

	case EDASeasonRulePreset::Truce:
		Name(Rule, Preset, LOCTEXT("TruceName", "Truce"),
			LOCTEXT("TruceDesc", "Blows between players land softer outside the wilds and the borderland gives up less. Breaking the truce is remembered."));
		Rule.Damage.SafePvPDamageMultiplier = 0.5f;
		Rule.Damage.PartialPvPDamageMultiplier = 0.5f;
		Rule.Loot.PartialInventoryDropShareMultiplier = 0.5f;
		Rule.Loot.PartialEquipmentDropShareMultiplier = 0.5f;
		Rule.Infamy.InfamyGainMultiplier = 1.5f;
		break;

	case EDASeasonRulePreset::WardensWatch:
		Name(Rule, Preset, LOCTEXT("WardensWatchName", "Wardens' Watch"),
			LOCTEXT("WardensWatchDesc", "Wardens patrol the wilds this season: every player killed there is remembered."));
		Rule.Infamy.FullZoneFlatBonus = 15.f;
		break;

	case EDASeasonRulePreset::Plunder:
		Name(Rule, Preset, LOCTEXT("PlunderName", "Plunder"),
			LOCTEXT("PlunderDesc", "The borderland gives up more of what the fallen carry, and remains are open to all sooner."));
		Rule.Loot.PartialInventoryDropShareMultiplier = 1.5f;
		Rule.Loot.PartialEquipmentDropShareMultiplier = 2.f;
		Rule.Loot.ExclusiveLootSecondsMultiplier = 0.5f;
		break;

	case EDASeasonRulePreset::IronSkin:
		Name(Rule, Preset, LOCTEXT("IronSkinName", "Iron Skin"),
			LOCTEXT("IronSkinDesc", "Players take a quarter less damage from each other everywhere, and remains linger longer."));
		Rule.Damage.SafePvPDamageMultiplier = 0.75f;
		Rule.Damage.PartialPvPDamageMultiplier = 0.75f;
		Rule.Damage.FullPvPDamageMultiplier = 0.75f;
		Rule.Loot.ContainerLifetimeMultiplier = 1.5f;
		break;

	case EDASeasonRulePreset::HuntingSeason:
		Name(Rule, Preset, LOCTEXT("HuntingSeasonName", "Hunting Season"),
			LOCTEXT("HuntingSeasonDesc", "Bounties posted by the guard pay double, and infamy fades at half speed."));
		Rule.Infamy.BountyRewardMultiplier = 2.f;
		Rule.Infamy.DecayMultiplier = 0.5f;
		break;

	case EDASeasonRulePreset::Neutral:
	default:
		Name(Rule, EDASeasonRulePreset::Neutral, LOCTEXT("NeutralName", "No season rule"), FText());
		break;
	}
	return Rule;
}

FString FDASeasonPresets::GetName(EDASeasonRulePreset Preset)
{
	switch (Preset)
	{
	case EDASeasonRulePreset::BloodMoon:     return TEXT("BloodMoon");
	case EDASeasonRulePreset::Truce:         return TEXT("Truce");
	case EDASeasonRulePreset::WardensWatch:  return TEXT("WardensWatch");
	case EDASeasonRulePreset::Plunder:       return TEXT("Plunder");
	case EDASeasonRulePreset::IronSkin:      return TEXT("IronSkin");
	case EDASeasonRulePreset::HuntingSeason: return TEXT("HuntingSeason");
	case EDASeasonRulePreset::Neutral:
	default:                                 return TEXT("Neutral");
	}
}

bool FDASeasonPresets::FindByName(const FString& Name, EDASeasonRulePreset& OutPreset)
{
	const FString Prefix = TEXT("Preset_");
	const FString Bare = Name.StartsWith(Prefix, ESearchCase::IgnoreCase) ? Name.RightChop(Prefix.Len()) : Name;
	for (const EDASeasonRulePreset Preset : All())
	{
		if (Bare.Equals(GetName(Preset), ESearchCase::IgnoreCase))
		{
			OutPreset = Preset;
			return true;
		}
	}
	return false;
}

TArray<EDASeasonRulePreset> FDASeasonPresets::All()
{
	return {
		EDASeasonRulePreset::Neutral,
		EDASeasonRulePreset::BloodMoon,
		EDASeasonRulePreset::Truce,
		EDASeasonRulePreset::WardensWatch,
		EDASeasonRulePreset::Plunder,
		EDASeasonRulePreset::IronSkin,
		EDASeasonRulePreset::HuntingSeason,
	};
}

#undef LOCTEXT_NAMESPACE

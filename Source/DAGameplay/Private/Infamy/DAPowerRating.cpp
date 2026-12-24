// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Infamy/DAPowerRating.h"
#include "DAPlayerState.h"
#include "Items/DAEquipment.h"
#include "Items/DAEquipmentComponent.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Items/DAItemTypes.h"
#include "Items/DAItemDefinition.h"
#include "Skills/DASkillCatalogSubsystem.h"
#include "Skills/DASkillComponent.h"
#include "Skills/DASkillLogic.h"
#include "Skills/DASkillSettings.h"

namespace DAPowerRatingPrivate
{
	float FiniteNonNegative(float Value)
	{
		return FMath::IsFinite(Value) ? FMath::Max(0.f, Value) : 0.f;
	}

	/** The player's gear score from their equipment component, or 0 when anything is missing. */
	float PlayerGearScore(const ADAPlayerState& Player)
	{
		const FDAItemCatalog* ItemCatalog = UDAItemCatalogSubsystem::Get(&Player);
		const UDAEquipmentComponent* EquipmentComp = Player.GetEquipmentComponent();
		return (ItemCatalog && EquipmentComp) ? FDAPowerRating::GearScore(*ItemCatalog, EquipmentComp->GetLayout(), EquipmentComp->GetEquipment()) : 0.f;
	}

	/** The game's skill catalog and the player's skills, or nulls. */
	void FindPlayerSkills(const ADAPlayerState& Player, const FDASkillSet*& OutSkills, const FDASkillCatalog*& OutCatalog)
	{
		const UDASkillComponent* SkillComp = Player.GetSkillComponent();
		const UDASkillCatalogSubsystem* CatalogSubsystem = UDASkillCatalogSubsystem::Get(&Player);
		OutSkills = SkillComp ? &SkillComp->GetSkillSet() : nullptr;
		OutCatalog = CatalogSubsystem ? &CatalogSubsystem->GetCatalog() : nullptr;
	}
}

bool FDAPowerRatingRules::Validate(FString& OutError) const
{
	if (!FMath::IsFinite(GearWeight) || GearWeight < 0.f)
	{
		OutError = TEXT("PowerRating.GearWeight must be 0 or more.");
		return false;
	}
	if (!FMath::IsFinite(SkillPowerAtMax) || SkillPowerAtMax < 0.f)
	{
		OutError = TEXT("PowerRating.SkillPowerAtMax must be 0 or more.");
		return false;
	}
	if (!FMath::IsFinite(SkillCurveExponent) || SkillCurveExponent < 0.1f || SkillCurveExponent > 1.f)
	{
		OutError = TEXT("PowerRating.SkillCurveExponent must be between 0.1 and 1 (below 1 = diminishing returns).");
		return false;
	}
	if (!FMath::IsFinite(SecondarySkillShare) || SecondarySkillShare < 0.f || SecondarySkillShare > 1.f)
	{
		OutError = TEXT("PowerRating.SecondarySkillShare must be between 0 and 1.");
		return false;
	}
	if (GearWeight <= 0.f && (!bIncludeCombatSkill || SkillPowerAtMax <= 0.f))
	{
		OutError = TEXT("PowerRating rates everyone 0: give gear or combat skill some weight.");
		return false;
	}
	return true;
}

float FDAPowerRating::GearScore(const FDAItemCatalog& Catalog, const FDAEquipmentLayout& Layout, const FDAEquipment& Equipment)
{
	if (!Equipment.MatchesLayout(Layout))
	{
		return 0.f;
	}
	TArray<bool> Active;
	Equipment.GetStatActiveSlots(Catalog, Layout, Active);

	float Score = 0.f;
	for (int32 SlotIndex = 0; SlotIndex < Active.Num(); ++SlotIndex)
	{
		if (!Active[SlotIndex])
		{
			continue;
		}
		if (const UDAItemDefinition* Def = Catalog.FindItemDefinition(Equipment.GetItem(SlotIndex)))
		{
			Score += FMath::Max(0.f, Def->EquippedEffectLevel);
		}
	}
	return Score;
}

float FDAPowerRating::CombatSkillFraction(const FDASkillSet& Skills, const FDASkillCatalog& Catalog, const FDASkillRules& SkillRules, float SecondaryShare)
{
	float Best = 0.f;
	float Sum = 0.f;
	for (const FDASkillProgress& Progress : Skills.Skills)
	{
		const FDASkillSpec* Spec = Catalog.Find(Progress.SkillId);
		if (!Spec || Spec->Category != EDASkillCategory::Combat || Spec->MasteryLevel <= 1)
		{
			continue;
		}
		const float Fraction = FDASkillLogic::EffectFraction(*Spec, SkillRules, Progress.Level);
		Best = FMath::Max(Best, Fraction);
		Sum += Fraction;
	}
	const float Share = FMath::IsFinite(SecondaryShare) ? FMath::Clamp(SecondaryShare, 0.f, 1.f) : 0.f;
	// Other weapons can round a fighter out to a master, but only the best skill itself goes past that.
	return FMath::Clamp(Best + (Sum - Best) * Share, 0.f, FMath::Max(1.f, Best));
}

int32 FDAPowerRating::BestCombatLevel(const FDASkillSet& Skills, const FDASkillCatalog& Catalog)
{
	int32 Best = 1;
	for (const FDASkillProgress& Progress : Skills.Skills)
	{
		const FDASkillSpec* Spec = Catalog.Find(Progress.SkillId);
		if (Spec && Spec->Category == EDASkillCategory::Combat)
		{
			Best = FMath::Max(Best, Progress.Level);
		}
	}
	return Best;
}

float FDAPowerRating::SkillScore(float CombatFraction, const FDAPowerRatingRules& Rules)
{
	if (!Rules.bIncludeCombatSkill)
	{
		return 0.f;
	}
	const float Fraction = FMath::IsFinite(CombatFraction) ? FMath::Max(0.f, CombatFraction) : 0.f;
	const float Exponent = FMath::IsFinite(Rules.SkillCurveExponent) ? FMath::Clamp(Rules.SkillCurveExponent, 0.1f, 1.f) : 0.5f;
	return DAPowerRatingPrivate::FiniteNonNegative(Rules.SkillPowerAtMax) * FMath::Pow(Fraction, Exponent);
}

float FDAPowerRating::Combine(float InGearScore, float InSkillScore, const FDAPowerRatingRules& Rules)
{
	using namespace DAPowerRatingPrivate;
	return FiniteNonNegative(FiniteNonNegative(InGearScore) * FiniteNonNegative(Rules.GearWeight) + FiniteNonNegative(InSkillScore));
}

float FDAPowerRating::Rate(float InGearScore, const FDASkillSet* Skills, const FDASkillCatalog* SkillCatalog, const FDASkillRules& SkillRules,
	const FDAPowerRatingRules& Rules)
{
	float Skill = 0.f;
	if (Rules.bIncludeCombatSkill && Skills && SkillCatalog)
	{
		Skill = SkillScore(CombatSkillFraction(*Skills, *SkillCatalog, SkillRules, Rules.SecondarySkillShare), Rules);
	}
	return Combine(InGearScore, Skill, Rules);
}

float FDAPowerRating::RatePlayer(const ADAPlayerState& Player, const FDAPowerRatingRules& Rules)
{
	const FDASkillSet* Skills = nullptr;
	const FDASkillCatalog* SkillCatalog = nullptr;
	DAPowerRatingPrivate::FindPlayerSkills(Player, Skills, SkillCatalog);
	return Rate(DAPowerRatingPrivate::PlayerGearScore(Player), Skills, SkillCatalog, UDASkillSettings::Get().Rules, Rules);
}

float FDAPowerRating::PlayerChallenge(int32 TargetBestCombatLevel, float TargetGearScore, float ChallengePerGearPoint)
{
	using namespace DAPowerRatingPrivate;
	return FiniteNonNegative(static_cast<float>(FMath::Max(1, TargetBestCombatLevel))
		+ FiniteNonNegative(TargetGearScore) * FiniteNonNegative(ChallengePerGearPoint));
}

float FDAPowerRating::PlayerTargetChallenge(const ADAPlayerState& Target, float ChallengePerGearPoint)
{
	const FDASkillSet* Skills = nullptr;
	const FDASkillCatalog* SkillCatalog = nullptr;
	DAPowerRatingPrivate::FindPlayerSkills(Target, Skills, SkillCatalog);
	if (!Skills || !SkillCatalog)
	{
		return -1.f;
	}
	return PlayerChallenge(BestCombatLevel(*Skills, *SkillCatalog), DAPowerRatingPrivate::PlayerGearScore(Target), ChallengePerGearPoint);
}

// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAPowerRating.generated.h"

class ADAPlayerState;
class FDAItemCatalog;
class FDASkillCatalog;
struct FDAEquipment;
struct FDAEquipmentLayout;
struct FDASkillRules;
struct FDASkillSet;

/**
 * How gear and combat skill combine into one power rating. Lives on the infamy rules (FDAInfamyRules::PowerRating),
 * so it is tuned in the same rules asset. Every number is a proposal, not settled.
 */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAPowerRatingRules
{
	GENERATED_BODY()

	/** Counts combat skill as well as gear. Off goes back to the gear-only rating. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Power")
	bool bIncludeCombatSkill = true;

	/** Each point of gear score counts this much power. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Power", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float GearWeight = 1.f;

	/**
	 * Power a combat master (best combat skill at its mastery level) adds on top of gear, on the gear-score scale.
	 * Levels above mastery add a little more, in step with the damage they add. The default layout has ten regular slots, so 15 is a master worth about one and a half full kits of level 1 gear.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Power", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float SkillPowerAtMax = 15.f;

	/**
	 * Diminishing returns: skill power = SkillPowerAtMax x (skill fraction ^ this). Below 1 the early levels count
	 * most, so two veterans stay close (level 90 vs 60 is about 1.2x) while a veteran and a newcomer are far apart.
	 * 1 = straight line.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Power", meta = (ClampMin = "0.1", ClampMax = "1.0", UIMin = "0.1", UIMax = "1.0"))
	float SkillCurveExponent = 0.5f;

	/**
	 * The best combat skill counts in full; each other combat skill adds this share of its own progress (so a
	 * fighter trained in sword and axe rates a little higher than a sword-only one). Breadth alone never passes a master.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Power", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
	float SecondarySkillShare = 0.1f;

	/** False with a reason when a number can't work (negative, not finite, exponent out of range). */
	bool Validate(FString& OutError) const;
};

/**
 * How strong a player is, for the power gap on death events (infamy) and for how much hitting them teaches (skills).
 * Gear score plus combat skill with diminishing returns, so a veteran in cheap gear still rates as a veteran.
 * Swap the death-event rating with UDAZoneRiskSubsystem::SetPowerRatingProvider.
 */
struct DAGAMEPLAY_API FDAPowerRating
{
	/**
	 * Sum of EquippedEffectLevel over the gear that grants stats (so Tether gear counts only while it stands in for an
	 * empty regular slot, the same rule the gear stats use). 0 with no gear.
	 */
	static float GearScore(const FDAItemCatalog& Catalog, const FDAEquipmentLayout& Layout, const FDAEquipment& Equipment);

	/**
	 * Combat skill progress, 0 (every combat skill at level 1) to 1 (a master), and a little over 1 above the mastery
	 * level: the same FDASkillLogic::EffectFraction that scales damage, so the rating follows real strength however high
	 * the level is. The best combat skill counts in full and each other one adds SecondaryShare of its own progress,
	 * but only up to 1. Skills the catalog doesn't know, or that aren't combat skills, are ignored.
	 */
	static float CombatSkillFraction(const FDASkillSet& Skills, const FDASkillCatalog& Catalog, const FDASkillRules& SkillRules, float SecondaryShare);

	/** The highest combat skill level in Skills (1 when there is none). Uncapped. */
	static int32 BestCombatLevel(const FDASkillSet& Skills, const FDASkillCatalog& Catalog);

	/** SkillPowerAtMax x Fraction ^ SkillCurveExponent; 0 when combat skill is turned off. */
	static float SkillScore(float CombatFraction, const FDAPowerRatingRules& Rules);

	/** GearScore x GearWeight + SkillScore. Never negative or non-finite. */
	static float Combine(float InGearScore, float InSkillScore, const FDAPowerRatingRules& Rules);

	/** The full rating from plain data. Skills and SkillCatalog may be null (gear only). */
	static float Rate(float InGearScore, const FDASkillSet* Skills, const FDASkillCatalog* SkillCatalog, const FDASkillRules& SkillRules,
		const FDAPowerRatingRules& Rules);

	/** Server: rates a player from their own equipment and skill components and the game's catalogs. */
	static float RatePlayer(const ADAPlayerState& Player, const FDAPowerRatingRules& Rules);

	/**
	 * How hard a player target is to train a weapon skill on, on the same scale as skill levels: their best combat
	 * level plus their gear score x ChallengePerGearPoint. A fair fight between two veterans keeps teaching at any
	 * level; a veteran hitting a newcomer learns nothing (the usual trivial-gap rule).
	 */
	static float PlayerChallenge(int32 TargetBestCombatLevel, float TargetGearScore, float ChallengePerGearPoint);

	/** Server: PlayerChallenge for a player, read from their components. Below 0 when they have no skills to read. */
	static float PlayerTargetChallenge(const ADAPlayerState& Target, float ChallengePerGearPoint);
};

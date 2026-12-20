// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Infamy/DAInfamyTypes.h"
#include "Season/DASeasonRules.h"
#include "DASeasonPresets.generated.h"

/** The whole active PvP rule as plain data: what UDAPvPSeasonRule holds, without the asset. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDASeasonRuleSet
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Season")
	FDAPvPSeasonModifiers Infamy;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Season")
	FDASeasonLootModifiers Loot;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Season")
	FDASeasonDamageModifiers Damage;

	/** The rule's three parts. Null gives the neutral rule. */
	static FDASeasonRuleSet FromAsset(const UDAPvPSeasonRule* Rule);

	/** False with a reason when any number is negative, above a cap or not a number. */
	bool Validate(FString& OutError) const;
};

/**
 * Example season rules built in code, so a test server can try each one with DA.Season.Force before anyone makes
 * the assets. Numbers are placeholders until playtests; a real season should use a UDAPvPSeasonRule asset.
 */
UENUM(BlueprintType)
enum class EDASeasonRulePreset : uint8
{
	/** Nothing changes. */
	Neutral,
	/** Hunting the weak in the borderland is twice as infamous, and automatic bounties pay half again as much. */
	BloodMoon,
	/** Player damage is halved outside the wilds and the borderland drops half as much; breaking the truce is infamous. */
	Truce,
	/** Wardens patrol the wilds (which give no infamy by default): every player kill there adds 15 infamy. */
	WardensWatch,
	/** The borderland drops more (bags x1.5, worn gear x2) and the killer's exclusive loot window is halved. */
	Plunder,
	/** Players take a quarter less damage from each other everywhere, and remains last half again as long. */
	IronSkin,
	/** Automatic bounties pay double and infamy fades at half speed, so outlaws stay worth hunting. */
	HuntingSeason,
};

struct DAGAMEPLAY_API FDASeasonPresets
{
	/** The preset's rule. Its Infamy.SeasonId is "Preset_<Name>". */
	static FDASeasonRuleSet Make(EDASeasonRulePreset Preset);

	/** The preset's name as typed in the console ("BloodMoon"). */
	static FString GetName(EDASeasonRulePreset Preset);

	/** Finds a preset by name, ignoring case, with or without the "Preset_" prefix. */
	static bool FindByName(const FString& Name, EDASeasonRulePreset& OutPreset);

	/** Every preset, in declaration order. */
	static TArray<EDASeasonRulePreset> All();
};

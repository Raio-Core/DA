// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Permadeath/DADeathWard.h"
#include "Permadeath/DAPermadeathTypes.h"
#include "DAPermadeathSettings.generated.h"

/** What one craft quality tier gives a new ward. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAWardQualityRow
{
	GENERATED_BODY()

	FDAWardQualityRow() = default;
	FDAWardQualityRow(float InExtraChance, int32 InCharges) : ExtraChance(InExtraChance), Charges(InCharges) {}

	/** Added to the save chance. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ward", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ExtraChance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ward", meta = (ClampMin = "1", ClampMax = "5"))
	int32 Charges = 1;
};

/** How one tradition makes its wards. Save chance = BaseChance + skill + catalysts + quality, held to the asset's limits. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAWardTraditionRules
{
	GENERATED_BODY()

	// ---- Save chance and charges ----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chance", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float BaseChance = 0.3f;

	/** Added in full at SkillForFullChance, nothing at RequiredSkillLevel, evenly in between. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chance", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MaxSkillChance = 0.25f;

	/** Added in full for the rarest catalysts, nothing for the commonest that will serve. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chance", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MaxCatalystChance = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quality")
	FDAWardQualityRow Crude;

	/** Shown to players as "Sound". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quality")
	FDAWardQualityRow Standard;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quality")
	FDAWardQualityRow Fine;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quality")
	FDAWardQualityRow Masterwork;

	/** What the quality d20 is up against, in place of the usual formula. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quality", meta = (ClampMin = "1", ClampMax = "40"))
	int32 QualityDifficulty = 22;

	// ---- The maker ----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Maker")
	FName SkillId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Maker", meta = (ClampMin = "0"))
	int32 RequiredSkillLevel = 100;

	/** Effective level, which flattens out above mastery and never reaches 120: 115 is level 250. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Maker", meta = (ClampMin = "1.0", ClampMax = "119.0"))
	float SkillForFullChance = 115.f;

	// ---- The helpers: named NPCs, one at each house ----

	/** Settlements where a named helper lives. Each has one workshop, which makes one ward at a time. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Helpers")
	TArray<FName> Houses;

	/** Real days a helper needs between two wards. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Helpers", meta = (ClampMin = "0.0", Units = "d"))
	float DaysBetweenWards = 7.f;

	/** Only on the world day of midsummer or midwinter, once for each helper. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Helpers")
	bool bOnlyOnSolstice = false;

	/** Real days until a dead helper's successor can work. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Helpers", meta = (ClampMin = "0.0", Units = "d"))
	float SuccessorDays = 28.f;

	/** Pence paid to the house for each ward. The coin leaves the game. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Helpers", meta = (ClampMin = "0"))
	int64 HouseFee = 24000;

	/** What wards of this tradition take from the wearer they save. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Price of a Save")
	FDAWardSideEffects SideEffects;
};

/**
 * Every number of permanent death and deathwards, as an asset. Make one with Miscellaneous > Data Asset anywhere under
 * Content/DarkAge (it is always cooked from there) and pick it in Project Settings > DarkAge Combat > Permadeath. Without one
 * the defaults here apply. Nothing reads these yet; all of them are proposals (Docs/TDD/20-Permadeath-And-Wards.md).
 */
UCLASS(BlueprintType, meta = (DisplayName = "DarkAge Permadeath Settings"))
class DAGAMEPLAY_API UDAPermadeathSettings : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UDAPermadeathSettings();

	/** The asset in use, or the defaults. Never null; don't keep it. Game thread only. */
	static const UDAPermadeathSettings* Get();

	/** Off = no character ever dies for good, whatever the rules below say. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Permadeath")
	bool bPermadeathEnabled = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Permadeath")
	EDAPermadeathRule HeartlandRule = EDAPermadeathRule::Never;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Permadeath")
	EDAPermadeathRule BorderlandRule = EDAPermadeathRule::LastLife;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Permadeath")
	EDAPermadeathRule WildsRule = EDAPermadeathRule::Always;

	/** No death is for good this long after the server stalled or the player's connection dropped. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Permadeath", meta = (ClampMin = "0.0", Units = "s"))
	float TroubleGraceSeconds = 120.f;

	// ---- Lives ----

	/** Lives a new character has, and the most anyone can have. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lives", meta = (ClampMin = "1", UIMax = "10"))
	int32 MaxLives = 3;

	/** Real days for one life to come back, online or not. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lives", meta = (ClampMin = "0.0", Units = "d"))
	float DaysPerLife = 7.f;

	// ---- Wards ----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wards")
	FDAWardTraditionRules AshenBell;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wards")
	FDAWardTraditionRules Rootwise;

	/** No ward is made with a lower chance than this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wards", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MinSaveChance = 0.3f;

	/** No ward is made with a higher chance than this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wards", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MaxSaveChance = 0.95f;

	/** Times the save chance when the wearer dies in the wilds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wards", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float WildsChanceMultiplier = 0.9f;

	/** Taken off the save chance of a ward that carries a dead wearer's debt. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wards", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DebtChancePenalty = 0.15f;

	/** Most wards made on one server in any seven real days, both traditions together. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wards", meta = (ClampMin = "0"))
	int32 MaxWardsPerWeek = 4;

	// ---- Price of a save ----

	/** Share of every attribute each scar costs. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Price of a Save", meta = (ClampMin = "0.0", ClampMax = "0.5"))
	float ScarStatLoss = 0.01f;

	/** Scars past this many are only for show. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Price of a Save", meta = (ClampMin = "0"))
	int32 MaxCostlyScars = 5;

	/** Share of the wearer's best skill that a rust bite takes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Price of a Save", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float RustBiteShare = 0.05f;

	/** Real days the Order's mark lasts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Price of a Save", meta = (ClampMin = "0.0", Units = "d"))
	float OrderMarkDays = 7.f;
};

// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Engine/DeveloperSettings.h"
#include "Infamy/DAInfamyTypes.h"
#include "Renown/DARenownTypes.h"
#include "DARenownSettings.generated.h"

class ADATownGuard;

/**
 * What deeds are worth and how each power's people react, as an asset. The one in use is named in Project Settings >
 * DarkAge Renown (DA_RenownSettings); without it the defaults in DARenownSettings.cpp apply. Read it through Get().
 * scripts/editor/build_renown_settings.py makes the asset, or Content Browser > Miscellaneous > Data Asset.
 */
UCLASS(BlueprintType)
class DALIVELIHOODS_API UDARenownSettings : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UDARenownSettings();

	/** Primary asset type registered in DefaultGame.ini, so the asset is always packaged. */
	static const FPrimaryAssetType SettingsAssetType;

	/** The asset in use, or the C++ defaults if it is missing. Never null; don't keep it. Game thread only. */
	static const UDARenownSettings* Get();

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

	/** Off = deeds change nothing, merchants and the watch ignore renown, and no titles are given. Battles and hunting still move standing. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Renown")
	bool bRenownEnabled = true;

	/** What each deed is worth. A deed left out is worth nothing. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Renown", meta = (ForceInlineRow))
	TMap<EDARenownDeed, FDARenownDeedRule> Deeds;

	/** How renown grows: battles, hunting and deeds alike. There is no most or least; gains shrink past the full-gain point. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Renown")
	FDAEndlessScoreCurve RenownCurve;

	/** The same for morality. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Renown")
	FDAEndlessScoreCurve MoralityCurve;

	/** Tell the player when a deed changes a power's opinion of them. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Renown")
	bool bNotifyPlayers = true;

	/** Real seconds between updates of what players see of their own renown, title and fine. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Renown", meta = (ClampMin = "0.5", Units = "s"))
	float RefreshSeconds = 2.f;

	// ---- Reactions ----

	/** Cutoffs and reactions for every power not listed below. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Reactions")
	FDARenownReaction DefaultReaction;

	/** Powers with their own cutoffs, by faction ID (Faction_EmberCrown = the Hearthcrown). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Reactions")
	TMap<FName, FDARenownReaction> FactionReactions;

	const FDARenownReaction& GetReaction(FName Faction) const;

	// ---- Titles ----

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Titles")
	TArray<FDARenownTitle> Titles;

	// ---- Witnesses ----

	/** Killing a townsperson costs renown only once enough people know who did it. Off = everyone always knows. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Witnesses")
	bool bKillingsNeedWitnesses = true;

	/** Townspeople who must believe it. 1 = a single witness is enough at once; 2 = a lone witness has to tell someone first. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Witnesses", meta = (ClampMin = "1", UIMax = "10"))
	int32 BelieversNeeded = 2;

	/** Weakest memory of the killing that still counts as believing it. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Witnesses", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MinRumourConfidence = 0.25f;

	/** Real seconds until a hidden killing is forgotten for good. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Witnesses", meta = (ClampMin = "1.0", Units = "s"))
	float HiddenCrimeSeconds = 7200.f;

	/** Real seconds between checks on whether word has got round. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Witnesses", meta = (ClampMin = "1.0", Units = "s"))
	float RumourCheckSeconds = 30.f;

	/** Most hidden killings kept on the server; the oldest go first. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Witnesses", meta = (ClampMin = "1"))
	int32 MaxHiddenCrimes = 2000;

	// ---- Guards ----

	/** Soldiers of a town draw their weapons on criminals they can see. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Guards")
	bool bTownGuardsEnabled = true;

	/** How far a guard recognises a criminal. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Guards", meta = (ClampMin = "100.0", Units = "cm"))
	float GuardSightCm = 2000.f;

	/** Guards must have a clear line to the criminal, so hiding works. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Guards")
	bool bGuardsNeedLineOfSight = true;

	/** Most guards out against criminals in one town, for each criminal there. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Guards", meta = (ClampMin = "1", UIMax = "12"))
	int32 MaxGuardsPerCriminal = 4;

	/** Real seconds between looks around. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Guards", meta = (ClampMin = "0.2", Units = "s"))
	float GuardCheckSeconds = 1.f;

	/** A guard goes back to their day after this long with no criminal within StandDownRangeCm. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Guards", meta = (ClampMin = "1.0", Units = "s"))
	float StandDownSeconds = 15.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Guards", meta = (ClampMin = "100.0", Units = "cm"))
	float StandDownRangeCm = 4000.f;

	/** Someone seen killing a townsperson, a guard or (as a crime) a player in a town is hunted by its watch for this long, whatever their renown. 0 = off. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Guards", meta = (ClampMin = "0.0", Units = "s"))
	float TownCrimeWantedSeconds = 300.f;

	/** Every town's watch attacks players at GuardsAttackInfamyTier or worse, even where their renown is good. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Guards")
	bool bGuardsAttackInfamous = true;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Guards", meta = (EditCondition = "bGuardsAttackInfamous"))
	EDAInfamyTier GuardsAttackInfamyTier = EDAInfamyTier::Notorious;

	/** The enemy definition guards fight as: health, armour, attacks, level and look. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Guards")
	FName GuardDefinitionId = TEXT("Enemy_Soldier");

	/** Body for guards; a Blueprint child with a mesh and animations. Empty = the C++ class with the definition's look. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Guards")
	TSoftClassPtr<ADATownGuard> GuardClass;

	// ---- Amnesty ----

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Amnesty")
	FDAAmnestyRules Amnesty;
};

/** Project Settings > Game > DarkAge Renown. Only says which asset holds the values. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DarkAge Renown"))
class DALIVELIHOODS_API UDARenownProjectSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	/** Every renown value: deeds, cutoffs, merchants, guards, titles and amnesty. Swap it to try another set. */
	UPROPERTY(Config, EditAnywhere, Category = "Renown")
	TSoftObjectPtr<UDARenownSettings> SettingsAsset =
		TSoftObjectPtr<UDARenownSettings>(FSoftObjectPath(TEXT("/Game/DarkAge/Renown/DA_RenownSettings.DA_RenownSettings")));
};

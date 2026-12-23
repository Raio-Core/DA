// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Infamy/DAInfamyTypes.h"
#include "Renown/DARenownTypes.h"
#include "DARenownSettings.generated.h"

class ADATownGuard;

/** Project Settings > Game > DarkAge Renown. What deeds are worth and how each power's people react. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DarkAge Renown"))
class DALIVELIHOODS_API UDARenownSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UDARenownSettings();

	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	/** Off = deeds change nothing, merchants and the watch ignore renown, and no titles are given. Battles and hunting still move standing. */
	UPROPERTY(Config, EditAnywhere, Category = "Renown")
	bool bRenownEnabled = true;

	/** What each deed is worth. A deed left out is worth nothing. */
	UPROPERTY(Config, EditAnywhere, Category = "Renown", meta = (ForceInlineRow))
	TMap<EDARenownDeed, FDARenownDeedRule> Deeds;

	/** Tell the player when a deed changes a power's opinion of them. */
	UPROPERTY(Config, EditAnywhere, Category = "Renown")
	bool bNotifyPlayers = true;

	/** Real seconds between updates of what players see of their own renown, title and fine. */
	UPROPERTY(Config, EditAnywhere, Category = "Renown", meta = (ClampMin = "0.5", Units = "s"))
	float RefreshSeconds = 2.f;

	// ---- Reactions ----

	/** Cutoffs and reactions for every power not listed below. */
	UPROPERTY(Config, EditAnywhere, Category = "Reactions")
	FDARenownReaction DefaultReaction;

	/** Powers with their own cutoffs, by faction ID (Faction_EmberCrown = the Hearthcrown). */
	UPROPERTY(Config, EditAnywhere, Category = "Reactions")
	TMap<FName, FDARenownReaction> FactionReactions;

	const FDARenownReaction& GetReaction(FName Faction) const;

	// ---- Titles ----

	UPROPERTY(Config, EditAnywhere, Category = "Titles")
	TArray<FDARenownTitle> Titles;

	// ---- Witnesses ----

	/** Killing a townsperson costs renown only once enough people know who did it. Off = everyone always knows. */
	UPROPERTY(Config, EditAnywhere, Category = "Witnesses")
	bool bKillingsNeedWitnesses = true;

	/** Townspeople who must believe it. 1 = a single witness is enough at once; 2 = a lone witness has to tell someone first. */
	UPROPERTY(Config, EditAnywhere, Category = "Witnesses", meta = (ClampMin = "1", UIMax = "10"))
	int32 BelieversNeeded = 2;

	/** Weakest memory of the killing that still counts as believing it. */
	UPROPERTY(Config, EditAnywhere, Category = "Witnesses", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MinRumourConfidence = 0.25f;

	/** Real seconds until a hidden killing is forgotten for good. */
	UPROPERTY(Config, EditAnywhere, Category = "Witnesses", meta = (ClampMin = "1.0", Units = "s"))
	float HiddenCrimeSeconds = 7200.f;

	/** Real seconds between checks on whether word has got round. */
	UPROPERTY(Config, EditAnywhere, Category = "Witnesses", meta = (ClampMin = "1.0", Units = "s"))
	float RumourCheckSeconds = 30.f;

	/** Most hidden killings kept on the server; the oldest go first. */
	UPROPERTY(Config, EditAnywhere, Category = "Witnesses", meta = (ClampMin = "1"))
	int32 MaxHiddenCrimes = 2000;

	// ---- Guards ----

	/** Soldiers of a town draw their weapons on criminals they can see. */
	UPROPERTY(Config, EditAnywhere, Category = "Guards")
	bool bTownGuardsEnabled = true;

	/** How far a guard recognises a criminal. */
	UPROPERTY(Config, EditAnywhere, Category = "Guards", meta = (ClampMin = "100.0", Units = "cm"))
	float GuardSightCm = 2000.f;

	/** Guards must have a clear line to the criminal, so hiding works. */
	UPROPERTY(Config, EditAnywhere, Category = "Guards")
	bool bGuardsNeedLineOfSight = true;

	/** Most guards out against criminals in one town, for each criminal there. */
	UPROPERTY(Config, EditAnywhere, Category = "Guards", meta = (ClampMin = "1", UIMax = "12"))
	int32 MaxGuardsPerCriminal = 4;

	/** Real seconds between looks around. */
	UPROPERTY(Config, EditAnywhere, Category = "Guards", meta = (ClampMin = "0.2", Units = "s"))
	float GuardCheckSeconds = 1.f;

	/** A guard goes back to their day after this long with no criminal within StandDownRangeCm. */
	UPROPERTY(Config, EditAnywhere, Category = "Guards", meta = (ClampMin = "1.0", Units = "s"))
	float StandDownSeconds = 15.f;

	UPROPERTY(Config, EditAnywhere, Category = "Guards", meta = (ClampMin = "100.0", Units = "cm"))
	float StandDownRangeCm = 4000.f;

	/** Someone seen killing a townsperson, a guard or (as a crime) a player in a town is hunted by its watch for this long, whatever their renown. 0 = off. */
	UPROPERTY(Config, EditAnywhere, Category = "Guards", meta = (ClampMin = "0.0", Units = "s"))
	float TownCrimeWantedSeconds = 300.f;

	/** Every town's watch attacks players at GuardsAttackInfamyTier or worse, even where their renown is good. */
	UPROPERTY(Config, EditAnywhere, Category = "Guards")
	bool bGuardsAttackInfamous = true;

	UPROPERTY(Config, EditAnywhere, Category = "Guards", meta = (EditCondition = "bGuardsAttackInfamous"))
	EDAInfamyTier GuardsAttackInfamyTier = EDAInfamyTier::Notorious;

	/** The enemy definition guards fight as: health, armour, attacks, level and look. */
	UPROPERTY(Config, EditAnywhere, Category = "Guards")
	FName GuardDefinitionId = TEXT("Enemy_Soldier");

	/** Body for guards; a Blueprint child with a mesh and animations. Empty = the C++ class with the definition's look. */
	UPROPERTY(Config, EditAnywhere, Category = "Guards")
	TSoftClassPtr<ADATownGuard> GuardClass;

	// ---- Amnesty ----

	UPROPERTY(Config, EditAnywhere, Category = "Amnesty")
	FDAAmnestyRules Amnesty;
};

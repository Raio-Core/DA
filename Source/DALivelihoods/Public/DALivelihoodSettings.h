// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Battles/DABattleTypes.h"
#include "Hire/DAHireRules.h"
#include "Battles/DAKillStanding.h"
#include "DALivelihoodSettings.generated.h"

class ADABattleSoldier;
class ADAWarBanner;

/** Project Settings > Game > DarkAge Livelihoods. Tuning only; the rules are C++. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DarkAge Livelihoods"))
class DALIVELIHOODS_API UDALivelihoodSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	// ---- Perishables ----

	/** Food and herbs go off over world time (see UDAItemDefinition::SpoilsAfterWorldHours). */
	UPROPERTY(Config, EditAnywhere, Category = "Perishables")
	bool bPerishablesEnabled = true;

	/** Real seconds between perishables passes. Spoilage is in world hours; this is only how often it is checked. */
	UPROPERTY(Config, EditAnywhere, Category = "Perishables", meta = (ClampMin = "1.0", Units = "s"))
	float PerishablesCheckSeconds = 10.f;

	/**
	 * NPC stock spoils too. Off until NPC archetypes eat what they hold before it turns, or towns starve their own
	 * larders. Turning it on also makes spoilage a real sink in the NPC economy.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Perishables")
	bool bSpoilNpcStock = false;

	/** World seconds per real second when the NPC simulation is not running (test maps). Matches the simulation's default. */
	UPROPERTY(Config, EditAnywhere, Category = "Perishables", meta = (ClampMin = "0.1"))
	float FallbackTimeRatio = 4.f;

	// ---- Hirelings ----

	UPROPERTY(Config, EditAnywhere, Category = "Hirelings")
	bool bHiringEnabled = true;

	/** Real seconds between contract passes (labour, expiry, deaths). */
	UPROPERTY(Config, EditAnywhere, Category = "Hirelings", meta = (ClampMin = "1.0", Units = "s"))
	float HireCheckSeconds = 15.f;

	UPROPERTY(Config, EditAnywhere, Category = "Hirelings", meta = (ClampMin = "0.0", Units = "s"))
	float HireRequestInterval = 0.5f;

	UPROPERTY(Config, EditAnywhere, Category = "Hirelings")
	FDAHireRules Hire = FDAHireRules::MakeDefault();

	// ---- Shops ----

	/** Players can buy from and sell to NPCs whose archetype keeps a shop (UDANpcArchetype::Shop). */
	UPROPERTY(Config, EditAnywhere, Category = "Shops")
	bool bShopsEnabled = true;

	/** The customer must be this close to the shopkeeper's body, or to their home when no body is out. */
	UPROPERTY(Config, EditAnywhere, Category = "Shops", meta = (ClampMin = "0", Units = "cm"))
	float ShopRangeCm = 600.f;

	/** Prices follow the regional market's last trade for an item (held inside the good's band) when there is one. */
	UPROPERTY(Config, EditAnywhere, Category = "Shops")
	bool bShopPricesFollowMarket = true;

	/** Shortest time between one player's shop requests. */
	UPROPERTY(Config, EditAnywhere, Category = "Shops", meta = (ClampMin = "0.0", Units = "s"))
	float ShopRequestInterval = 0.2f;

	/** Real minutes between shop ledger lines in the log (coin into and out of NPC purses). 0 = never. */
	UPROPERTY(Config, EditAnywhere, Category = "Shops", meta = (ClampMin = "0.0", Units = "Minutes"))
	float ShopLedgerLogMinutes = 10.f;

	// ---- Battles ----

	UPROPERTY(Config, EditAnywhere, Category = "Battles")
	bool bBattlesEnabled = true;

	/** Real seconds between battle passes (schedule, muster, rounds are timed inside). */
	UPROPERTY(Config, EditAnywhere, Category = "Battles", meta = (ClampMin = "0.5", Units = "s"))
	float BattleCheckSeconds = 2.f;

	UPROPERTY(Config, EditAnywhere, Category = "Battles")
	FDABattleRules Battle = FDABattleRules::MakeDefault();

	/** Standing for killing outlaws and deserters (with the power they came from) and Rootrot creatures (with the powers that fight it). */
	UPROPERTY(Config, EditAnywhere, Category = "Battles")
	FDAKillStandingRules KillStanding;

	/** Standing lost with a faction for crimes in its land (by crime severity), and part won back by serving the sentence. */
	UPROPERTY(Config, EditAnywhere, Category = "Battles")
	FDACrimeStandingRules CrimeStanding;

	/**
	 * Who is at war with whom, set in Config/DefaultGame.ini. A proposal until Raioix settles the politics. The Free
	 * Companies are neutral by design and any pair naming them is ignored.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Battles")
	TArray<FDAFactionWar> FactionWars;

	/** Body for fielded soldiers; a Blueprint child with a mesh and animations. Empty = the bare C++ class. */
	UPROPERTY(Config, EditAnywhere, Category = "Battles")
	TSoftClassPtr<ADABattleSoldier> SoldierClass;

	/** Enemy definition fielded soldiers use. */
	UPROPERTY(Config, EditAnywhere, Category = "Battles")
	FName SoldierDefinitionId = TEXT("Enemy_Soldier");

	/** War banner art; a Blueprint child with a flag mesh. Empty = the bare C++ class. */
	UPROPERTY(Config, EditAnywhere, Category = "Battles")
	TSoftClassPtr<ADAWarBanner> BannerClass;

	/** Influence a settlement gives its own faction over its region when the server starts. */
	UPROPERTY(Config, EditAnywhere, Category = "Battles", meta = (ClampMin = "0", ClampMax = "100"))
	float SettlementBaseInfluence = 50.f;
};

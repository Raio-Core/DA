// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Farming/DAFarmTypes.h"
#include "Plight/DAPlight.h"
#include "Subsystems/WorldSubsystem.h"
#include "DAVillagePlightSubsystem.generated.h"

class APlayerState;
class FDAPlightQuestSource;
struct FDAMarketFill;

/**
 * Server half of village plight. Once a sim day it reads every placed ADASettlement's region from the NPC simulation, the
 * farms, the public works and the creatures nearby, steps its troubles (FDAPlightMath), lets the world feel them (raiders
 * carry food off, the sick lie abed, beasts frighten people) and shows them (a plea banner at the gate, a white cross by a
 * fouled well, scorched houses after a raid). A settlement below healthy puts pleas on its quest board through
 * IDAQuestOfferSource: what it asks follows the cause, and the worse it is, the bigger the ask and the shorter the time.
 *
 * What players do about it becomes standing with the village and its faction (helped, half-helped, walked past, took a plea
 * and dropped it, or sold to it at a gouging price), NPC memories in the village, and stories that reach other villages
 * later and weaker the further they are. Standing decides who will trade with a player at all, which pleas they are
 * trusted with, and colours greetings and gossip. It never changes a price: every player pays the same at the same market.
 *
 * Saved as one world section (DAPlightPersistence). Server only; nothing here is reachable from a client.
 */
UCLASS()
class DALIVELIHOODS_API UDAVillagePlightSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDAVillagePlightSubsystem* Get(const UObject* WorldContextObject);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	/** Server: a settlement's plight. False if the region has none (not a placed settlement, or not stepped yet). */
	UFUNCTION(BlueprintCallable, Category = "DA|Village Plight")
	bool GetVillagePlight(FName Region, FDAVillagePlightView& OutView) const;

	/** Server: how a settlement treats a player. Neutral for unknown players or places. */
	UFUNCTION(BlueprintCallable, Category = "DA|Village Plight")
	EDAPlightWelcome GetWelcome(const APlayerState* Player, FName Region) const;

	/** Server: a player's standing with a settlement (-100..100), and with its faction folded in as the welcome uses it. */
	UFUNCTION(BlueprintCallable, Category = "DA|Village Plight")
	float GetStanding(const APlayerState* Player, FName Region) const;

	/**
	 * Server: will the settlement's people buy from or sell to this player at all? False only for a Shunned player when
	 * bShunnedCannotTrade is on. Never a price: whoever may trade pays what everyone pays.
	 */
	UFUNCTION(BlueprintCallable, Category = "DA|Village Plight")
	bool WillTradeWith(const APlayerState* Player, FName Region) const;

	/** Steps every settlement one sim day now (debug, admin, tests with a world). */
	void StepDay();

	/** Reads the clock: steps a day when one has passed, and notes who is standing in a village that begs. */
	void RunPass();

	const FDAPlightSaveState& GetState() const { return State; }

private:
	friend class FDAPlightQuestSource;

	/** A placed settlement, as this pass found it. */
	struct FSpot
	{
		FName Region;
		FName Faction;
		FVector Centre = FVector::ZeroVector;
		float Radius = 3000.f;
		int32 Founded = 0;
		int32 Soldiers = 0;
		bool bBig = false;
		float IsolationKm = 0.f;
	};

	void GatherSpots(TArray<FSpot>& OutSpots) const;
	FDAVillagePlight* FindPlight(FName Region);
	const FDAVillagePlight* FindPlight(FName Region) const;
	FDAPlightPleaRecord* FindPlea(int64 QuestId);
	double NowSimSeconds() const;
	const FDAPlightRules& GetRules() const;

	/** Applies one day's effects to the region's living NPCs. */
	void ApplyDayToWorld(const FSpot& Spot, const FDAVillagePlight& Plight, const FDAPlightDayResult& Day);
	/** Plea banner, fouled-well cross, scorch marks. */
	void UpdateTells(const FSpot& Spot, const FDAVillagePlight& Plight, const FDAPlightDayResult& Day);
	/** The village climbed back over healthy: those who were there while it begged and did nothing are remembered for it. */
	void ResolveEpisode(const FSpot& Spot);
	/** Gossip: stories reach the villages they have travelled to by now. */
	void SpreadStories(const TArray<FSpot>& Spots);

	/**
	 * A deed: standing with the village (and its faction), an NPC fact in the village (witnesses remember it, gossip spreads it
	 * within the village) and a story for other villages.
	 */
	void RecordDeed(FName PlayerKey, const FDAPersonRef& Person, FName Region, EDAPlightDeed Deed, float StandingDelta, float Severity,
		FDANpcId Target);

	/** The NPC who speaks for the village about Cause, not in Busy. Invalid if nobody can. */
	FDANpcId PickSpokesperson(FName Region, EDAPlightCause Cause, const TSet<FDANpcId>& Busy) const;
	/** What the village's people eat, for a famine plea with no item listed. */
	FName VillageFood(FName Region) const;

	void HandleTrade(FName MarketRegion, const FDAMarketFill& Fill);
	UFUNCTION()
	void HandleFarmEvent(const FDAFarmEvent& Event);

	FDAPlightSaveState State;
	TSharedPtr<FDAPlightQuestSource> QuestSource;
	FTimerHandle PassTimer;
	FDelegateHandle TradeHandle;
	bool bBoundFarms = false;
	/** Sim time of the last pass, for presence hours. */
	double LastPassSimTime = -1.0;
	/** Rotted fields by region, with when, for blight. */
	TMap<FName, TArray<double>> RottedAt;
	/** Proposals waiting for the board to number them. */
	TArray<FDAPlightPleaRecord> Proposed;
};

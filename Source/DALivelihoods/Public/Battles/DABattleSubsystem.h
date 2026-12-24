// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Battles/DABattleTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "DABattleSubsystem.generated.h"

class ADABattleSoldier;
class ADAPlayerState;
class ADAWarBanner;
class APawn;
class APlayerState;
struct FDAEnemyKillEvent;
struct FDAKnownCrime;
struct FDASentenceNews;
struct FDACriminalHistory;

/**
 * Faction war on the server. On every war front, every BattleIntervalWorldHours, the defending faction's settlement and
 * the attackers each field their living simulated soldiers. Players pick a side at a war banner, bring their hired
 * guards, and fight the enemy's fielded soldiers by hand while the rest of the battle is resolved as dice. Every
 * soldier who falls dies for good in the simulation. The outcome moves players' faction standing and the factions'
 * influence over the region (the pressure on it).
 *
 * Standing and influence are not saved yet (see Docs/TDD/12-Livelihoods.md).
 */
UCLASS()
class DALIVELIHOODS_API UDABattleSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDABattleSubsystem* Get(const UObject* WorldContextObject);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	/** Starts a battle on this front now, ignoring the schedule. 0 if either side cannot field enough soldiers. Server only. */
	UFUNCTION(BlueprintCallable, Category = "DA|Battle")
	int64 MusterBattle(FName AttackerFaction, FName DefenderFaction);

	EDABattleJoinResult JoinBattle(ADAPlayerState& Player, const APawn& Pawn, int64 BattleId, int32 Side);

	/** True if Pawn's player fights for the side opposing Side in BattleId. */
	bool IsEnemyOfSide(int64 BattleId, int32 Side, const APawn* Pawn) const;

	/** True while Npc is fielded in a battle that isn't over. */
	bool IsInAnyBattle(FDANpcId Npc) const;

	UFUNCTION(BlueprintPure, Category = "DA|Battle")
	float GetStanding(const APlayerState* Player, FName FactionId) const;

	UFUNCTION(BlueprintPure, Category = "DA|Battle")
	float GetInfluence(FName Region, FName FactionId) const { return Ledger.GetInfluence(Region, FactionId); }

	/** Summed influence in Region of every faction at war with FactionId. */
	UFUNCTION(BlueprintPure, Category = "DA|Battle")
	float GetPressure(FName Region, FName FactionId) const;

	UFUNCTION(BlueprintPure, Category = "DA|Battle")
	FName GetDominantFaction(FName Region) const { return Ledger.GetDominantFaction(Region); }

	UFUNCTION(BlueprintCallable, Category = "DA|Battle")
	bool GetBattle(int64 BattleId, FDABattle& OutBattle) const;

	UFUNCTION(BlueprintCallable, Category = "DA|Battle")
	TArray<int64> GetActiveBattleIds() const;

	/** One pass: schedule, muster, rounds. Runs on a timer; public for debug. */
	void Tick();

	FDAFactionLedger& GetLedger() { return Ledger; }

private:
	struct FActiveBattle
	{
		FDABattle Battle;
		double NextStepRealTime = 0.0;
		FRandomStream Random;
		TMap<FDANpcId, TWeakObjectPtr<ADABattleSoldier>> Acted;
		TWeakObjectPtr<ADAWarBanner> Banners[2];
		double RemoveAtRealTime = 0.0;
	};

	const FDABattleRules& GetRules() const;
	FActiveBattle* FindActive(int64 BattleId);
	const FActiveBattle* FindActive(int64 BattleId) const;
	bool IsFrontBusy(FName A, FName B) const;
	TArray<FDANpcId> FieldSoldiers(FName FactionId, int32 Max) const;
	void StepBattle(FActiveBattle& Active, double NowReal);
	void FinishBattle(FActiveBattle& Active);
	void SpawnActedSoldiers(FActiveBattle& Active, int32 Side);
	void UpdatePresence(FActiveBattle& Active) const;
	void UpdateBanners(FActiveBattle& Active) const;
	void KillFighter(FActiveBattle& Active, FDANpcId Npc, const FDAPersonRef& Killer);
	void SeedInfluenceFromSettlements();
	/** Standing for outlaw, deserter and Rootrot kills outside battles (FDAKillStandingRules). */
	void ApplyKillStanding(const FDAEnemyKillEvent& Event);
	/** Standing lost for a crime in a faction's land, and won back by serving the sentence there (FDACrimeStandingRules). */
	void HandleCrimeKnown(const FDAKnownCrime& Crime);
	void HandleSentenceEnded(const FDASentenceNews& News, const FDACriminalHistory& History);
	void HandleEnemyKilled(const FDAEnemyKillEvent& Event);
	static FString FrontKey(FName A, FName B);

	/** Settings' rules with the war map filled in; built at begin play. */
	FDABattleRules BattleRules;
	TArray<FActiveBattle> Active;
	FDAFactionLedger Ledger;
	TMap<FString, double> NextBattleWorldHours;
	int64 NextBattleId = 1;
	FTimerHandle TickTimer;
	FDelegateHandle KilledHandle;
	FDelegateHandle CrimeKnownHandle;
	FDelegateHandle SentenceEndedHandle;
};

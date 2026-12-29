// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DANpcTypes.h"
#include "Math/RandomStream.h"
#include "Renown/DAEndlessScore.h"
#include "DABattleTypes.generated.h"

/** Two factions at war. Order does not matter. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAFactionWar
{
	GENERATED_BODY()

	FDAFactionWar() = default;
	FDAFactionWar(FName InA, FName InB) : A(InA), B(InB) {}

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Battle")
	FName A;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Battle")
	FName B;
};

UENUM(BlueprintType)
enum class EDABattlePhase : uint8
{
	/** War parties are drawn up; players can pick a side. */
	Mustering,
	Fighting,
	Over,
};

UENUM(BlueprintType)
enum class EDABattleJoinResult : uint8
{
	Ok,
	UnknownBattle,
	BattleOver,
	/** Already fighting for the other side. */
	OtherSide,
	/** This faction distrusts the player too much to take them. */
	Distrusted,
	OutOfRange,
};

/**
 * Battle and faction tuning. Unwatched fighting is dice: each round a side loses soldiers in proportion to the other
 * side's strength. Players count for more than a soldier and also kill the enemy's fielded soldiers by hand.
 */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDABattleRules
{
	GENERATED_BODY()

	/**
	 * Who is at war with whom. Not edited here: filled from UDALivelihoodSettings::FactionWars, which lives in
	 * Config/DefaultGame.ini so the war map is retuned as data. Pairs naming the neutral faction are ignored.
	 */
	TArray<FDAFactionWar> Wars;

	/** Mercenaries sell their swords to whoever pays, so they are never at war as a faction; they fight only as hirelings. */
	static const FName NeutralFactionId;

	/** World hours between battles on one war front. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Battle|Wars", meta = (ClampMin = "0.1"))
	float BattleIntervalWorldHours = 12.f;

	/** World hours after the server starts before the first battle on each front. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Battle|Wars", meta = (ClampMin = "0"))
	float FirstBattleWorldHours = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Battle|Fielding", meta = (ClampMin = "1"))
	int32 MinSoldiersPerSide = 3;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Battle|Fielding", meta = (ClampMin = "1"))
	int32 MaxSoldiersPerSide = 12;

	/** Soldiers given a body on the field per side, when a player fights against that side. The rest fight as dice. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Battle|Fielding", meta = (ClampMin = "0", UIMax = "20"))
	int32 MaxActedPerSide = 6;

	/** Real seconds to pick a side before the fighting starts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Battle|Rounds", meta = (ClampMin = "0", Units = "s"))
	float MusterSeconds = 90.f;

	/** Real seconds per dice round. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Battle|Rounds", meta = (ClampMin = "1", Units = "s"))
	float RoundSeconds = 6.f;

	/** After this many rounds the side holding more of its starting strength wins. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Battle|Rounds", meta = (ClampMin = "1"))
	int32 MaxRounds = 30;

	/** Casualties a side inflicts per round, per point of its strength. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Battle|Rounds", meta = (ClampMin = "0"))
	float LethalityPerRound = 0.12f;

	/** A side's soldiers break and flee below this share of their starting number. Players never stop a rout alone. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Battle|Rounds", meta = (ClampMin = "0", ClampMax = "1"))
	float BreakBelowShare = 0.3f;

	/** Strength of one soldier (also of a hired guard). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Battle|Strength", meta = (ClampMin = "0"))
	float SoldierStrength = 1.f;

	/** Strength of one player on the field and alive. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Battle|Strength", meta = (ClampMin = "0"))
	float PlayerStrength = 2.f;

	/** Players must be this close to the field to join and to count. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Battle|Strength", meta = (ClampMin = "0", Units = "cm"))
	float FieldRadiusCm = 6000.f;

	/** A faction will not take a player whose standing with it is below this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Battle|Standing")
	float MinStandingToJoin = -25.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Battle|Standing")
	float StandingForWin = 10.f;

	/** Losing still earns respect from the side you bled for. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Battle|Standing")
	float StandingForLoss = 3.f;

	/** Standing lost with the faction you fought against, win or lose. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Battle|Standing")
	float StandingLostWithEnemy = 8.f;

	/** Region influence the winner gains and the loser loses (0..100 per faction per region). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Battle|Territory")
	float InfluenceForWin = 15.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Battle|Territory")
	float InfluenceLostByLoser = 10.f;

	bool AreAtWar(FName A, FName B) const;

	/** Default tuning. Wars are left empty: they come from settings (see Wars). */
	static FDABattleRules MakeDefault();
};

/** One side of a battle. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDABattleSide
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Battle")
	FName FactionId;

	/** Living soldiers still in the fight (the faction's own and players' hired guards). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Battle")
	TArray<FDANpcId> Fighters;

	/** Players who joined this side (stable player keys, see DALivelihoodKeys). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Battle")
	TArray<FName> Players;

	/** Players of this side on the field and alive right now. Set by the server before each round. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Battle")
	int32 PlayersPresent = 0;

	/** Soldiers when the fighting started, plus guards who arrived later. A side breaks on soldiers, not players. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Battle")
	int32 StartFighters = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Battle")
	int32 Losses = 0;
};

/** A battle between two faction war parties. Server only. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDABattle
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Battle")
	int64 BattleId = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Battle")
	FName Region;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Battle")
	FVector Location = FVector::ZeroVector;

	/** Side 0 attacks, side 1 holds the region. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Battle")
	TArray<FDABattleSide> Sides;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Battle")
	EDABattlePhase Phase = EDABattlePhase::Mustering;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Battle")
	int32 Round = 0;

	/** 0 or 1 once over; -1 before. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Battle")
	int32 Winner = -1;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Battle")
	int32 Seed = 0;

	bool IsValidBattle() const { return BattleId > 0 && Sides.Num() == 2; }
};

/**
 * Faction standing per player and faction influence per region. Standing (0 = unknown) has no limit either way,
 * but gains shrink past StandingCurve's full-gain point; influence runs 0..100. Pressure on a region for a faction is
 * the summed influence there of everyone at war with it.
 * Server only. Saved in the world checkpoint (section DAFactions); players without a stable online ID are left out.
 */
struct DALIVELIHOODS_API FDAFactionLedger
{
	float GetStanding(FName PlayerKey, FName FactionId) const;
	/** Adds Delta through StandingCurve. */
	void AddStanding(FName PlayerKey, FName FactionId, float Delta);
	/** Puts standing at exactly Value, past the curve. For admin tools. */
	void SetStanding(FName PlayerKey, FName FactionId, float Value);

	float GetInfluence(FName Region, FName FactionId) const;
	void AddInfluence(FName Region, FName FactionId, float Delta);

	float GetPressure(FName Region, FName FactionId, const FDABattleRules& Rules) const;

	/** The faction with the most influence in Region, None if nobody has any. */
	FName GetDominantFaction(FName Region) const;

	/** Raw tables, for saving. Standing by player key then faction; influence by region then faction. */
	TMap<FName, TMap<FName, float>> Standing;
	TMap<FName, TMap<FName, float>> Influence;

	/** How standing grows. Tuning, not saved; loading a save keeps it. */
	FDAEndlessScoreCurve StandingCurve;
};

/** Pure battle rules, for the subsystem and tests. */
struct DALIVELIHOODS_API FDABattleLogic
{
	static float Strength(const FDABattleSide& Side, const FDABattleRules& Rules);

	/** 0 or 1, or -1 if the player has not joined. */
	static int32 SideOfPlayer(const FDABattle& Battle, FName PlayerKey);

	/** Whether PlayerKey may fight for Side, given their standing with that side. Does not check range. */
	static EDABattleJoinResult CanJoin(const FDABattle& Battle, int32 Side, FName PlayerKey, float StandingWithSide, const FDABattleRules& Rules);

	/** Starts the fighting: records each side's starting soldiers. */
	static void BeginFighting(FDABattle& Battle, const FDABattleRules& Rules);

	/**
	 * One round of dice. Each side inflicts Strength x LethalityPerRound casualties on the other (the fraction is a
	 * chance of one more). Victims come from the Fighters not in Protected first (those with a body on the field die
	 * by hand), then from the protected. Dead are removed from Fighters and listed in OutDead.
	 */
	static void ResolveRound(FDABattle& Battle, const FDABattleRules& Rules, FRandomStream& Random, const TSet<FDANpcId>& Protected, TArray<FDANpcId>& OutDead);

	/** 0 or 1 if a side has broken or rounds ran out, else -1. */
	static int32 CheckWinner(const FDABattle& Battle, const FDABattleRules& Rules);

	/** Standing for the players who fought and influence for the factions in the battle's region. */
	static void ApplyOutcome(const FDABattle& Battle, const FDABattleRules& Rules, FDAFactionLedger& Ledger);
};

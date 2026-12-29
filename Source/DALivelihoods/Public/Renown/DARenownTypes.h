// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Renown/DAEndlessScore.h"
#include "Templates/Function.h"
#include "DARenownTypes.generated.h"

/** Something a player did that people talk about. Each has its renown and morality in the renown settings asset (UDARenownSettings). */
UENUM(BlueprintType)
enum class EDARenownDeed : uint8
{
	/** Brought a townsperson what they needed (delivery and supply quests). */
	HelpedTownsfolk,
	/** Finished a hunt a townsperson asked for. */
	HuntedForTown,
	/** Saw a townsperson safely to where they were going. */
	FinishedEscort,
	/** Collected a bounty on an outlaw. Counts with whoever holds the land. */
	BroughtDownOutlaw,
	/** Killed a townsperson. */
	KilledInnocent,
	/** Killed one of the watch. */
	KilledGuard,
	/** Killed another player where that was a crime. Counts with whoever holds the land. */
	KilledPlayer,
	/** Paid a power's fine. The renown stops at 0: a fine buys peace, not love. */
	PaidAmnesty,
};

/** How a power sees a player. */
UENUM(BlueprintType)
enum class EDARenownAttitude : uint8
{
	Hostile,
	Neutral,
	Friendly,
};

/** What one deed is worth. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDARenownDeedRule
{
	GENERATED_BODY()

	FDARenownDeedRule() = default;
	FDARenownDeedRule(float InRenown, float InMorality) : Renown(InRenown), Morality(InMorality) {}

	/** Renown gained or lost with the power concerned. Counts for less past the renown curve's full-gain point. A crime costs it only once people know. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Renown", meta = (ClampMin = "-200.0", ClampMax = "200.0"))
	float Renown = 0.f;

	/** Morality gained or lost. Moves at once, seen or not: the player knows what they did. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Renown", meta = (ClampMin = "-200.0", ClampMax = "200.0"))
	float Morality = 0.f;
};

/** Where a power's patience and warmth begin, and what its people do about it. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDARenownReaction
{
	GENERATED_BODY()

	/** Friendly from this renown up. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Renown", meta = (ClampMin = "0.0", UIMax = "200.0"))
	float FriendlyAt = 25.f;

	/** Hostile from this renown down. Between the two they are neutral. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Renown", meta = (UIMin = "-200.0", ClampMax = "0.0"))
	float HostileAt = -50.f;

	/** Discount in percent the moment the player counts as friendly... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Merchants", meta = (ClampMin = "0", ClampMax = "90"))
	int32 FriendlyDiscountPercent = 5;

	/** ...growing to this at BestDiscountAt renown. Prices never pass what the goods are worth, so it can't be traded back and forth. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Merchants", meta = (ClampMin = "0", ClampMax = "90"))
	int32 BestDiscountPercent = 15;

	/** Renown where the discount is at its best. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Merchants", meta = (ClampMin = "0.0", UIMax = "500.0"))
	float BestDiscountAt = 100.f;

	/** Surcharge in percent at the hostile cutoff. It grows from nothing at 0 renown. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Merchants", meta = (ClampMin = "0", ClampMax = "90"))
	int32 WorstSurchargePercent = 25;

	/** Merchants won't deal with a player their power is hostile to. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Merchants")
	bool bMerchantsRefuseHostile = true;

	/** The watch attacks a player their power is hostile to on sight. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Guards")
	bool bGuardsAttackHostile = true;
};

/** A name a power gives a player. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDARenownTitle
{
	GENERATED_BODY()

	FDARenownTitle() = default;
	FDARenownTitle(FName InFaction, float InRenown, const FText& InTitle) : Faction(InFaction), Renown(InRenown), Title(InTitle) {}

	/** The power that gives it. None = every power. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Renown")
	FName Faction;

	/** Above 0: earned at this renown or more. Below 0: earned at this renown or less. 0 is never given. Renown has no limit, so neither do gates. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Renown", meta = (UIMin = "-500.0", UIMax = "500.0"))
	float Renown = 0.f;

	/** {Faction} becomes the power's name, as in "Friend of the Hearthcrown". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Renown")
	FText Title;

	bool IsEarnedAt(float InRenown) const { return (Renown > 0.f && InRenown >= Renown) || (Renown < 0.f && InRenown <= Renown); }
};

/** What a power asks to forget a player's crimes. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAAmnestyRules
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Amnesty")
	bool bEnabled = true;

	/** Must stand in one of the power's towns. Off = anywhere on its land, so someone the watch would kill can still pay. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Amnesty")
	bool bOnlyInTown = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Amnesty", meta = (ClampMin = "1"))
	int64 BaseCoins = 50;

	/** Added for every point of renown below 0. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Amnesty", meta = (ClampMin = "0.0"))
	float CoinsPerRenownBelowZero = 4.f;

	/** Added for every point of infamy. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Amnesty", meta = (ClampMin = "0.0"))
	float CoinsPerInfamy = 1.f;

	/** Share of infamy the fine wipes, and the automatic bounty with it. Bounties players put up themselves stay. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Amnesty", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float InfamyForgivenShare = 1.f;

	/** Paying always leaves the player at least this far above the power's hostile cutoff. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Amnesty", meta = (ClampMin = "1.0", ClampMax = "50.0"))
	float ClearOfHostile = 10.f;
};

/** One power's opinion, as its owner sees it. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDARenownEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Renown")
	FName Faction;

	/** Whole points; below 0 is a bad name. No limit either way. */
	UPROPERTY(BlueprintReadOnly, Category = "Renown")
	int32 Renown = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Renown")
	EDARenownAttitude Attitude = EDARenownAttitude::Neutral;

	bool operator==(const FDARenownEntry& Other) const
	{
		return Faction == Other.Faction && Renown == Other.Renown && Attitude == Other.Attitude;
	}
};

/** A killing of an NPC that too few people know of yet. Costs renown only if word gets round. Server only. */
struct DALIVELIHOODS_API FDAHiddenCrime
{
	/** The killer's stable key (DALivelihoodKeys::PlayerKey). */
	FName Killer;
	/** The victim's power, whose people would mind. */
	FName Faction;
	/** Where the victim lived: the people whose gossip is checked. */
	FName Region;
	EDARenownDeed Deed = EDARenownDeed::KilledInnocent;
	/** The NPC simulation's handles for the killing and the killer. */
	int64 FactId = 0;
	int64 KillerPersonId = 0;
	/** Real seconds until the trail is cold. */
	float SecondsLeft = 0.f;
};

/** Morality and hidden crimes. Renown itself is the standing in FDAFactionLedger, shared with battles and hunting. */
struct DALIVELIHOODS_API FDARenownLedger
{
	/** Below 0 cruel, above 0 kind, by player key. No limit either way. */
	TMap<FName, float> Morality;
	/** Oldest first. */
	TArray<FDAHiddenCrime> HiddenCrimes;
	/** How morality grows. Tuning, not saved; loading a save keeps it. */
	FDAEndlessScoreCurve MoralityCurve;

	float GetMorality(FName Player) const { return Morality.FindRef(Player); }
	void AddMorality(FName Player, float Delta);

	/** Adds a crime, dropping the oldest past MaxCrimes. */
	void AddHiddenCrime(const FDAHiddenCrime& Crime, int32 MaxCrimes);

	/**
	 * Seconds pass: crimes whose word has reached enough people (IsKnown) move to OutKnown, cold ones are forgotten.
	 */
	void StepHiddenCrimes(float Seconds, TFunctionRef<bool(const FDAHiddenCrime&)> IsKnown, TArray<FDAHiddenCrime>& OutKnown);
};

/** Pure renown rules, for the subsystem and tests. */
struct DALIVELIHOODS_API FDARenownLogic
{
	static EDARenownAttitude GetAttitude(float Renown, const FDARenownReaction& Reaction);

	/** Percent off a merchant's prices: above 0 a discount, below 0 a surcharge, 0 for someone they have no view on. */
	static int32 ShopPercent(float Renown, const FDARenownReaction& Reaction);

	/** The title Faction gives at Renown: the one with the furthest gate reached, its own before a general one. Null if none. */
	static const FDARenownTitle* PickTitle(const TArray<FDARenownTitle>& Titles, FName Faction, float Renown);

	/** What amnesty costs. 0 when there is nothing to forgive (no infamy and renown not below 0). */
	static int64 AmnestyCost(float Renown, float Infamy, const FDAAmnestyRules& Rules);

	/** Renown after paying. Never lowers it, never takes it above 0, and always clears the hostile cutoff. */
	static float RenownAfterAmnesty(float Renown, float Gain, const FDARenownReaction& Reaction, const FDAAmnestyRules& Rules);
};

/** World section "DARenown". Reading checks everything before it changes anything. */
namespace DARenownPersistence
{
	inline const FName SectionId = TEXT("DARenown");
	constexpr uint32 SectionVersion = 1;

	/** Players without a stable key are left out. */
	DALIVELIHOODS_API void Write(const FDARenownLedger& Ledger, TArray<uint8>& OutData);
	DALIVELIHOODS_API bool Read(uint32 SavedVersion, const TArray<uint8>& Data, FDARenownLedger& OutLedger, FString& OutError);
}

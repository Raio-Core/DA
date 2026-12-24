// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DANpcTypes.h"
#include "Infamy/DAInfamyTypes.h"
#include "DANpcJustice.generated.h"

/** Picking a villager's purse. Placeholder numbers until playtests. */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDAPickpocketRules
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket")
	bool bEnabled = true;

	/** Share of the villager's coins a clean lift takes, 0..1 (at least one coin when they have any). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ShareOfPurse = 0.25f;

	/** Most coins one lift can take. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket", meta = (ClampMin = "1"))
	int32 MaxCoins = 40;

	/** Chance the villager notices, 0..1. Noticed = caught in the act: nothing taken, and it is a theft for the law. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float NoticeChance = 0.4f;

	/** Seconds before the same villager can be tried again (by anyone): they keep a hand on their purse. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickpocket", meta = (ClampMin = "0.0", Units = "s"))
	float WarySeconds = 600.f;
};

/** How villagers take crimes against them. */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDANpcJusticeRules
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Justice", meta = (ShowOnlyInnerProperties))
	FDAPickpocketRules Pickpocket;

	/** Hitting a villager who lives is assault. Off = only player fights count. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Justice")
	bool bVillagerAssault = true;

	/** Seconds before more hits on the same villager by the same player count as another assault. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Justice", meta = (ClampMin = "0.0", Units = "s"))
	float AssaultCooldownSeconds = 120.f;

	/** Sentences become news: villagers where someone is locked up remember it, and gossip spreads it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Justice")
	bool bSentencesAreNews = true;
};

/** What one pickpocket try did. */
struct DASIMULATION_API FDAPickpocketOutcome
{
	/** Coins lifted (0 when noticed or the purse was empty). */
	int64 Taken = 0;
	/** Caught in the act. */
	bool bNoticed = false;
};

/** Pure justice rules for the NPC side. No actors; unit tested. */
struct DASIMULATION_API FDANpcJustice
{
	/** The fact NPCs remember for a crime of Kind; None for kinds they don't keep (trespass). */
	static EDAFactKind FactKindFor(EDACrimeKind Kind);

	/** The fact NPCs remember when someone is locked up: Jailed for jail, Imprisoned for prison, None otherwise. */
	static EDAFactKind FactKindForSentence(EDASentenceKind Kind);

	/** One pickpocket try on a purse of NpcCoins, with NoticeRoll in 0..1 (below NoticeChance = noticed). */
	static FDAPickpocketOutcome Pickpocket(int64 NpcCoins, float NoticeRoll, const FDAPickpocketRules& Rules);
};

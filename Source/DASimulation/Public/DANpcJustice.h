// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DANpcTypes.h"
#include "DAPickpocket.h"
#include "Infamy/DAInfamyTypes.h"
#include "DANpcJustice.generated.h"

/** How villagers take crimes against them. */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDANpcJusticeRules
{
	GENERATED_BODY()

	/** Picking purses: a skill contest with many factors (see FDAPickpocketRules). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Justice")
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

/** Pure justice rules for the NPC side. No actors; unit tested. */
struct DASIMULATION_API FDANpcJustice
{
	/** The fact NPCs remember for a crime of Kind; None for kinds they don't keep (trespass). */
	static EDAFactKind FactKindFor(EDACrimeKind Kind);

	/** The fact NPCs remember when someone is locked up: Jailed for jail, Imprisoned for prison, None otherwise. */
	static EDAFactKind FactKindForSentence(EDASentenceKind Kind);
};

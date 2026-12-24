// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Infamy/DAPrisonLife.h"
#include "DAJusticeTypes.generated.h"

/**
 * What kind of crime it was, as the law and the world remember it. A thief and a killer are different people to an
 * NPC, a faction and a quest, so the kind is kept on every crime, on the infamy it earned and on the criminal history.
 * Order is only for saves: severity comes from the justice rules, not from this order. Add new kinds at the end.
 */
UENUM(BlueprintType)
enum class EDACrimeKind : uint8
{
	/** Not known (saves from before crimes had kinds). Sentenced like the rules' Unknown entry. */
	Unknown UMETA(DisplayName = "Unknown"),
	/** Going where an outlaw or stranger may not (shut gates, private land). */
	Trespass UMETA(DisplayName = "Trespass"),
	/** Taking what isn't yours: a stall, a house, a pocket, someone's pack. */
	Theft UMETA(DisplayName = "Theft"),
	/** Hurting someone who lived. */
	Assault UMETA(DisplayName = "Assault"),
	/** Killing someone the law protects (every player kill that earns infamy). */
	Murder UMETA(DisplayName = "Murder"),
	/** Breaking out of jail or prison, or being caught trying. */
	Escape UMETA(DisplayName = "Escape"),
	/** Breaking free from someone arresting you. */
	ResistingArrest UMETA(DisplayName = "Resisting arrest"),
	/** Offering a keeper or guard a bribe, and being reported. */
	Bribery UMETA(DisplayName = "Bribery"),
};

/** The last crime kind, for loops and save checks. */
constexpr EDACrimeKind DALastCrimeKind = EDACrimeKind::Bribery;

/** What kind of thing a prisoner can spend their time on. UI, quests and the underworld read it; the rules read the numbers. */
UENUM(BlueprintType)
enum class EDASentenceActivityKind : uint8
{
	/** Hard work for the keepers (quarry, laundry, kitchens). Shortens the sentence. */
	Labour UMETA(DisplayName = "Labour"),
	/** Making things with what the cells allow (carving, mending, shivs later). */
	Craft UMETA(DisplayName = "Craft"),
	/** Dice and cards with the other prisoners. */
	Gambling UMETA(DisplayName = "Gambling"),
	/** Fights in the yard, for standing and wagers. */
	Fighting UMETA(DisplayName = "Fighting"),
	/** Moving goods past the guards. */
	Smuggling UMETA(DisplayName = "Smuggling"),
	/** Making friends who matter outside: the door into the underworld. */
	Contacts UMETA(DisplayName = "Contacts"),
};

/** How the law treats one kind of crime. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDACrimeKindRules
{
	GENERATED_BODY()

	FDACrimeKindRules() = default;
	FDACrimeKindRules(int32 InSeverity, float InBaseInfamy, float InSentenceMultiplier)
		: Severity(InSeverity), BaseInfamy(InBaseInfamy), SentenceMultiplier(InSentenceMultiplier)
	{
	}

	/** How serious, 0..10. At or past the rules' PrisonMinSeverity a locked-up sentence is served in prison, not jail. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Justice", meta = (ClampMin = "0", ClampMax = "10", UIMin = "0", UIMax = "10"))
	int32 Severity = 1;

	/**
	 * Infamy for one ordinary crime of this kind (magnitude 1), before town and season scaling. Kills don't use it:
	 * they keep the infamy rules' weaker-victim and zone numbers.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Justice", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float BaseInfamy = 10.f;

	/** Scales the time of a locked-up sentence whose worst crime is this kind. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Justice", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float SentenceMultiplier = 1.f;

	/** Largest magnitude one crime can claim (a theft of a fortune counts as this many ordinary thefts at most). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Justice", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float MaxMagnitude = 5.f;
};

/**
 * Something a prisoner can do while serving, defined as data so designers add more without code. The server times
 * it: a client only asks to start or stop, and every second spent at it in place (online, inside the right walls)
 * applies its numbers.
 */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDASentenceActivity
{
	GENERATED_BODY()

	/** Stable ID for saves and requests ("Jail_Labour"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Justice")
	FName Id;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Justice")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Justice")
	EDASentenceActivityKind Kind = EDASentenceActivityKind::Labour;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Justice")
	bool bAllowedInJail = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Justice")
	bool bAllowedInPrison = true;

	/**
	 * Extra sentence seconds taken off per second spent at it, on top of the second itself. 0.5 = an hour of labour
	 * serves an hour and a half. Capped for the whole sentence by MaxActivityReductionShare.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Justice", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float ExtraSecondsPerSecond = 0.f;

	/** Underworld standing earned per hour at it (contacts, favours owed, a name in the yard). Kept after release. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Justice", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float UnderworldPerHour = 0.f;

	/**
	 * The skill that makes someone better at this (and that it trains). The listed rates are an average hand's; a
	 * master does more and a novice less (FDAPrisonLabourRules). None = everyone the same, and it teaches nothing.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Activity")
	FName SkillId;

	bool IsAllowedIn(bool bPrison) const { return bPrison ? bAllowedInPrison : bAllowedInJail; }
};

/** How an escape attempt went. */
UENUM(BlueprintType)
enum class EDAEscapeResult : uint8
{
	/** Out: the sentence is over without clearing anything, and the break is a crime of its own. */
	Escaped,
	/** Caught: more time, and the attempt is a crime of its own. */
	Caught,
	/** Backed off before anyone saw: nothing gained, the guards a little warier. */
	Aborted,
	/** Not locked up (no sentence, or a hindered one), or not inside the walls. */
	NotServing,
	/** Asked again within seconds (spam guard), or a way out that isn't set up. */
	TooSoon,
};

/** The answer to a request to start or stop a sentence activity. */
UENUM(BlueprintType)
enum class EDASentenceActivityResult : uint8
{
	Success,
	/** Not serving a locked-up sentence (none, or a hindered one). */
	NotServing,
	/** No activity with that ID in the rules. */
	UnknownActivity,
	/** That activity isn't offered where they are held (prison-only things in a jail, say). */
	NotAllowedHere,
	NoAuthority,
};

/**
 * How crimes are classed and sentenced: jail for lesser crimes, prison for serious ones, and what prisoners can do
 * while they serve. Part of FDAInfamyRules (its Justice field), so one rules asset tunes all of the law.
 * Placeholder numbers until playtests.
 */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAJusticeRules
{
	GENERATED_BODY()

	FDAJusticeRules();

	/** How each kind of crime is treated. A kind missing here uses the Unknown entry, or built-in numbers without one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crimes")
	TMap<EDACrimeKind, FDACrimeKindRules> Crimes;

	/** Off = every locked-up sentence is jail, as before prisons existed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prison")
	bool bEnablePrison = true;

	/** A locked-up sentence is served in prison when its worst crime is at least this severe (5 = assault, by default). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prison", meta = (ClampMin = "0", ClampMax = "10", UIMin = "0", UIMax = "10"))
	int32 PrisonMinSeverity = 5;

	/** ...or when the infamy it clears is at least this much, whatever the crime (many small crimes add up). 0 = off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prison", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float PrisonMinInfamy = 300.f;

	/** Seconds online in prison per point of infamy (jail is FDAInfamyRules::JailSecondsPerInfamy). 18 = 100 infamy is 30 minutes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prison", meta = (ClampMin = "0.0", UIMin = "0.0", Units = "s"))
	float PrisonSecondsPerInfamy = 18.f;

	/** Shortest prison sentence, so prison is never quicker than jail. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prison", meta = (ClampMin = "0.0", UIMin = "0.0", Units = "s"))
	float MinPrisonSeconds = 30.f * 60.f;

	/** Longest prison sentence (jail keeps FDAInfamyRules::MaxSentenceSeconds). 0 = no cap. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prison", meta = (ClampMin = "0.0", UIMin = "0.0", Units = "s"))
	float MaxPrisonSeconds = 12.f * 3600.f;

	/** Off = crimes serious enough for prison can't be settled with a hindered sentence instead. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prison")
	bool bAllowHinderedForPrisonCrimes = false;

	// ---- Crimes in play ----

	/**
	 * Starting a fight with a player who isn't an outlaw is assault when it ends without a kill (the fight goes quiet
	 * for the infamy rules' AggressionExpirySeconds). A kill makes it murder instead. Needs self-defence on.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crimes in play")
	bool bAssaultEnabled = true;

	/** Off = attacking someone out in the wilds (full-loot zones) is no crime, like killing there; towns always count. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crimes in play")
	bool bAssaultInWilds = false;

	/**
	 * Taking from someone else's remains inside a town is theft (grave robbing where people can see). The victim, the
	 * killer's window and anyone on the victim's side are exempt. Out of town, remains are fair game as before.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crimes in play")
	bool bTheftFromRemainsInTown = true;

	// ---- What a record opens (quest and arc hooks) ----

	/** Known thefts (or underworld standing) at which fences start making offers. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arcs", meta = (ClampMin = "1", UIMin = "1"))
	int32 FenceOfferThefts = 2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arcs", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float FenceOfferStanding = 2.f;

	/** Underworld standing at which smugglers and gangs offer work. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arcs", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float UnderworldWorkStanding = 5.f;

	/** Known murders at which bounty hunters take an interest beyond posted bounties. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arcs", meta = (ClampMin = "1", UIMin = "1"))
	int32 BountyHunterMurders = 2;

	// ---- Life inside: contests and curves, not flat chances (see DAPrisonLife.h) ----

	/** Breaking out: by locks, wall, keys or force, against walls, guards and the prisoner's record. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escape")
	FDAEscapeRules Escape;

	/** The tables: skill, sleight, loaded dice and nerve against the table. Always a coin sink. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gambling")
	FDAGamblingRules Gambling;

	/** What an hour at an activity is worth: skill, fatigue, health, the guards' view, contacts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Activities")
	FDAPrisonLabourRules Labour;

	/** Most of a sentence that activities can take off, 0..1. 0.5 = at least half is always served in full. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Activities", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
	float MaxActivityReductionShare = 0.5f;

	/** What prisoners can do. Built-in: a few for jail, many more for prison. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Activities")
	TArray<FDASentenceActivity> Activities;

	/** The rules for Kind (its own entry, then Unknown's, then built-in numbers). */
	FDACrimeKindRules GetCrimeRules(EDACrimeKind Kind) const;
	int32 GetSeverity(EDACrimeKind Kind) const { return GetCrimeRules(Kind).Severity; }

	/** The more serious of two kinds (by severity; the later kind wins a tie). */
	EDACrimeKind Worse(EDACrimeKind A, EDACrimeKind B) const;

	const FDASentenceActivity* FindActivity(FName Id) const;

	/** False with a reason when the numbers can't work (duplicate or empty activity IDs, negative times). */
	bool Validate(FString& OutError) const;
};

/**
 * Doors a criminal record opens or closes: what quests, NPC offers and arcs can key off. Read with
 * FDACriminalHistory::GetArcHooks; UDAInfamySubsystem announces each newly opened one.
 */
UENUM(BlueprintType)
enum class EDAJusticeArcHook : uint8
{
	/** A known thief: fences will buy what honest shops won't. */
	FenceOffers UMETA(DisplayName = "Fence offers"),
	/** Served a jail term for theft or trespass: the wronged can be paid back (restitution). */
	Restitution UMETA(DisplayName = "Restitution"),
	/** Enough standing with the underworld: smugglers and gangs offer work. */
	UnderworldWork UMETA(DisplayName = "Underworld work"),
	/** A known killer: families of the dead may seek vengeance or blood-price. */
	VictimsFamilies UMETA(DisplayName = "Victims' families"),
	/** A repeat killer: bounty hunters take an interest beyond posted bounties. */
	BountyHunterInterest UMETA(DisplayName = "Bounty hunter interest"),
	/** Has served prison time: an ex-prisoner's welcome (contacts on the outside, suspicion everywhere). */
	ExPrisoner UMETA(DisplayName = "Ex-prisoner"),
	/** Broke out: hunted, and a legend among those still inside. */
	EscapedPrisoner UMETA(DisplayName = "Escaped prisoner"),
};

/**
 * Everything the law and the world remember about one player's crimes, kept for good: it is not forgotten when their
 * infamy reaches zero, because a town remembers the thief it locked up. NPC reactions, quests and character arcs read
 * it (GetKnownFor says what someone is known as). Server only, plain data, saved with the infamy ledger.
 */
struct DAGAMEPLAY_API FDACriminalHistory
{
	/** Crimes of each kind that reached the law (witnessed, reported or found out). */
	TMap<EDACrimeKind, int32> CrimesKnown;
	/** Locked-up sentences served to the end, by their worst crime. */
	TMap<EDACrimeKind, int32> SentencesServed;
	int32 JailTerms = 0;
	int32 PrisonTerms = 0;
	/** Online seconds spent serving locked-up sentences that ended. */
	float SecondsServed = 0.f;
	/** Standing with the underworld: contacts and favours made inside. Only grows for now. */
	float UnderworldStanding = 0.f;
	/** Jail and prison breaks that worked, and that were caught. */
	int32 Escapes = 0;
	int32 FailedEscapes = 0;

	bool IsEmpty() const
	{
		return CrimesKnown.Num() == 0 && SentencesServed.Num() == 0 && JailTerms == 0 && PrisonTerms == 0 && UnderworldStanding <= 0.f
			&& Escapes == 0 && FailedEscapes == 0;
	}

	int32 CountKnown(EDACrimeKind Kind) const;
	int32 CountServed(EDACrimeKind Kind) const;

	/**
	 * What this person is known for: the kind with the most weight, where a served sentence counts twice a known crime
	 * and each counts its severity (one murder outweighs a few thefts). Unknown when there is nothing to know.
	 */
	EDACrimeKind GetKnownFor(const FDAJusticeRules& Rules) const;

	/** The arc hooks this record opens now, in enum order. */
	TArray<EDAJusticeArcHook> GetArcHooks(const FDAJusticeRules& Rules) const;
};

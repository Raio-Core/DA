// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "Season/DASeasonRules.h"
#include "Zones/DAZoneRiskTypes.h"
#include "Infamy/DAPowerRating.h"
#include "Infamy/DAJusticeTypes.h"
#include "Infamy/DAJusticeOptions.h"
#include "DAInfamyTypes.generated.h"

class APlayerState;

/**
 * Stable identity of a player for server-side records (infamy, bounties, later persistence).
 * Built from the online unique net ID, so it is the same across sessions and characters on one account.
 * Never built from anything a client sends.
 */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAPlayerKey
{
	GENERATED_BODY()

	FDAPlayerKey() = default;
	explicit FDAPlayerKey(const FString& InId) : Id(InId) {}

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Player")
	FString Id;

	bool IsValid() const { return !Id.IsEmpty(); }
	const FString& ToString() const { return Id; }

	bool operator==(const FDAPlayerKey& Other) const { return Id.Equals(Other.Id, ESearchCase::CaseSensitive); }
	bool operator!=(const FDAPlayerKey& Other) const { return !(*this == Other); }
	friend uint32 GetTypeHash(const FDAPlayerKey& Key) { return GetTypeHash(Key.Id); }

	/**
	 * The key for a connected player: the unique net ID when there is one. Without one (offline PIE with no online
	 * subsystem) it falls back to "Session:<PlayerId>", which is NOT stable across sessions; bOutIsStable says which.
	 */
	static FDAPlayerKey FromPlayerState(const APlayerState* PlayerState, bool* bOutIsStable = nullptr);
};

/**
 * How infamous a player is, as everyone else sees it. This is all clients get: raw infamy stays on the server.
 * Order matters: a higher value is worse.
 */
UENUM(BlueprintType)
enum class EDAInfamyTier : uint8
{
	Clean UMETA(DisplayName = "Clean"),
	Wanted UMETA(DisplayName = "Wanted"),
	Notorious UMETA(DisplayName = "Notorious"),
	Infamous UMETA(DisplayName = "Infamous"),
};

/** Infamy tuning for kills in one zone tier. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAInfamyZoneRules
{
	GENERATED_BODY()

	FDAInfamyZoneRules() = default;
	FDAInfamyZoneRules(float InGapGainMultiplier, float InFlatInfamyPerKill)
		: GapGainMultiplier(InGapGainMultiplier), FlatInfamyPerKill(InFlatInfamyPerKill)
	{
	}

	/** Scales the infamy from killing a meaningfully weaker player here. 0 = preying on the weak is expected here. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infamy", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float GapGainMultiplier = 1.f;

	/** Infamy for any player kill here, weaker victim or not. Use it to make killing illegal (the heartland). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infamy", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float FlatInfamyPerKill = 0.f;
};

/** How a faction lets an outlaw settle their infamy, besides waiting it out or being hunted. */
UENUM(BlueprintType)
enum class EDARedemptionPath : uint8
{
	/** No way but time and bounties. */
	None UMETA(DisplayName = "None"),
	/** Pay a fine to the crown; the coins leave the economy (the Hearthcrown). */
	Fine UMETA(DisplayName = "Crown fine"),
	/** Pay blood-price to your victims, split between them (the Barrow Clans). */
	BloodPrice UMETA(DisplayName = "Blood-price"),
	/** Work it off with labour for the order (the Order of the Ashen Bell). */
	Penance UMETA(DisplayName = "Penance labour"),
};

/**
 * A sentence an outlaw can serve instead of paying. Only the time spent online counts, whatever the kind. Asking to be
 * locked up (Jail or Prison) gets whichever the crimes call for: jail for lesser crimes, prison for serious ones
 * (FDAJusticeRules).
 */
UENUM(BlueprintType)
enum class EDASentenceKind : uint8
{
	/** Locked up for lesser crimes: stay inside a town of that faction's land; time away from it doesn't count. Short. */
	Jail UMETA(DisplayName = "Jail"),
	/** Go anywhere, but with less stamina and slower stamina recovery. Longer. Not offered for prison crimes by default. */
	Hindered UMETA(DisplayName = "Hindered"),
	/**
	 * Locked up for serious crimes: longer, with far more to do inside, and the way into the underworld. Served in the
	 * same place as jail until prison sites exist (inside a town of that land).
	 */
	Prison UMETA(DisplayName = "Prison"),
};

/** The answer to a request to settle infamy. */
UENUM(BlueprintType)
enum class EDARedemptionResult : uint8
{
	Success,
	/** Settling happens in a town; this player isn't standing in one. */
	NotInTown,
	/** This town's faction takes no payment (no path, or penance only). */
	WrongPath,
	/** No infamy earned in this faction's land to settle. */
	NothingToSettle,
	/** Already serving a sentence; finish it first. */
	AlreadySentenced,
	/** Not enough coins for even one point of infamy, or the coins couldn't be taken. */
	NotEnoughCoins,
	NoAuthority,
	/** These crimes call for prison: a hindered sentence isn't offered for them. */
	TooSeriousForHindered,
};

/**
 * Where a kill happened, as the law sees it: whose land, and how close to people. Filled on the server by whoever
 * installs UDAInfamySubsystem's law location query (the settlements do). The defaults mean "no one's land, not a town",
 * which is also what a server without settlements gets.
 */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDALawContext
{
	GENERATED_BODY()

	/** Region whose people would hear of it (the nearest settlement's region). None out in lawless country. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Law")
	FName Region;

	/**
	 * Faction ID holding that land, as settlements spell it (Faction_EmberCrown = the Hearthcrown, Faction_Wyrdkin =
	 * the Barrow Clans, Faction_GreyCloister = the Order of the Ashen Bell). None when no one holds it.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Law")
	FName Jurisdiction;

	/** Inside a settlement: someone always sees, so the crime is known at once, and it costs more. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Law")
	bool bInTown = false;

	/** Inside a settlement on its market day: costs the most. Only counts together with bInTown. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Law")
	bool bMarketDay = false;
};

/**
 * All infamy and bounty tuning, as plain data so the rules can be tested without a world.
 * Placeholder numbers until playtests. Coins are whole coins (int64), the same unit the regional markets use.
 */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAInfamyRules
{
	GENERATED_BODY()

	FDAInfamyRules();

	// ---- Gain ----

	/** Infamy for killing a victim who is just past the "meaningfully weaker" line, before zone and season scaling. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gain", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float BaseInfamyPerKill = 40.f;

	/**
	 * Relative gap = (killer power - victim power) / victim power. A victim counts as meaningfully weaker from this
	 * relative gap up (0.25 = the killer was at least 25% stronger).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gain", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float MinRelativeGap = 0.25f;

	/** The absolute gap must also be at least this, so tiny ratings at the start of the game don't trip the rule. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gain", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float MinAbsoluteGap = 1.f;

	/** Relative gap at which the gain reaches MaxGapMultiplier. Between MinRelativeGap and this it scales linearly. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gain", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float FullRelativeGap = 1.f;

	/** Gain multiplier at FullRelativeGap and beyond. 1 = the size of the gap doesn't matter once it counts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gain", meta = (ClampMin = "1.0", UIMin = "1.0"))
	float MaxGapMultiplier = 3.f;

	/** Victim power below this is treated as this when working out the relative gap (no divide by zero). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gain", meta = (ClampMin = "0.01", UIMin = "0.01"))
	float MinVictimPowerForRatio = 1.f;

	/** Heartland: preying on the weak counts double, and any kill there is a crime. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gain")
	FDAInfamyZoneRules SafeZone;

	/** Borderland: the normal rate. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gain")
	FDAInfamyZoneRules PartialZone;

	/** Wilds: risk is expected, so no infamy by default. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gain")
	FDAInfamyZoneRules FullZone;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gain", meta = (ClampMin = "1.0", UIMin = "1.0"))
	float MaxInfamy = 1000.f;

	// ---- Tiers ----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tiers", meta = (ClampMin = "0.01", UIMin = "0.01"))
	float WantedThreshold = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tiers", meta = (ClampMin = "0.01", UIMin = "0.01"))
	float NotoriousThreshold = 300.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tiers", meta = (ClampMin = "0.01", UIMin = "0.01"))
	float InfamousThreshold = 600.f;

	// ---- Decay ----

	/** Infamy lost per hour once decay starts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Decay", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float DecayPerHour = 20.f;

	/** Seconds after the last infamy gain before decay starts. Counts only time that decays (online time by default). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Decay", meta = (ClampMin = "0.0", UIMin = "0.0", Units = "s"))
	float DecayDelaySeconds = 1800.f;

	/** Off by default: logging out must not be a way to wait out infamy. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Decay")
	bool bDecayWhileOffline = false;

	// ---- Automatic bounties ----

	/** Coins minted for whoever claims an automatic bounty posted at each tier. Coins enter the economy here. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bounties", meta = (ClampMin = "0", UIMin = "0"))
	int64 WantedBountyReward = 50;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bounties", meta = (ClampMin = "0", UIMin = "0"))
	int64 NotoriousBountyReward = 150;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bounties", meta = (ClampMin = "0", UIMin = "0"))
	int64 InfamousBountyReward = 400;

	/**
	 * The minted reward is scaled by distinct recent victims / this, up to 1. Infamy pumped on one alt then only
	 * mints a third of the reward (with 3). 0 or 1 = no scaling.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bounties", meta = (ClampMin = "0", UIMin = "0"))
	int32 DistinctVictimsForFullReward = 3;

	/** When an automatic bounty is claimed, this share of the target's coins (basis points) goes to the hunter too. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bounties", meta = (ClampMin = "0", ClampMax = "10000", UIMin = "0", UIMax = "10000"))
	int32 TargetForfeitBasisPoints = 1000;

	/** The automatic bounty is withdrawn when infamy decays below this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bounties", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float BountyClearInfamy = 50.f;

	/** Share of the target's infamy removed when any bounty on them is claimed (they paid for it). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bounties", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
	float ClaimInfamyReductionShare = 0.5f;

	// ---- Player-funded bounties ----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player Bounties", meta = (ClampMin = "1", UIMin = "1"))
	int64 MinPlayerBounty = 10;

	/** Seconds a player-funded bounty stays up before the funder is refunded. 0 = until claimed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player Bounties", meta = (ClampMin = "0.0", UIMin = "0.0", Units = "s"))
	float PlayerBountyDurationSeconds = 7.f * 24.f * 3600.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player Bounties", meta = (ClampMin = "1", UIMin = "1"))
	int32 MaxActiveBountiesPerFunder = 5;

	// ---- Anti-abuse ----

	/** Window for counting repeat kills of the same victim by the same killer. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anti-abuse", meta = (ClampMin = "0.0", UIMin = "0.0", Units = "s"))
	float RepeatKillWindowSeconds = 600.f;

	/** How many kills of one victim inside the window can claim bounties. Later kills in the window claim nothing. 0 = no limit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anti-abuse", meta = (ClampMin = "0", UIMin = "0"))
	int32 RepeatKillLimit = 1;

	/** After a hunter claims on a target, that hunter can't claim on that target again for this long. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anti-abuse", meta = (ClampMin = "0.0", UIMin = "0.0", Units = "s"))
	float ClaimCooldownSeconds = 1800.f;

	// ---- Self-defence ----

	/**
	 * How long a fight remembers who started it, counted from the last hit between the two players. The first player
	 * to land a hostile hit is the aggressor; hitting back doesn't change that. Killing the aggressor inside this
	 * window gives no infamy, however weak they were. 0 turns self-defence off.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Self-defence", meta = (ClampMin = "0.0", UIMin = "0.0", Units = "s"))
	float AggressionExpirySeconds = 300.f;

	// ---- Power rating ----

	/**
	 * How gear and combat skill combine into the killer and victim power on death events (the gap above reads it).
	 * Combat skill counts by default, so a veteran in cheap gear still rates as a veteran.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Power")
	FDAPowerRatingRules PowerRating;

	// ---- Law: witnesses and towns ----

	/**
	 * Outside towns, a kill nobody saw gives no infamy until word of it reaches the law: a witness tells enough people,
	 * the victim reports it in a town of that region, or someone else finds the remains. Only applies while a witness
	 * source is installed (the NPC simulation); without one every kill counts as seen, as before.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Law")
	bool bRequireWitnesses = true;

	/**
	 * NPCs of the region who must believe the killing before the law acts on it. Witnesses count. 1 = one witness is
	 * enough at once; 2 = a lone witness has to tell someone first (the next gossip round).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Law", meta = (ClampMin = "1", UIMin = "1"))
	int32 BelieversToReport = 2;

	/** Weakest NPC memory of the killing that still counts as believing it, 0..1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Law", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
	float MinRumourConfidence = 0.25f;

	/** Seconds an unreported crime stays reportable. After that the trail is cold and it never counts. 0 = forever. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Law", meta = (ClampMin = "0.0", UIMin = "0.0", Units = "s"))
	float UnreportedCrimeExpirySeconds = 7200.f;

	/** Share of the crime's infamy given when the victim (or their party or guild) reports it in town: their word alone. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Law", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
	float VictimReportShare = 0.5f;

	/** Share of the crime's infamy given when someone else finds the remains (the body is the evidence). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Law", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
	float DiscoveryReportShare = 0.75f;

	/** Most unreported crimes kept server-wide; the oldest go first past this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Law", meta = (ClampMin = "1", UIMin = "1"))
	int32 MaxPendingCrimes = 10000;

	/** Extra infamy for any player kill inside a town, weaker victim or not (before the town multipliers). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Law", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float TownFlatInfamyPerKill = 15.f;

	/** Scales all infamy from a kill inside a town. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Law", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float TownInfamyMultiplier = 1.5f;

	/** Scales all infamy from a kill inside a town on its market day (instead of TownInfamyMultiplier). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Law", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float MarketDayInfamyMultiplier = 2.f;

	// ---- Redemption: settling up with the local faction ----

	/**
	 * How each faction (by settlement faction ID) lets an outlaw settle up in its towns. Built-in: the Hearthcrown
	 * (Faction_EmberCrown) fines, the Barrow Clans (Faction_Wyrdkin) take blood-price, the Order of the Ashen Bell
	 * (Faction_GreyCloister) sets penance labour. Factions not listed use DefaultRedemption.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Redemption")
	TMap<FName, EDARedemptionPath> FactionRedemption;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Redemption")
	EDARedemptionPath DefaultRedemption = EDARedemptionPath::Fine;

	/** Coins per point of infamy cleared by a crown fine. The coins are destroyed (a sink). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Redemption", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float FineCoinsPerInfamy = 2.f;

	/** Coins per point of infamy cleared by blood-price, split between the outlaw's recent victims. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Redemption", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float BloodPriceCoinsPerInfamy = 3.f;

	/** Infamy one unit of penance labour clears. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Redemption", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float PenanceInfamyPerUnit = 10.f;

	/** Seconds online in jail (inside a town of that land) per point of infamy: 100 infamy = 10 minutes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Redemption|Sentence", meta = (ClampMin = "0.0", UIMin = "0.0", Units = "s"))
	float JailSecondsPerInfamy = 6.f;

	/** Seconds online with hindered stats per point of infamy: 100 infamy = 50 minutes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Redemption|Sentence", meta = (ClampMin = "0.0", UIMin = "0.0", Units = "s"))
	float HinderedSecondsPerInfamy = 30.f;

	/** Longest sentence of either kind, so a huge record doesn't mean days. 0 = no cap. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Redemption|Sentence", meta = (ClampMin = "0.0", UIMin = "0.0", Units = "s"))
	float MaxSentenceSeconds = 4.f * 3600.f;

	/** While hindered, max stamina is multiplied by this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Redemption|Sentence", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
	float HinderedMaxStaminaScale = 0.75f;

	/** While hindered, stamina recovery is multiplied by this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Redemption|Sentence", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
	float HinderedStaminaRegenScale = 0.5f;

	/** Factions that shut their gates on outlaws at LockoutTier or worse (built-in: the Hearthcrown). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Redemption")
	TArray<FName> LockoutFactions;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Redemption")
	EDAInfamyTier LockoutTier = EDAInfamyTier::Notorious;

	// ---- Justice: kinds of crime, jail and prison ----

	/** How crimes are classed (theft, assault, murder), when a locked-up sentence is prison, and what prisoners can do. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Justice")
	FDAJusticeRules Justice;

	/** Where jails and prisons are (placed sites), and where to hold someone when none fits. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Justice|Options")
	FDAPrisonSiteRules PrisonSites;

	/** What keepers do with prisoners' gear: policies, and which land uses which. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Justice|Options")
	FDAGearRules Gear;

	/** When the law arrests instead of killing, bounty terms, surrender and resisting arrest, per land. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Justice|Options")
	FDAArrestRules Arrest;

	// ---- Helpers ----

	const FDAInfamyZoneRules& GetZoneRules(EDAZoneRiskTier Tier) const;

	/** Infamy at which Tier starts. 0 for Clean. */
	float GetThreshold(EDAInfamyTier Tier) const;

	/** The tier an infamy value falls in. */
	EDAInfamyTier GetTierFor(float Infamy) const;

	/** Coins minted for an automatic bounty posted at Tier, before season and distinct-victim scaling. 0 for Clean. */
	int64 GetSystemBountyReward(EDAInfamyTier Tier) const;

	/** False with a reason when the numbers can't work (thresholds out of order, clear level above Wanted). */
	bool Validate(FString& OutError) const;
};

/**
 * The current season's PvP rule, as numbers the infamy rules read. One season rule is active at a time; the
 * neutral defaults change nothing. Examples: "Blood Moon" (borderland infamy x2), "Truce" (no decay, x0),
 * "Outlaw Wilds" (a flat 20 infamy per kill in the wilds).
 */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAPvPSeasonModifiers
{
	GENERATED_BODY()

	/** Stable ID for logs and saves ("S1_BloodMoon"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Season")
	FName SeasonId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Season")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Season", meta = (MultiLine = "true"))
	FText Description;

	/** Scales all infamy gained. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infamy", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float InfamyGainMultiplier = 1.f;

	/** Scale the weaker-victim gain per zone tier, on top of the base zone rules. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infamy", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float SafeZoneGapMultiplier = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infamy", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float PartialZoneGapMultiplier = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infamy", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float FullZoneGapMultiplier = 1.f;

	/** Extra flat infamy per player kill in each zone tier, weaker victim or not. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infamy", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float SafeZoneFlatBonus = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infamy", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float PartialZoneFlatBonus = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infamy", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float FullZoneFlatBonus = 0.f;

	/** Scales decay speed. 0 = infamy doesn't decay this season. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infamy", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float DecayMultiplier = 1.f;

	/** Scales minted rewards on automatic bounties. Player-funded bounties pay what was put in. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bounties", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float BountyRewardMultiplier = 1.f;

	/** Free-form tags other systems can read for the same season rule (UI banners, zone events). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Season")
	FGameplayTagContainer RuleTags;

	float GetZoneGapMultiplier(EDAZoneRiskTier Tier) const;
	float GetZoneFlatBonus(EDAZoneRiskTier Tier) const;
};

/** Infamy and bounty tuning designers edit. */
UCLASS(BlueprintType, Const)
class DAGAMEPLAY_API UDAInfamyRulesAsset : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Infamy", meta = (ShowOnlyInnerProperties))
	FDAInfamyRules Rules;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};

/**
 * One season's PvP rule. UDASeasonSubsystem switches it on the season calendar (UDASeasonCalendar); without a
 * calendar, UDAInfamySubsystem's SeasonRule config still applies to infamy alone.
 */
UCLASS(BlueprintType, Const)
class DAGAMEPLAY_API UDAPvPSeasonRule : public UDataAsset
{
	GENERATED_BODY()

public:
	/** Infamy and bounty numbers. SeasonId and DisplayName here name the rule ("S1_BloodMoon", "Blood Moon"). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Season", meta = (ShowOnlyInnerProperties))
	FDAPvPSeasonModifiers Modifiers;

	/** Death-loot changes this season (borderland shares, loot windows). Neutral by default. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Season|Loot")
	FDASeasonLootModifiers Loot;

	/** Player-versus-player damage this season, by zone tier. Neutral by default. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Season|Damage")
	FDASeasonDamageModifiers Damage;
};

/** Server record of one player's infamy. Plain data; kept by FDAInfamyLedger. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAInfamyRecord
{
	GENERATED_BODY()

	/** Most distinct victims a record remembers for reward scaling. */
	static constexpr int32 MaxRecentVictims = 8;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Infamy")
	float Infamy = 0.f;

	/** Decaying seconds left before decay starts. Set by every gain. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Infamy")
	float SecondsUntilDecay = 0.f;

	/**
	 * Highest tier an automatic bounty was posted for since infamy was last low. A new automatic bounty is posted
	 * only when the tier climbs past this, so one crossing posts one bounty.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Infamy")
	EDAInfamyTier BountyTier = EDAInfamyTier::Clean;

	/** Distinct victims whose deaths gave infamy, newest last. Cleared when infamy reaches zero. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Infamy")
	TArray<FDAPlayerKey> RecentVictims;

	/**
	 * How much of Infamy was earned in each faction's land (by settlement faction ID; None = no one's land, and
	 * everything from saves made before lands were kept). A faction settles only its own share. Shrinks in proportion
	 * whenever Infamy goes down for any other reason (decay, a claimed bounty), so the shares never add up to more.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Infamy")
	TMap<FName, float> InfamyByLand;

	/**
	 * The most serious kind of crime behind each land's share in InfamyByLand. Decides jail or prison and what the
	 * sentence is for. A land missing here (saves from before kinds were kept) counts as Unknown. Pruned with the lands.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Infamy")
	TMap<FName, EDACrimeKind> WorstCrimeByLand;

	void NoteVictim(const FDAPlayerKey& Victim);

	/** The worst crime behind the infamy still owed in Land; Unknown when none is owed or it wasn't kept. */
	EDACrimeKind GetWorstCrimeInLand(FName Land) const;

	/** A crime of Kind added infamy in Land: keep it if it is the worst there so far. */
	void NoteCrimeInLand(FName Land, EDACrimeKind Kind, const FDAJusticeRules& Justice);

	/** Forget crime kinds for lands that no longer have a share. */
	void PruneCrimeKinds();

	/** Infamy earned in Land that is still on the record (never more than Infamy). */
	float GetInfamyInLand(FName Land) const;

	/** Infamy went from OldInfamy to Infamy for a reason that isn't tied to one land: scale every share to match. */
	void ScaleLandsFrom(float OldInfamy);
};

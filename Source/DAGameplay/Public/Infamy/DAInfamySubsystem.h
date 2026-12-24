// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "Infamy/DABountyPayouts.h"
#include "GameplayEffectTypes.h"
#include "Infamy/DAInfamyLedger.h"
#include "Subsystems/WorldSubsystem.h"
#include "DAInfamySubsystem.generated.h"

class ADAPlayerState;
class UAbilitySystemComponent;
class APlayerState;
struct FDAPlayerDeathEvent;

/** Answers "was this kill part of a sanctioned war at this spot?" (a guild siege). May be empty. */
using FDASanctionedKillQuery = TFunction<bool(const FDAPlayerKey& Killer, const FDAPlayerKey& Victim, const FVector& Location)>;

/** How a player could settle up where they stand, for the infamy they earned in that faction's land. */
struct FDARedemptionQuote
{
	/** Infamy earned in this faction's land, which is all that can be settled here. */
	float Infamy = 0.f;
	/** Coins a fine or blood-price would cost to clear it all; 0 for other paths. */
	int64 CoinsToClearAll = 0;
	/** Seconds online each kind of sentence would take, at the plain rate (no crime multiplier). */
	float JailSeconds = 0.f;
	float HinderedSeconds = 0.f;
	/** The worst crime behind that infamy. */
	EDACrimeKind Crime = EDACrimeKind::Unknown;
	/** Where asking to be locked up would put them (jail or prison), and for how long. */
	EDASentenceKind LockedUpKind = EDASentenceKind::Jail;
	float LockedUpSeconds = 0.f;
	/** False when these crimes are too serious for a hindered sentence. */
	bool bHinderedAllowed = true;
};

/**
 * A crime the law now knows of (seen at the time, reported or found out), of any kind. Everything that reacts to what
 * kind of crime it was listens for this: NPC memory and rumour, faction standing, quests and character arcs.
 */
struct FDAKnownCrime
{
	FDAPlayerKey Offender;
	/** Empty when the victim was an NPC or no one in particular. */
	FDAPlayerKey Victim;
	EDACrimeKind Kind = EDACrimeKind::Unknown;
	FDALawContext Law;
	float Infamy = 0.f;
	/** How the law heard: Witnessed for crimes seen at the time. */
	EDACrimeReportSource Source = EDACrimeReportSource::Witnessed;
	/** The offender, when they are online (faction standing and quests need the player state). */
	TWeakObjectPtr<const APlayerState> OffenderState;
	/** Where it happened, when known (zero for crimes reported later). */
	FVector Location = FVector::ZeroVector;
};

/** A sentence starting or ending, with who and where, for the world to react to. */
struct FDASentenceNews
{
	FDASentence Sentence;
	TWeakObjectPtr<const APlayerState> Player;
	/** Where they stood: the town that locked them up, or where they were released. */
	FDALawContext Law;
	FVector Location = FVector::ZeroVector;
};

/** Answers "whose land is this spot, and is it in a town on market day?" (the settlements). May be empty. */
using FDALawLocationQuery = TFunction<FDALawContext(const FVector& Location)>;

/** One crime for the witness source to look at: a player kill, or any other crime (Kind). Killer is the offender. */
struct FDACrimeWitnessRequest
{
	const ADAPlayerState* Killer = nullptr;
	/** The player wronged; null when it was an NPC (VictimNpcId) or no one in particular. */
	const ADAPlayerState* Victim = nullptr;
	EDACrimeKind Kind = EDACrimeKind::Murder;
	/** The NPC wronged, as the simulation's id; 0 when none. */
	int64 VictimNpcId = 0;
	FVector Location = FVector::ZeroVector;
	FDALawContext Law;
	/** Weakest memory that counts as believing it (FDAInfamyRules::MinRumourConfidence). */
	float MinConfidence = 0.f;
};

/** What the witness source saw of one kill. */
struct FDACrimeWitnessReport
{
	/** False when the source isn't running: the kill then counts as seen, as it always did. */
	bool bAvailable = false;
	/** People of the region who believe the killing right now (the witnesses). */
	int32 Believers = 0;
	/** Opaque handles kept on a pending crime so rumour can be checked later (the NPC fact and the killer's person). */
	int64 FactId = 0;
	int64 KillerPersonId = 0;
};

/**
 * The witness source (the NPC simulation): records a player kill where NPCs could see it and says how many believe it.
 * May be empty, and then every kill counts as seen.
 */
using FDACrimeWitnessQuery = TFunction<FDACrimeWitnessReport(const FDACrimeWitnessRequest& Request)>;

/** How many people of the crime's region believe a pending crime now (rumour). May be empty. */
using FDACrimeRumourQuery = TFunction<int32(const FDAPendingCrime& Crime, float MinConfidence)>;
/** What the surroundings of a prisoner are like (light, weather, NPC guards and other people near). */
using FDAPrisonSceneQuery = TFunction<FDAPrisonScene(const APlayerState* Prisoner)>;

DECLARE_MULTICAST_DELEGATE_TwoParams(FDAOnBountyClaimedNative, const FDABountyClaim& /*Claim*/, int64 /*TotalCoinsPaid*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FDAOnBountyPostedNative, const FDABounty& /*Bounty*/);
DECLARE_MULTICAST_DELEGATE_ThreeParams(FDAOnInfamyTierChangedNative, const FDAPlayerKey& /*Player*/, EDAInfamyTier /*OldTier*/, EDAInfamyTier /*NewTier*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FDAOnCrimeReportedNative, const FDACrimeReportResult& /*Report*/);
/**
 * A player kill that earned infamy just happened. bKnown says whether the law knows already; if not, the infamy waits as a
 * pending crime and OnCrimeReportedNative fires if word ever gets out.
 */
DECLARE_MULTICAST_DELEGATE_ThreeParams(FDAOnCrimeCommittedNative, const FDAPlayerKey& /*Killer*/, const FDALawContext& /*Law*/, bool /*bKnown*/);
/** A player killed another inside a town: the hook for guards turning on the killer. */
DECLARE_MULTICAST_DELEGATE_ThreeParams(FDAOnTownCrimeNative, const FDAPlayerKey& /*Killer*/, const FDALawContext& /*Law*/, const FVector& /*Location*/);
/** A crime of any kind reached the law. The hook for world reactions by crime type (see FDAKnownCrime). */
DECLARE_MULTICAST_DELEGATE_OneParam(FDAOnCrimeKnownNative, const FDAKnownCrime& /*Crime*/);
/** A sentence began: Sentence.Kind says jail, prison or hindered, Sentence.Crime what for. Guards, gossip and quests listen. */
DECLARE_MULTICAST_DELEGATE_OneParam(FDAOnSentenceStartedNative, const FDASentenceNews& /*News*/);
/** A sentence was served to the end. History already includes it (release quests, underworld contacts, arcs). */
DECLARE_MULTICAST_DELEGATE_TwoParams(FDAOnSentenceEndedNative, const FDASentenceNews& /*News*/, const FDACriminalHistory& /*History*/);
/** A prisoner broke out (the sentence as it was, and where). Bounty hunters, guards and rumour listen. */
DECLARE_MULTICAST_DELEGATE_OneParam(FDAOnEscapedNative, const FDASentenceNews& /*News*/);
/** Someone was arrested (by a player hunter, or a guard when Arrester is null) and their sentence began. */
DECLARE_MULTICAST_DELEGATE_ThreeParams(FDAOnArrestedNative, const FDASentenceNews& /*News*/, const APlayerState* /*Arrester*/, bool /*bSurrendered*/);
/** Keepers sold off an unclaimed locker: Land's treasury (or the market) can take its stacks' worth. */
DECLARE_MULTICAST_DELEGATE_OneParam(FDAOnLockerAuctionedNative, const FDAGearLocker& /*Locker*/);
/** A player's record newly opened an arc hook (fence offers, victims' families...). Quests and NPC offers listen. */
DECLARE_MULTICAST_DELEGATE_ThreeParams(FDAOnArcHookOpenedNative, const FDAPlayerKey& /*Player*/, EDAJusticeArcHook /*Hook*/, const APlayerState* /*PlayerState*/);

/**
 * Infamy and bounties for one world, on the server only.
 *
 * Listens to UDAZoneRiskSubsystem's death event: every player kill goes through FDAInfamyLedger, which gives the
 * killer infamy for preying on a meaningfully weaker player (scaled by zone tier, town and the season rule), posts
 * automatic bounties as infamy crosses tiers and claims bounties when an eligible hunter kills the target. Coins move
 * only through an IDABountyCoinBank set by the economy; until one is set, rewards are kept owed and paid later.
 * Clients only ever see each player's tier and bounty flag, through UDAInfamyComponent.
 *
 * Law: with a witness source set (the NPC simulation), a kill outside a town that not enough people saw gives its
 * infamy only once word reaches the law (rumour, the victim's report in town, or someone finding the remains), and
 * not at all if nobody tells before the trail goes cold. Towns (from the law location source) always see, and a kill
 * there costs more, most on market day.
 *
 * Config (DefaultGame.ini):
 *   [/Script/DAGameplay.DAInfamySubsystem]
 *   RulesAsset=/Game/DarkAge/Infamy/DA_InfamyRules.DA_InfamyRules
 *   SeasonRule=/Game/DarkAge/Infamy/Seasons/DA_Season_S1.DA_Season_S1
 */
UCLASS(Config = Game)
class DAGAMEPLAY_API UDAInfamySubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDAInfamySubsystem* Get(const UObject* WorldContextObject);

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	// ---- Reads (server) ----

	const FDAInfamyRules& GetRules() const { return Rules; }
	const FDAPvPSeasonModifiers& GetSeasonModifiers() const { return Season; }

	/** The whole state, for persistence and admin tools. */
	const FDAInfamyLedger& GetLedger() const { return Ledger; }

	/** Bounty payments the bank couldn't take yet, kept owed and retried every tick. Saved with the ledger. */
	const FDABountyPayouts& GetPayouts() const { return Payouts; }

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Infamy")
	float GetInfamy(const APlayerState* Player) const;

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Infamy")
	EDAInfamyTier GetInfamyTier(const APlayerState* Player) const;

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Infamy")
	TArray<FDABounty> GetBountiesOn(const APlayerState* Player) const;

	// ---- Changes (server) ----

	/**
	 * Server: Funder puts Coins on Target's head. Coins are escrowed through the coin bank first and the bounty goes
	 * up only if that worked. Clients reach it only through UDAInfamyComponent::RequestPostBounty, which rate-limits and passes intent only.
	 */
	EDAPostBountyResult PostPlayerBounty(ADAPlayerState* Funder, const FDAPlayerKey& Target, int64 Coins);

	/** Server: switch the season rule (the season rotation calls this). Null goes back to neutral. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Infamy")
	void SetSeasonRule(const UDAPvPSeasonRule* NewRule);

	/** Server, C++: where bounty coins come from and go to. Pays anything owed right away. */
	void SetCoinBank(TSharedPtr<IDABountyCoinBank> InBank);

	/** Server, C++: alt and guildmate detection. Empty means no two players count as associated. */
	void SetAssociationProvider(FDAPlayerAssociationQuery InProvider) { AssociationProvider = MoveTemp(InProvider); }

	/**
	 * Server, C++: another association source beside the main one (parties), filed by name so systems don't replace
	 * each other. Two players count as associated when any source says so. An empty query removes that source.
	 */
	void SetExtraAssociationProvider(FName Source, FDAPlayerAssociationQuery InProvider);

	/** Server, C++: siege detection. A kill it approves gives no infamy (bounties can still be claimed). Empty means none. */
	void SetSanctionedKillProvider(FDASanctionedKillQuery InProvider) { SanctionedKillProvider = MoveTemp(InProvider); }

	/** Server, C++: whose land a spot is, and whether it is in a town (on market day). Empty means no law and no towns. */
	void SetLawLocationProvider(FDALawLocationQuery InProvider) { LawLocationProvider = MoveTemp(InProvider); }

	/**
	 * Server, C++: who saw a kill (the NPC simulation), and how far word of it has spread since. With no witness source,
	 * every kill counts as seen.
	 */
	/** Installed by the NPC simulation: light, weather and NPC guards around a prisoner. Unset = broad day, no guards. */
	void SetPrisonSceneProvider(FDAPrisonSceneQuery InScene) { PrisonSceneProvider = MoveTemp(InScene); }

	/** The scene around Prisoner: the provider's, plus other locked-up players near (server only). */
	FDAPrisonScene GetPrisonScene(const APlayerState* Prisoner) const;

	void SetCrimeWitnessProviders(FDACrimeWitnessQuery InWitnesses, FDACrimeRumourQuery InRumour)
	{
		WitnessProvider = MoveTemp(InWitnesses);
		RumourProvider = MoveTemp(InRumour);
	}

	/** The law at Location (whose land, town, market day), or no law when no provider is set. */
	FDALawContext GetLawAt(const FVector& Location) const;

	/**
	 * Server: Reporter tells the law about kills nobody reported: crimes against them or their party or guild, reported
	 * in a town (their body must stand in one) of the region where it happened. Each gives VictimReportShare of its
	 * infamy. Returns how many were reported. Clients reach it only through UDAInfamyComponent::RequestReportCrimes.
	 */
	int32 ReportCrimesAsVictim(ADAPlayerState* Reporter);

	/**
	 * Server: Finder came upon Victim's remains (looted their loot container). Unreported kills of Victim become known
	 * at DiscoveryReportShare, unless Finder is the killer or on the killer's side. Returns how many.
	 */
	int32 ReportRemainsFound(const APlayerState* Finder, const APlayerState* Victim);

	/**
	 * Server: the law forgives Player ForgivenShare (0..1) of their infamy, and their automatic bounty with it when little
	 * enough is left. Player-funded bounties stay up. The caller has already taken whatever it cost. Returns the infamy forgiven.
	 */
	float Pardon(const APlayerState* Player, float ForgivenShare);
	// ---- Redemption (server) ----

	/**
	 * Server: how this player could settle up where they stand: the local faction's path (none outside towns, or the
	 * default path anywhere on a server with no towns) and, for the infamy they earned in that faction's land only,
	 * what a fine or blood-price would cost (0 for other paths) and how long each sentence would take.
	 */
	EDARedemptionPath QuoteRedemption(const ADAPlayerState* Player, FDARedemptionQuote& OutQuote) const;

	/**
	 * Server: Player pays up to MaxCoins in a town whose faction takes a fine (coins destroyed) or blood-price (coins
	 * split between their recent victims, kept owed to any the bank can't pay now). Clears the infamy the coins cover,
	 * from crimes in that faction's land only.
	 * Clients reach it only through UDAInfamyComponent::RequestSettleInfamy.
	 */
	EDARedemptionResult SettleInfamy(ADAPlayerState* Player, int64 MaxCoins, int64& OutCoinsPaid);

	/**
	 * Server: instead of paying, Player begins a sentence in this town for the infamy they earned in its faction's land:
	 * jail (stay inside a town of that land) or hindered stats (less stamina, slower recovery, anywhere). Only online
	 * time counts, the sentence is saved, and when it is served that land's infamy (as it stood at the start) is cleared.
	 * Clients reach it only through UDAInfamyComponent::RequestServeSentence.
	 */
	EDARedemptionResult StartSentence(ADAPlayerState* Player, EDASentenceKind Kind, float& OutSeconds);

	/**
	 * Server, C++: Player finished Units of penance labour while standing in a town whose faction sets penance (the
	 * Order of the Ashen Bell). Clears PenanceInfamyPerUnit per unit from that land's infamy. Returns the infamy cleared. Labour sources
	 * (hauling salt, clearing Rootrot) call this; never reachable from a client.
	 */
	float CreditPenanceLabour(const ADAPlayerState* Player, int32 Units);

	// ---- Justice (server) ----

	/**
	 * Server, C++: Offender committed a crime that isn't a kill (theft, assault, trespass) at Location against a player
	 * (VictimPlayer) or an NPC (VictimNpcId, the simulation's id), or no one in particular (both empty). Systems that
	 * detect crimes call this; never reachable from a client. Towns always see; elsewhere the witness source (the NPC
	 * simulation) decides who saw, exactly as for kills, and an unseen crime waits for a report.
	 */
	FDACrimeResolution RecordCrime(const APlayerState* Offender, const APlayerState* VictimPlayer, int64 VictimNpcId, EDACrimeKind Kind, float Magnitude,
		const FVector& Location);

	/**
	 * Server, C++: Looter took StacksTaken stacks from Victim's remains at Location. Inside a town that is theft, unless
	 * the looter is the victim, the killer (their window) or on either one's side. Called by the loot container.
	 */
	void NoteRemainsTaken(const APlayerState* Looter, const APlayerState* Victim, const APlayerState* Killer, const FVector& Location, int32 StacksTaken);

	/** The arc hooks Player's record opens now. */
	TArray<EDAJusticeArcHook> GetArcHooks(const APlayerState* Player) const;

	/** Server: whether Player is serving a locked-up sentence (jail or prison). The prison workshop asks this. */
	bool IsLockedUp(const APlayerState* Player) const;

	/**
	 * Server: Player tries to break out of jail or prison by Method (they must be in place, as for serving time). The
	 * odds come from the method's skills and tools, their health and load, record and standing, time served, the
	 * guards' alertness and numbers, other prisoners, light and weather (FDAPrisonLife). Out or caught, the break is an
	 * Escape crime in the sentence's land (caught by force is assault too); backing off unseen only makes the guards
	 * warier. Every try trains the method's skill. Clients reach it only through UDAInfamyComponent::RequestEscape.
	 */
	EDAEscapeResult AttemptEscape(ADAPlayerState* Player, EDAEscapeMethod Method);

	/**
	 * Server: Player stakes Coins (at most Gambling.MaxWager) at the prison tables, only while locked up, in place and
	 * doing a gambling activity. Gambling skill, sleight of hand, loaded dice, standing, nerve, health and the table's
	 * sharpness set the odds; loaded dice can be spotted, which loses the stake, face and the dice. Returns the coins
	 * paid back (0 on a loss), or -1 when refused. Clients reach it only through UDAInfamyComponent::RequestWager.
	 */
	int64 PlaceWager(ADAPlayerState* Player, int64 Coins);

	/**
	 * Server: a prisoner starts doing an activity (None stops). The server times it, and it counts only online and in
	 * place. Clients reach it only through UDAInfamyComponent::RequestSentenceActivity.
	 */
	EDASentenceActivityResult SetSentenceActivity(ADAPlayerState* Player, FName ActivityId);

	/** What the law remembers of Player's crimes; null when nothing. Kept after their infamy is gone. */
	const FDACriminalHistory* GetCriminalHistory(const APlayerState* Player) const;

	/** Server: what Player is known for (theft, murder...), for NPC greetings and quests. Unknown for a clean history. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Infamy|Justice")
	EDACrimeKind GetKnownFor(const APlayerState* Player) const;

	/** Server: whether Jurisdiction's gates are shut to Player (one of the lockout factions, and infamous enough). */
	bool IsLockedOutOf(const APlayerState* Player, FName Jurisdiction) const;

	/** Kills nobody has reported yet, for admin tools. */
	const TArray<FDAPendingCrime>& GetPendingCrimes() const { return Ledger.PendingCrimes; }

	/**
	 * Server only: Attacker landed a hostile hit on Defender. GAS damage reports itself through the attribute set;
	 * call this for any other kind of hostile act (a trap, a push off a ledge) so self-defence sees who started a fight.
	 */
	void ReportHostileHit(const ADAPlayerState* Attacker, const ADAPlayerState* Defender);

#if !UE_BUILD_SHIPPING
	/** Dev only (server): sets a player's infamy to NewInfamy (0 clears the record). For the admin "da infamy" command. */
	bool DevSetInfamy(const APlayerState* Player, float NewInfamy);
#endif

	/** Coins owed per player because no bank was set or a payment failed. Paid on the next tick a bank accepts them. */
	int64 GetOwedCoins(const FDAPlayerKey& Player) const;

	FDAOnBountyClaimedNative OnBountyClaimedNative;
	FDAOnBountyPostedNative OnBountyPostedNative;
	FDAOnInfamyTierChangedNative OnInfamyTierChangedNative;
	FDAOnCrimeCommittedNative OnCrimeCommittedNative;
	FDAOnCrimeReportedNative OnCrimeReportedNative;
	FDAOnTownCrimeNative OnTownCrimeNative;
	FDAOnCrimeKnownNative OnCrimeKnownNative;
	FDAOnSentenceStartedNative OnSentenceStartedNative;
	FDAOnSentenceEndedNative OnSentenceEndedNative;
	FDAOnArcHookOpenedNative OnArcHookOpenedNative;
	FDAOnEscapedNative OnEscapedNative;
	FDAOnArrestedNative OnArrestedNative;
	FDAOnLockerAuctionedNative OnLockerAuctionedNative;

	// ---- Designer options: sites, gear, arrest ----

	/** Placed jails and prisons register here (ADAPrisonSite, server). */
	void RegisterPrisonSite(const FDAPrisonSiteInfo& Site);
	void UnregisterPrisonSite(FName SiteId);
	const TArray<FDAPrisonSiteInfo>& GetPrisonSites() const { return PrisonSites; }
	const FDAPrisonSiteInfo* FindPrisonSite(FName SiteId) const;

	/** Server: Player's gear held by the keepers (empty when none), and what it costs to claim. */
	const FDAGearLocker* GetLocker(const APlayerState* Player) const;

	/**
	 * Server: a released prisoner pays the fee and takes their locker back (what fits; the rest stays). Returns false
	 * if there's nothing to claim, they're still serving, or they can't pay.
	 */
	bool ReclaimGear(ADAPlayerState* Player);

	/**
	 * Server: a prisoner offers Coins to the keepers for their gear back now. Skill, the keepers' corruption, the offer
	 * against what they expect, the guards' alertness and infamy decide; a refusal can be reported as bribery. Returns
	 * true if accepted (coins gone, gear back).
	 */
	bool BribeForGear(ADAPlayerState* Player, int64 Coins);

	/** What the law here is inclined to do about Target (for guard AI): weights over ignore, warn, arrest, kill. */
	FDALawResponseWeights GetLawResponse(const ADAPlayerState* Target, FName Land, bool bWarned) const;

	/** The terms on bounties for Player now (dead or alive, alive only, dead only). */
	EDABountyTerms GetBountyTerms(const APlayerState* Player) const;

	/**
	 * Server: Arrester (a player hunter, or null for a guard with GuardBrawling) tries to take Target in, with Helpers
	 * beside them. Only once Target is worn down (or has surrendered); then skill, helpers, the target's health,
	 * stamina, skills and weapon decide. Held: a sentence begins for Target's crimes where they stand (prison if the
	 * crimes say so), bounties that allow a capture pay the hunter (with the land's alive bonus). Broke free: resisting
	 * arrest is a crime. Returns true when Target was taken.
	 */
	bool TryArrest(APlayerState* Arrester, ADAPlayerState* Target, int32 GuardBrawling = 1, int32 Helpers = 0);

	/** Server: Player gives themselves up where the law can take them: a sentence with the land's surrender discount. */
	bool Surrender(ADAPlayerState* Player);

	/** The loaded dice item, for the gambling bonus. */
	static const FName LoadedDiceItemId;

protected:
	/** Tuning. Unset uses the built-in defaults. */
	UPROPERTY(Config)
	TSoftObjectPtr<UDAInfamyRulesAsset> RulesAsset;

	/** This season's PvP rule. Unset means neutral (no modifiers). */
	UPROPERTY(Config)
	TSoftObjectPtr<UDAPvPSeasonRule> SeasonRule;

	/** Seconds between decay, expiry and nameplate passes. */
	UPROPERTY(Config)
	float TickIntervalSeconds = 5.f;

	/**
	 * Sets the power rating (gear plus combat skill, tuned by the rules' PowerRating) on the zone subsystem so death
	 * events carry a power gap. The name is kept from the gear-only rating so existing config still applies.
	 */
	UPROPERTY(Config)
	bool bInstallGearScorePowerRating = true;

	/** Seconds between rumour checks on unreported crimes (has word reached enough people yet?). */
	UPROPERTY(Config)
	float RumourCheckIntervalSeconds = 30.f;

	/** Most unreported crimes one rumour check looks at; the rest wait their turn. */
	UPROPERTY(Config)
	int32 MaxRumourChecksPerPass = 64;

private:
	bool IsServerWorld() const;
	/** Replaces the ledger and owed payments with a saved world section (see DAInfamyPersistence). */
	bool ImportSaved(uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError);
	void HandlePlayerDied(const FDAPlayerDeathEvent& Event);
	void HandleDamageTaken(AActor* Victim, AActor* InstigatorActor, float Damage);
	void TickInfamy();
	void RefreshNameplate(const FDAPlayerKey& Player);
	void RefreshNameplate(ADAPlayerState& PlayerState, const FDAPlayerKey& Key);
	ADAPlayerState* FindOnlinePlayer(const FDAPlayerKey& Player) const;

	/** Asks the witness source about a crime of any kind and fills Report's witnessing (towns always see). */
	void FillWitnessing(FDACrimeReport& Report, const ADAPlayerState* OffenderState, const ADAPlayerState* VictimState, int64 VictimNpcId,
		const FVector& Location) const;

	/** Runs a non-kill crime through the ledger and announces it (logs, events, bounties, nameplate). */
	FDACrimeResolution ApplyCrime(const FDACrimeReport& Report, const FVector& Location);

	/** Broadcasts a crime the law now knows of, then any arc hooks it newly opened (HooksBefore = the record's before). */
	void AnnounceKnownCrime(const FDAKnownCrime& Known, const TArray<EDAJusticeArcHook>& HooksBefore);

	/** Broadcasts arc hooks Player has now but didn't have in HooksBefore. */
	void AnnounceNewArcHooks(const FDAPlayerKey& Player, const TArray<EDAJusticeArcHook>& HooksBefore);

	TArray<EDAJusticeArcHook> GetArcHooksOf(const FDAPlayerKey& Player) const;
	/** The main provider and every extra one, combined; empty when there are none. */
	FDAPlayerAssociationQuery MakeAssociationQuery() const;
	/** The law where Player's body stands; empty when they have no body. */
	FDALawContext GetLawAtPlayer(const ADAPlayerState* Player) const;
	/** The redemption path where Player stands (and, in OutLand, whose land), or the default anywhere on a server with no towns. */
	EDARedemptionPath GetPathAtPlayer(const ADAPlayerState* Player, FName* OutLand = nullptr) const;
	/** Clears Amount of the infamy Player earned in Land and does the events and nameplate refresh. */
	float ApplyRedemption(const FDAPlayerKey& Player, FName Land, float Amount, const TCHAR* How);
	/** Logging, tier event and nameplate after infamy was cleared. */
	void AfterRedemption(const FDAPlayerKey& Player, EDAInfamyTier Before, float Cleared, const TCHAR* How);
	/** Moves every online player's sentence on by Delta seconds. */
	void ServeSentences(const TArray<TPair<ADAPlayerState*, FDAPlayerKey>>& Online, float Delta);
	/** Applies or removes the hindered-stats effect to match Player's sentence. */
	void RefreshHindrance(ADAPlayerState& Player, const FDAPlayerKey& Key);

	/** Starts a sentence in Land and does what follows: the site, the gear, the news. ShareOff for surrender. */
	EDARedemptionResult BeginSentence(ADAPlayerState* Player, FName Land, EDASentenceKind Kind, float ShareOff, float& OutSeconds);

	/** Chooses and records the site for Key's sentence. */
	void AssignSite(const FDAPlayerKey& Key, const FVector& From);

	/** Takes the gear the land's (or site's) policy takes into Key's locker. */
	void TakeGear(ADAPlayerState& Player, const FDAPlayerKey& Key, const FDASentence& Sentence);

	/** Gives back what fits from Locker; what doesn't stays. Returns true if everything went back. */
	bool ReturnGear(ADAPlayerState& Player, const FDAPlayerKey& Key);

	/** The sentence ended: fee, then return now or hold for claiming. */
	void ReleaseGear(ADAPlayerState& Player, const FDAPlayerKey& Key, const FDASentence& Served);

	/** Whether Player stands where Sentence must be served. */
	bool IsInPlace(const ADAPlayerState* Player, const FDASentence& Sentence) const;

	/** The gear policy for a sentence or locker. */
	const FDAGearPolicy& GearPolicyFor(FName Land, FName SiteId) const;
	/** Reports one pending crime and does the logging, events and nameplate refresh. */
	bool ApplyCrimeReport(int64 CrimeId, EDACrimeReportSource Source);
	/** Asks the rumour source about a batch of unreported crimes. */
	void CheckRumours();

	FDAInfamyRules Rules;
	FDAPvPSeasonModifiers Season;
	FDAInfamyLedger Ledger;

	TSharedPtr<IDABountyCoinBank> CoinBank;
	FDAPlayerAssociationQuery AssociationProvider;
	TMap<FName, FDAPlayerAssociationQuery> ExtraAssociationProviders;
	FDASanctionedKillQuery SanctionedKillProvider;
	FDALawLocationQuery LawLocationProvider;
	FDACrimeWitnessQuery WitnessProvider;
	FDACrimeRumourQuery RumourProvider;
	FDAPrisonSceneQuery PrisonSceneProvider;
	TArray<FDAPrisonSiteInfo> PrisonSites;
	/** Target -> world time of the last arrest try, for the spam guard. Not saved. */
	TMap<FDAPlayerKey, double> LastArrestTry;
	/** Target -> times they broke free of an arrest this session (resisting weighs on the law's choice). Not saved. */
	TMap<FDAPlayerKey, int32> TimesResisted;
	/** Player -> world time of the last escape try, for the spam guard. Not saved. */
	TMap<FDAPlayerKey, double> LastEscapeTry;
	/** Player -> online seconds at their activity since the last skill lesson. Not saved. */
	TMap<FDAPlayerKey, float> LabourSinceLesson;
	FDABountyPayouts Payouts;
	double LastRumourCheckTime = 0.0;
	/** The hindered-stats effect on each sentenced player's ability component. */
	struct FDAHindranceHandle
	{
		TWeakObjectPtr<UAbilitySystemComponent> Component;
		FActiveGameplayEffectHandle Handle;
	};
	TMap<FDAPlayerKey, FDAHindranceHandle> Hindrances;
	/** Where the next rumour check starts in the pending list, so a long list is covered in turns. */
	int32 RumourCursor = 0;

	FTimerHandle TickHandle;
	FDelegateHandle DeathHandle;
	FDelegateHandle DamageHandle;
	double LastTickTime = 0.0;
};

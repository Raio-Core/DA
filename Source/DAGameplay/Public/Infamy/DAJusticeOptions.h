// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Infamy/DAJusticeTypes.h"
#include "DAJusticeOptions.generated.h"

/**
 * Designer options for justice: where prisoners are held, what happens to their gear, and whether the law arrests or
 * kills. Each is a set of choices in data (per land, per site) rather than one answer in code, and every chance is a
 * smooth curve over many factors. Pure; the infamy subsystem gathers the context on the server.
 */

// ============================================================================================================
// Prison sites
// ============================================================================================================

/** Where to hold someone when the land has no site of the right kind placed (tried in order). */
UENUM(BlueprintType)
enum class EDAPrisonFallback : uint8
{
	/** A placed site of the sentence's own land. */
	SiteOfLand UMETA(DisplayName = "A site of the land"),
	/** The land's capital site (a site marked as capital), even if it is not the right kind. */
	CapitalOfLand UMETA(DisplayName = "The land's capital"),
	/** The best placed site of any land (a regional or shared prison). */
	AnySite UMETA(DisplayName = "Any site (shared or regional)"),
	/** No site: a town of the land counts as the cells (how it worked before sites). */
	TownOfLand UMETA(DisplayName = "A town of the land"),
};

/** A placed jail or prison as plain data (ADAPrisonSite registers one). */
struct DAGAMEPLAY_API FDAPrisonSiteInfo
{
	FName Id;
	/** Whose land it is (a faction's jurisdiction). None = shared by every land. */
	FName Land;
	FName Region;
	FVector Location = FVector::ZeroVector;
	/** Inside = within this distance (cm). */
	float Radius = 3000.f;
	bool bHoldsJail = true;
	bool bHoldsPrison = false;
	/** The land's main site. */
	bool bCapital = false;
	/** Prisoners it holds comfortably; more is crowding, not a hard stop. */
	int32 Capacity = 20;
	/** Escape points against, on top of the kind's walls. */
	float Security = 0.f;
	/** Activities offered here; empty = all the kind offers. */
	TArray<FName> Activities;
	/** Gear policy used here; None = the land's. */
	FName GearPolicy;

	bool Holds(bool bPrison) const { return bPrison ? bHoldsPrison : bHoldsJail; }
	bool IsInside(const FVector& Where) const;
	bool Offers(FName ActivityId) const { return Activities.Num() == 0 || Activities.Contains(ActivityId); }
};

/** How a site is chosen among those that fit: smooth scores, highest wins. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAPrisonSiteRules
{
	GENERATED_BODY()

	FDAPrisonSiteRules();

	/** Tried in order until one gives a place. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sites")
	TArray<EDAPrisonFallback> Fallbacks;

	/** Score lost with distance from where the sentence starts, approaching this at far distances. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sites", meta = (ClampMin = "0.0"))
	float DistancePoints = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sites", meta = (ClampMin = "1.0", Units = "cm"))
	float DistanceScale = 200000.f;

	/** Score lost as a site fills; it keeps growing past capacity, so crowded sites lose out but never refuse. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sites", meta = (ClampMin = "0.0"))
	float CrowdingPoints = 2.f;

	/** Score for matching security to the crime: serious crimes go where the walls are high. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sites", meta = (ClampMin = "0.0"))
	float SecurityMatchPoints = 1.f;

	/** Crime severity that wants this much security (security per severity point). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sites", meta = (ClampMin = "0.0"))
	float SecurityPerSeverity = 0.4f;

	/** Score for a site of the sentence's own land over a shared one (AnySite fallback). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sites", meta = (ClampMin = "0.0"))
	float OwnLandPoints = 1.f;
};

struct DAGAMEPLAY_API FDAPrisonSiteChoice
{
	/** Index into the sites given, or INDEX_NONE for TownOfLand (or nowhere). */
	int32 Index = INDEX_NONE;
	EDAPrisonFallback Fallback = EDAPrisonFallback::TownOfLand;
	float Score = 0.f;
	bool bFound = false;
};

// ============================================================================================================
// Prisoner gear
// ============================================================================================================

/** What the keepers take when someone is locked up. Tether slots are never taken. */
UENUM(BlueprintType)
enum class EDAGearCustody : uint8
{
	/** Nothing is taken. */
	Nothing,
	/** Only contraband (shivs, picks, loaded dice and the like). */
	ContrabandOnly,
	/** Weapons and contraband, worn or carried. */
	WeaponsAndContraband,
	/** Everything but the Tether slots: bags, weapons and armour. */
	AllButTether,
};

/** What happens to contraband that is taken. */
UENUM(BlueprintType)
enum class EDAContrabandFate : uint8
{
	/** Destroyed: never comes back. */
	Destroyed,
	/** Kept in the locker with the rest, returned on release like anything else. */
	Kept,
};

/** What happens to a locker nobody claims in time. */
UENUM(BlueprintType)
enum class EDAUnclaimedGear : uint8
{
	/** Kept forever; the owner can always come back for it. */
	KeptForever,
	/** Sold off by the keepers (gone; the land is told what it was worth, for its treasury). */
	Auctioned,
	/** Destroyed. */
	Destroyed,
};

/** One way of handling prisoners' gear. Designers make as many as they like and pick per land and per site. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAGearPolicy
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gear")
	EDAGearCustody Custody = EDAGearCustody::WeaponsAndContraband;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gear")
	EDAContrabandFate Contraband = EDAContrabandFate::Destroyed;

	/** Returned by itself on release when the fee is paid (or is nothing); otherwise it waits to be claimed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gear")
	bool bReturnOnRelease = true;

	/** Release fee: base, per stack held, scaled up with the infamy cleared and the crime's severity. 0s = free. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gear|Fee", meta = (ClampMin = "0"))
	int32 BaseFee = 5;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gear|Fee", meta = (ClampMin = "0"))
	int32 FeePerStack = 2;

	/** Fee multiplier at most from infamy (1 + this), approached smoothly. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gear|Fee", meta = (ClampMin = "0.0"))
	float InfamyFeeScale = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gear|Fee", meta = (ClampMin = "1.0"))
	float InfamyFeeHalfAt = 200.f;

	/** Fee multiplier per point of crime severity above 1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gear|Fee", meta = (ClampMin = "0.0"))
	float SeverityFeeScale = 0.1f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gear|Unclaimed")
	EDAUnclaimedGear Unclaimed = EDAUnclaimedGear::Auctioned;

	/** World seconds a locker waits after release before it is unclaimed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gear|Unclaimed", meta = (ClampMin = "60.0", Units = "s"))
	float UnclaimedSeconds = 7.f * 24.f * 3600.f;

	/** A prisoner who breaks out can try to take their locker back on the way. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gear|Escape")
	bool bLockerStealable = true;

	/** Points against getting the locker open (on top of the guards' alertness). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gear|Escape")
	float LockerSecurity = 1.f;

	/** Keepers here take bribes to hand gear back early. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gear|Bribes")
	bool bBribable = true;

	/** How bent the keepers are, -1 (honest) .. 1 (for sale). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gear|Bribes", meta = (ClampMin = "-1.0", ClampMax = "1.0"))
	float Corruption = 0.f;

	/** The bribe keepers expect, as a multiple of the release fee. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gear|Bribes", meta = (ClampMin = "0.1"))
	float BribeOverFee = 3.f;
};

/** The policies, and which land uses which. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAGearRules
{
	GENERATED_BODY()

	FDAGearRules();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gear")
	TMap<FName, FDAGearPolicy> Policies;

	/** Land -> policy name. Lands not listed use DefaultPolicy. A placed site can override. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gear")
	TMap<FName, FName> ByLand;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gear")
	FName DefaultPolicy = TEXT("Standard");

	/** Skill points at full mastery for opening a locker on the way out (Lockpicking) and talking a bribe (Haggling). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gear", meta = (ClampMin = "0.0"))
	float SkillPoints = 4.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gear", meta = (ClampMin = "2"))
	int32 SkillLevelScale = 100;

	/** Points against at most from the guards' alertness and from infamy (each approached smoothly). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gear", meta = (ClampMin = "0.0"))
	float AlertnessPoints = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gear", meta = (ClampMin = "0.0"))
	float InfamyPoints = 1.5f;

	/** Points for a bribe at full corruption, and per doubling of the offer over what they expect. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gear", meta = (ClampMin = "0.0"))
	float CorruptionPoints = 3.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gear", meta = (ClampMin = "0.0"))
	float OfferPoints = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gear", meta = (ClampMin = "0.05"))
	float Steepness = 1.f;

	/** Midpoints for a locker and a bribe. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gear")
	float LockerMidpoint = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gear")
	float BribeMidpoint = 1.f;

	/** A refused bribe can be reported (a crime): chance curve on the same margin, from this midpoint downward. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gear")
	float ReportMidpoint = -1.f;

	const FDAGearPolicy& PolicyFor(FName Land, FName SiteOverride) const;
};

/** One kind of thing someone carries, for the custody choice. */
struct DAGAMEPLAY_API FDAGearItemFacts
{
	bool bContraband = false;
	bool bWeapon = false;
	bool bArmour = false;
	bool bTether = false;
};

struct DAGAMEPLAY_API FDAGearBribeContext
{
	int64 Offer = 0;
	int64 Fee = 0;
	int32 HagglingLevel = 1;
	float GuardAlertness = 0.f;
	int32 InfamyTier = 0;
};

struct DAGAMEPLAY_API FDAGearBribeOdds
{
	float Margin = 0.f;
	float AcceptChance = 0.f;
	/** Refused and reported as bribery. */
	float ReportChance = 0.f;
};

struct DAGAMEPLAY_API FDALockerContext
{
	int32 LockpickingLevel = 1;
	int32 PickpocketLevel = 1;
	float GuardAlertness = 0.f;
	int32 InfamyTier = 0;
};

// ============================================================================================================
// Arrest instead of kill
// ============================================================================================================

/** What a bounty allows. */
UENUM(BlueprintType)
enum class EDABountyTerms : uint8
{
	DeadOrAlive UMETA(DisplayName = "Dead or alive"),
	/** Only a live capture claims it (killing the target claims nothing). */
	AliveOnly UMETA(DisplayName = "Alive only"),
	/** Only a kill claims it. */
	DeadOnly UMETA(DisplayName = "Dead only"),
};

/** What the law does on meeting a wanted player. AI picks from the weights; never a flat rule. */
UENUM(BlueprintType)
enum class EDALawResponse : uint8
{
	Ignore,
	Warn,
	Arrest,
	Kill,
};

/** How one land's law treats the wanted. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAArrestPolicy
{
	GENERATED_BODY()

	/** How much this land prefers taking people alive (points toward arrest over kill). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrest")
	float Mercy = 1.f;

	/** Points toward killing per point of the worst crime's severity, and per infamy tier. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrest", meta = (ClampMin = "0.0"))
	float KillPerSeverity = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrest", meta = (ClampMin = "0.0"))
	float KillPerTier = 0.6f;

	/** Points toward killing for each time they've resisted, approached smoothly, and for a drawn weapon. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrest", meta = (ClampMin = "0.0"))
	float KillForResisting = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrest", meta = (ClampMin = "0.0"))
	float KillForWeaponOut = 1.f;

	/** Points toward ignoring petty offenders (falls off with severity and tier), and toward a warning first. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrest", meta = (ClampMin = "0.0"))
	float IgnorePetty = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrest", meta = (ClampMin = "0.0"))
	float WarnFirst = 1.f;

	/** How sure the guard is in its choice (softmax temperature; lower = more decided). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrest", meta = (ClampMin = "0.05"))
	float Temperature = 0.75f;

	/** Bounty terms by the target's worst crime here; crimes not listed use DefaultTerms. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bounty")
	TMap<EDACrimeKind, EDABountyTerms> TermsByCrime;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bounty")
	EDABountyTerms DefaultTerms = EDABountyTerms::DeadOrAlive;

	/** Extra share of a bounty's minted reward for bringing them in alive. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bounty", meta = (ClampMin = "0.0"))
	float AliveBonus = 0.25f;

	/** Share of the sentence taken off for giving yourself up, at most; less the more infamous (smooth). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Surrender", meta = (ClampMin = "0.0", ClampMax = "0.9"))
	float SurrenderDiscount = 0.25f;

	/** Magnitude of the resisting-arrest charge per break free. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Resisting", meta = (ClampMin = "0.0"))
	float ResistingCharge = 1.f;
};

USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAArrestRules
{
	GENERATED_BODY()

	FDAArrestRules();

	/** Land -> policy. Lands not listed use Default. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrest")
	TMap<FName, FDAArrestPolicy> ByLand;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrest")
	FDAArrestPolicy Default;

	/** An arrest can be tried once the target is this worn down (health or stamina below, smooth), or has surrendered. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrest", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SubdueAt = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrest", meta = (ClampMin = "2"))
	int32 SkillLevelScale = 100;

	/** Arrester: Brawling points at full mastery, and points at most from helpers, approached smoothly. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrest", meta = (ClampMin = "0.0"))
	float ArresterSkillPoints = 3.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrest", meta = (ClampMin = "0.0"))
	float HelperPoints = 2.5f;

	/** Target: Brawling and Acrobatics points at full mastery, and how much health and stamina left help them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrest", meta = (ClampMin = "0.0"))
	float TargetBrawlingPoints = 2.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrest", meta = (ClampMin = "0.0"))
	float TargetAcrobaticsPoints = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrest", meta = (ClampMin = "0.0"))
	float HealthPoints = 3.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrest", meta = (ClampMin = "0.0"))
	float StaminaPoints = 1.5f;

	/** Points for the target while armed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrest", meta = (ClampMin = "0.0"))
	float ArmedPoints = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrest", meta = (ClampMin = "0.05"))
	float Steepness = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrest")
	float Midpoint = 0.f;

	/** How close a player hunter must stand to take someone in, measured by the server. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrest", meta = (ClampMin = "50.0", Units = "cm"))
	float ArrestRange = 300.f;

	/** Spam guard between tries on one target, seconds. Not an odds rule. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrest", meta = (ClampMin = "0.0", Units = "s"))
	float MinSecondsBetweenTries = 3.f;

	const FDAArrestPolicy& PolicyFor(FName Land) const;
};

struct DAGAMEPLAY_API FDALawResponseContext
{
	int32 WorstSeverity = 0;
	int32 InfamyTier = 0;
	int32 TimesResisted = 0;
	bool bWeaponOut = false;
	/** Was warned already (a warning won't come twice). */
	bool bWarned = false;
};

struct DAGAMEPLAY_API FDALawResponseWeights
{
	float Ignore = 0.f;
	float Warn = 0.f;
	float Arrest = 0.f;
	float Kill = 0.f;

	EDALawResponse Pick(float Roll) const;
};

struct DAGAMEPLAY_API FDAArrestContext
{
	int32 ArresterBrawling = 1;
	int32 Helpers = 0;
	int32 TargetBrawling = 1;
	int32 TargetAcrobatics = 1;
	float TargetHealth = 1.f;
	float TargetStamina = 1.f;
	bool bTargetArmed = false;
	bool bSurrendered = false;
};

struct DAGAMEPLAY_API FDAArrestOdds
{
	/** Worn down enough (or surrendered) to try. */
	bool bCanTry = false;
	float Margin = 0.f;
	float HoldChance = 0.f;
};

/** Pure rules for the designer options. */
struct DAGAMEPLAY_API FDAJusticeOptions
{
	// ---- Sites ----

	/**
	 * Where to hold someone for a sentence in Land of a kind (bPrison), for a crime of WorstSeverity, starting From.
	 * Occupancy is how many each site already holds (same order as Sites). Follows Rules.Fallbacks.
	 */
	static FDAPrisonSiteChoice ChooseSite(TConstArrayView<FDAPrisonSiteInfo> Sites, TConstArrayView<int32> Occupancy, FName Land, bool bPrison,
		int32 WorstSeverity, const FVector& From, const FDAPrisonSiteRules& Rules);

	/** One site's score for this sentence (higher is better). */
	static float ScoreSite(const FDAPrisonSiteInfo& Site, int32 Occupancy, FName Land, int32 WorstSeverity, const FVector& From,
		const FDAPrisonSiteRules& Rules);

	// ---- Gear ----

	/** Whether keepers following Custody take an item like this. Tether slots never. */
	static bool TakesItem(EDAGearCustody Custody, const FDAGearItemFacts& Facts);

	/** The release fee for a locker of Stacks stacks, for Infamy cleared by a crime of Severity. */
	static int64 ReleaseFee(const FDAGearPolicy& Policy, int32 Stacks, float Infamy, int32 Severity);

	static FDAGearBribeOdds JudgeBribe(const FDAGearBribeContext& Context, const FDAGearPolicy& Policy, const FDAGearRules& Rules);

	/** Chance of getting the locker open on the way out. */
	static float LockerChance(const FDALockerContext& Context, const FDAGearPolicy& Policy, const FDAGearRules& Rules);

	// ---- Arrest ----

	static EDABountyTerms TermsFor(const FDAArrestPolicy& Policy, EDACrimeKind WorstCrime);

	/** Whether a kill or a capture claims a bounty with these terms. */
	static bool KillClaims(EDABountyTerms Terms) { return Terms != EDABountyTerms::AliveOnly; }
	static bool CaptureClaims(EDABountyTerms Terms) { return Terms != EDABountyTerms::DeadOnly; }

	/** How likely each response is (sums to 1). */
	static FDALawResponseWeights JudgeResponse(const FDALawResponseContext& Context, const FDAArrestPolicy& Policy);

	static FDAArrestOdds JudgeArrest(const FDAArrestContext& Context, const FDAArrestRules& Rules);

	/** Share of the sentence off for surrendering at InfamyTier: full discount when barely wanted, less when infamous. */
	static float SurrenderShare(const FDAArrestPolicy& Policy, int32 InfamyTier);
};

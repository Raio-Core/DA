// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DASurveyMaps.generated.h"

class FDASaveReader;
class FDASaveWriter;

/** What a survey map can mark. */
UENUM(BlueprintType)
enum class EDASurveyFeatureKind : uint8
{
	None,
	/** A metal vein (Detail names the metal, e.g. Iron). From gathering nodes. */
	OreVein,
	SaltDeposit,
	HerbPatch,
	/** A safe river crossing. From survey landmarks. */
	Ford,
	/** A patch of Rootrot. From survey landmarks, switched on and off by the server. */
	RootrotOutbreak,
	/** A defensible camp spot with water. */
	SafeCamp,
	/** Clean water. */
	Spring,
};

/** Tuning for survey maps. Every number is a first proposal. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDASurveyMapRules
{
	GENERATED_BODY()

	/** Features marked by a surveyor at skill level 1, and at the top level. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survey", meta = (ClampMin = "1", ClampMax = "32"))
	int32 EntriesAtLowSkill = 3;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survey", meta = (ClampMin = "1", ClampMax = "32"))
	int32 EntriesAtTopSkill = 12;

	/** How far off a mark can be drawn at skill level 1, and at the top level. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survey", meta = (ClampMin = "0.0", Units = "cm"))
	float PositionErrorAtLowSkill = 6000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survey", meta = (ClampMin = "0.0", Units = "cm"))
	float PositionErrorAtTopSkill = 600.f;

	/** The skill's top level (matches FDASkillDefinition::MaxLevel by default). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survey", meta = (ClampMin = "2"))
	int32 MaxSkillLevel = 100;

	/** World hours for a mark of each kind to become a coin toss. Rootrot moves fastest; fords hardly change. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survey", meta = (ClampMin = "1.0", Units = "Hours"))
	float OreHalfLifeWorldHours = 24.f * 6.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survey", meta = (ClampMin = "1.0", Units = "Hours"))
	float SaltHalfLifeWorldHours = 24.f * 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survey", meta = (ClampMin = "1.0", Units = "Hours"))
	float HerbHalfLifeWorldHours = 24.f * 3.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survey", meta = (ClampMin = "1.0", Units = "Hours"))
	float FordHalfLifeWorldHours = 24.f * 45.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survey", meta = (ClampMin = "1.0", Units = "Hours"))
	float RootrotHalfLifeWorldHours = 24.f * 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survey", meta = (ClampMin = "1.0", Units = "Hours"))
	float CampHalfLifeWorldHours = 24.f * 8.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survey", meta = (ClampMin = "1.0", Units = "Hours"))
	float SpringHalfLifeWorldHours = 24.f * 30.f;

	/**
	 * A map that leaves its holder's bags some other way than a hand-over (dropped on death, sold on the market) waits
	 * this long, by the region it was lost in, for the next map that turns up in someone's bags in that region.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survey", meta = (ClampMin = "0.0", Units = "Hours"))
	float LooseHoldWorldHours = 24.f * 7.f;

	/** Most maps one holder can carry with their contents. More inked maps than this are blank to them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survey", meta = (ClampMin = "1", ClampMax = "512"))
	int32 MaxMapsPerHolder = 64;

	/** Most maps waiting to be picked up across the world. The oldest go first. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survey", meta = (ClampMin = "1", ClampMax = "100000"))
	int32 MaxLooseMaps = 2048;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survey")
	int32 Seed = 11;
};

/** Something in the world a surveyor can mark, as the server sees it right now. Never sent to clients. */
struct DALIVELIHOODS_API FDASurveyFeature
{
	/** Stable within the world (an actor name), so a map's marks can be checked against the world later. */
	FName FeatureKey;
	EDASurveyFeatureKind Kind = EDASurveyFeatureKind::None;
	/** Extra wording, such as the metal of a vein. */
	FName Detail;
	FVector2D Location = FVector2D::ZeroVector;
	/** False when spent, cleared or gone: surveyors don't mark it. */
	bool bActive = true;
};

/** One mark on a map: roughly where, and roughly what. */
struct DALIVELIHOODS_API FDASurveyEntry
{
	EDASurveyFeatureKind Kind = EDASurveyFeatureKind::None;
	FName Detail;
	/** Where it is drawn (the true spot plus the surveyor's error). */
	FVector2D Location = FVector2D::ZeroVector;
	/** How far off the mark may be. */
	float ErrorCm = 0.f;
	/** The feature it was drawn from. Server only: never shown or sent. */
	FName FeatureKey;
};

/** One survey map's contents, written by the server when it was drawn. */
struct DALIVELIHOODS_API FDASurveyMap
{
	int64 MapId = 0;
	/** The market region it was drawn in (None outside any region). */
	FName Region;
	/** Where it was drawn from, and how far it reaches. */
	FVector2D Centre = FVector2D::ZeroVector;
	float RadiusCm = 0.f;
	/** A name for the spot it was drawn from, such as the cairn's. */
	FString PlaceName;
	double SurveyedAtHours = 0.0;
	FString SurveyorName;
	int32 SurveyorSkill = 1;
	TArray<FDASurveyEntry> Entries;
};

/** One mark as a reader sees it today. */
struct DALIVELIHOODS_API FDASurveyReading
{
	EDASurveyFeatureKind Kind = EDASurveyFeatureKind::None;
	FName Detail;
	FVector2D Location = FVector2D::ZeroVector;
	float ErrorCm = 0.f;
	double AgeHours = 0.0;
	/** 0..1: how likely the mark still holds, from its age alone (the reader can't know more). */
	float Reliability = 1.f;
};

/** One holder for a reconcile pass: whose maps, where they stand, and how many inked maps their bags hold. */
struct DALIVELIHOODS_API FDASurveyHolderCount
{
	FName HolderKey;
	FName Region;
	int32 HeldMaps = 0;
};

/** What a reconcile pass did. */
struct DALIVELIHOODS_API FDASurveyReconcileStats
{
	/** Maps whose contents left a holder (lost, sold, dropped) and now wait in the loose pool. */
	int32 Loosened = 0;
	/** Maps a holder gained whose contents were found in the loose pool. */
	int32 Claimed = 0;
	/** Maps a holder gained with no contents to find: blank to them. */
	int32 Blank = 0;
	int32 Expired = 0;
};

/**
 * Survey maps: the server draws them from what is really there, players carry them, and they go stale.
 *
 * The inventory holds plain item stacks with no per-item data, so a map's contents are kept here, per holder, and
 * matched to the number of inked maps (the survey-map item) the holder's bags contain:
 *  - Fewer inked maps than contents: the newest contents leave the holder and wait in a loose pool, by region.
 *  - More inked maps than contents: the holder takes waiting contents lost in the same region, most recent first.
 * So a map dropped on death and looted, sold on that region's market, or handed over in town keeps its contents.
 * Two maps changing hands in one region at once can swap; a map with no contents to find reads blank.
 * Explicit hand-overs (HandOver) move contents directly and never swap.
 *
 * Plain C++ on world hours; no actor or world. UDAInformationSubsystem owns one on the server.
 */
class DALIVELIHOODS_API FDASurveyMapLibrary
{
public:
	static constexpr int32 MaxEntriesHard = 32;
	static constexpr int32 MaxSavedMaps = 100000;

	/**
	 * Draws a map from the world: active features within RadiusCm of Centre, nearest first, as many as Skill allows,
	 * each placed with an error that shrinks with Skill. Deterministic from (Rules.Seed, MapId).
	 */
	static FDASurveyMap DrawSurvey(int64 MapId, FName Region, const FVector2D& Centre, float RadiusCm, const FString& PlaceName,
		TConstArrayView<FDASurveyFeature> World, int32 Skill, double NowHours, const FString& SurveyorName, const FDASurveyMapRules& Rules);

	/** What a reader sees on Map at NowHours, nearest the centre first. */
	static void Read(const FDASurveyMap& Map, double NowHours, const FDASurveyMapRules& Rules, TArray<FDASurveyReading>& OutReadings);

	/** 0.5 ^ (age / half-life of the kind). */
	static float GetReliability(EDASurveyFeatureKind Kind, double AgeHours, const FDASurveyMapRules& Rules);

	/** Marks whose feature is still there and active (server truth; for admin tools and tests, never for players). */
	static int32 CountStillTrue(const FDASurveyMap& Map, TConstArrayView<FDASurveyFeature> World);

	/** "Iron vein about 1.2 km north-east of Coldford Ridge (likely still there)". */
	static FString FormatReading(const FDASurveyReading& Reading, const FDASurveyMap& Map);

	static FString KindName(EDASurveyFeatureKind Kind, FName Detail);

	// ---- Holdings ----

	int64 AllocateMapId() { return NextMapId++; }
	int64 GetNextMapId() const { return NextMapId; }

	/** Gives HolderKey a map's contents. Fails if the key is None, the map has no ID, or the holder is full. */
	bool AddMap(FName HolderKey, const FDASurveyMap& Map, const FDASurveyMapRules& Rules);

	/** Newest last. Null if the holder has none. */
	const TArray<FDASurveyMap>* FindMaps(FName HolderKey) const { return Holdings.Find(HolderKey); }
	int32 NumMaps(FName HolderKey) const;

	/** Takes one map's contents away from a holder (undoing a survey whose item could not be given). */
	bool RemoveMap(FName HolderKey, int64 MapId);

	/** Moves one map's contents from one holder to another. The caller moves the inked map item in the same step. */
	bool HandOver(FName FromKey, FName ToKey, int64 MapId, const FDASurveyMapRules& Rules);

	/** Matches each listed holder's contents to their inked map count (see the class comment). Unlisted holders are left alone. */
	FDASurveyReconcileStats Reconcile(TConstArrayView<FDASurveyHolderCount> Holders, double NowHours, const FDASurveyMapRules& Rules);

	int32 NumLoose() const { return Loose.Num(); }

	// ---- Saving ----

	/** One holder's maps (player file). False if they have none. */
	bool WriteHolder(FName HolderKey, FDASaveWriter& Writer) const;
	/** Replaces HolderKey's maps from saved data. All or nothing. Raises the next map ID past what it loads. */
	bool ReadHolder(FName HolderKey, FDASaveReader& Reader, FString& OutError);
	/** Drops a holder's maps from memory (they logged out and were saved). */
	void ForgetHolder(FName HolderKey) { Holdings.Remove(HolderKey); }

	/** The loose pool and the next map ID (world checkpoint). */
	void WriteWorld(FDASaveWriter& Writer) const;
	bool ReadWorld(FDASaveReader& Reader, FString& OutError);

private:
	struct FLooseMap
	{
		FName Region;
		double LostAtHours = 0.0;
		FDASurveyMap Map;
	};

	TMap<FName, TArray<FDASurveyMap>> Holdings;
	TArray<FLooseMap> Loose;
	int64 NextMapId = 1;
};

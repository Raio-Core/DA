// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAChronicle.generated.h"

/** What kind of historical event entered the Sundered Reach's Living Chronicle. */
UENUM(BlueprintType)
enum class EDAChronicleKind : uint8
{
	BossSlain,
	KeepClaimed,
	KeepFallen,
	MasterworkForged,
	BountyClaimed,
	TownFallen,
	TownReclaimed,
	WarWon,
	HeroicFeat,
};

/** One entry in the server's Living Chronicle. Plain data, deterministic, persisted in the world checkpoint. */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDAChronicleEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Chronicle")
	int64 EntryId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Chronicle")
	EDAChronicleKind Kind = EDAChronicleKind::HeroicFeat;

	/** Player, guild, or notable actor who performed the feat. */
	UPROPERTY(BlueprintReadOnly, Category = "Chronicle")
	FString ActorName;

	/** Boss, keep, item, outlaw, or town affected. */
	UPROPERTY(BlueprintReadOnly, Category = "Chronicle")
	FString SubjectName;

	UPROPERTY(BlueprintReadOnly, Category = "Chronicle")
	FName Region;

	UPROPERTY(BlueprintReadOnly, Category = "Chronicle")
	FName FactionId;

	UPROPERTY(BlueprintReadOnly, Category = "Chronicle")
	double SimTimeSeconds = 0.0;

	/** Milestones (bosses, keep captures, town falls) resist eviction until only milestones remain. */
	UPROPERTY(BlueprintReadOnly, Category = "Chronicle")
	bool bMilestone = false;
};

/**
 * Pure, actor-free Living Chronicle log: records major player/guild/world feats, evicts deterministically past
 * MaxEntries, formats tavern/NPC-ready story lines using World.json display names, and serializes cleanly.
 */
class DASIMULATION_API FDAChronicleLog
{
public:
	static constexpr uint32 SectionVersion = 1;
	static constexpr int32 DefaultMaxEntries = 256;

	explicit FDAChronicleLog(int32 InMaxEntries = DefaultMaxEntries);

	/** Records a new entry and returns its assigned EntryId (0 if ActorName or SubjectName is empty). */
	int64 Record(EDAChronicleKind Kind, const FString& ActorName, const FString& SubjectName,
		FName Region, FName FactionId, double SimTimeSeconds, bool bMilestone = false);

	const TArray<FDAChronicleEntry>& GetEntries() const { return Entries; }
	int64 GetNextEntryId() const { return NextEntryId; }
	int32 GetMaxEntries() const { return MaxEntries; }

	/**
	 * Returns up to MaxCount recent entries, prioritizing entries matching Region or FactionId first,
	 * then newest overall.
	 */
	TArray<FDAChronicleEntry> QueryRecent(FName Region = NAME_None, FName FactionId = NAME_None, int32 MaxCount = 8) const;

	/** Formats a single entry into a grounded, NPC-speakable chronicle line. */
	static FString FormatStoryLine(const FDAChronicleEntry& Entry);

	/** Deterministic binary serialization for world checkpoint persistence. */
	void WriteBytes(TArray<uint8>& OutBytes) const;
	bool ReadBytes(uint32 SavedVersion, const TArray<uint8>& InBytes, FString& OutError);

	void Reset();

private:
	void EvictIfNeeded();

	int32 MaxEntries = DefaultMaxEntries;
	int64 NextEntryId = 1;
	TArray<FDAChronicleEntry> Entries;
};

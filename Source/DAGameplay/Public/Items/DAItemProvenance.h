// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Misc/Guid.h"
#include "DAItemProvenance.generated.h"

class UDAItemDefinition;

/**
 * How well a piece of gear was made. Set once, by the server, when the item is crafted, from the maker's skill.
 * Shown to players; does not change stats yet (see Docs/TDD/15-Gear-Provenance.md).
 */
UENUM(BlueprintType)
enum class EDACraftQuality : uint8
{
	/** No record: the item was not crafted by anyone (loot table, admin, starter kit) or predates maker's marks. */
	None,
	Crude,
	Standard,
	Fine,
	Superior,
	Masterwork,
};

/** Something notable that happened to one marked item. Written by server systems only, never from client text. */
UENUM(BlueprintType)
enum class EDAProvenanceEventKind : uint8
{
	None,
	/** Taken from someone's remains by another player. Actor = who took it, Subject = whose remains. */
	TakenFromFallen,
	/** Carried in a siege. Actor = who carried it, Where = the territory. No system records this yet; the hook is here. */
	CarriedAtSiege,
};

/** One line of an item's history. Names are copied at the time, so they still read right after a rename or a wipe of the other player. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAProvenanceEvent
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Provenance")
	EDAProvenanceEventKind Kind = EDAProvenanceEventKind::None;

	/** Who did it (the player who took the item, carried it...). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Provenance")
	FString ActorName;

	/** Who it was done to (whose remains). Empty when the kind has no subject. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Provenance")
	FString SubjectName;

	/** Region or territory ID where it happened, or None. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Provenance")
	FName Where;

	/** UTC Unix seconds on the server clock. 0 when unknown. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Provenance")
	int64 AtUnixSeconds = 0;

	bool IsSet() const { return Kind != EDAProvenanceEventKind::None; }

	bool operator==(const FDAProvenanceEvent& Other) const
	{
		return Kind == Other.Kind && ActorName.Equals(Other.ActorName, ESearchCase::CaseSensitive)
			&& SubjectName.Equals(Other.SubjectName, ESearchCase::CaseSensitive) && Where == Other.Where && AtUnixSeconds == Other.AtUnixSeconds;
	}
	bool operator!=(const FDAProvenanceEvent& Other) const { return !(*this == Other); }
};

/**
 * A maker's mark: who made one non-stacking item, where, how well, and a short history. It lives inside the
 * inventory slot or equipment slot that holds the item, so every move, swap, equip, death drop, loot and save
 * carries it with no extra bookkeeping.
 *
 * Only the server writes it (at craft time, and when a server system records an event). No client request takes
 * one: clients send slot indices and the server moves whatever is there. Unset (IsSet() false) for every item that
 * was not crafted, which is most of them, and it costs a few bytes then.
 */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAItemProvenance
{
	GENERATED_BODY()

	/** Display name of the maker when it was made (player name, or NPC name for NPC smiths). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Provenance")
	FString MakerName;

	/** Stable key of the maker (the player's trader key, "npc:..." for NPCs). Empty for a session-only player. Never shown. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Provenance")
	FString MakerKey;

	/** Market region or settlement ID where it was made, or None. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Provenance")
	FName Origin;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Provenance")
	EDACraftQuality Quality = EDACraftQuality::None;

	/** UTC Unix seconds on the server clock when it was made. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Provenance")
	int64 CraftedAtUnixSeconds = 0;

	/** Unique per item, so "that is the axe stolen from me" can be checked, and a duplicated item can be spotted. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Provenance")
	FGuid InstanceId;

	/** Notable events, oldest first, at most FDAItemProvenanceRules::MaxHistory (the oldest falls off). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Provenance")
	TArray<FDAProvenanceEvent> History;

	/** True when this is a real mark. An item with no mark has a default-constructed one. */
	bool IsSet() const { return InstanceId.IsValid(); }

	void Reset() { *this = FDAItemProvenance(); }

	bool operator==(const FDAItemProvenance& Other) const
	{
		return InstanceId == Other.InstanceId && Quality == Other.Quality && CraftedAtUnixSeconds == Other.CraftedAtUnixSeconds
			&& Origin == Other.Origin && MakerName.Equals(Other.MakerName, ESearchCase::CaseSensitive)
			&& MakerKey.Equals(Other.MakerKey, ESearchCase::CaseSensitive) && History == Other.History;
	}
	bool operator!=(const FDAItemProvenance& Other) const { return !(*this == Other); }
};

/** Server rules for maker's marks, as pure functions so players, NPCs and tests share them. */
struct DAGAMEPLAY_API FDAItemProvenanceRules
{
	/** Longest name kept, in characters. Longer names are cut. */
	static constexpr int32 MaxNameChars = 48;

	/** Longest maker key kept. A longer key is dropped (it would not be a real key). */
	static constexpr int32 MaxKeyChars = 128;

	/** History lines kept per item. */
	static constexpr int32 MaxHistory = 4;

	/** Only items that never stack carry a mark: a stack of 20 arrows has no single maker. */
	static bool CanCarryProvenance(const UDAItemDefinition& Definition);

	/** Quality from how far the maker's best matching skill is through its levels (0..1). Out-of-range values clamp. */
	static EDACraftQuality QualityFromSkillFraction(float Fraction);

	/**
	 * A new mark for an item just crafted. InstanceId is new (FGuid::NewGuid). Names and key go through Sanitize.
	 * Quality None is raised to Standard: a crafted item always has a quality.
	 */
	static FDAItemProvenance MakeCraftStamp(const FString& MakerName, const FString& MakerKey, FName Origin, EDACraftQuality Quality, int64 NowUnixSeconds);

	/** The mark for the Index-th copy when one craft makes several items: same maker, a distinct InstanceId. Index 0 is Stamp itself. */
	static FDAItemProvenance ForCopy(const FDAItemProvenance& Stamp, int32 Index);

	/** Adds Event to the end of History, dropping the oldest past MaxHistory. Does nothing to an unset mark or an unset event. */
	static void RecordEvent(FDAItemProvenance& Provenance, const FDAProvenanceEvent& Event);

	/** Trims names, drops an over-long key, keeps the newest MaxHistory events and removes unset ones. Idempotent. */
	static void Sanitize(FDAItemProvenance& Provenance);

	/** Name as stored: control characters removed, trimmed, cut to MaxNameChars. */
	static FString CleanName(const FString& Name);
};

/** Player-facing text for a mark, for tooltips and the character screen. */
struct DAGAMEPLAY_API FDAItemProvenanceText
{
	static FText QualityName(EDACraftQuality Quality);

	/** "Fine work by Edda of Coldford" (no line for an unset mark). */
	static FText MakerLine(const FDAItemProvenance& Provenance);

	/** "Taken from the remains of Bram by Wulf, in Coldford." */
	static FText EventLine(const FDAProvenanceEvent& Event);

	/** Maker line then one line per event, newline separated. Empty for an unset mark. */
	static FText Describe(const FDAItemProvenance& Provenance);
};

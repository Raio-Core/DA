// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Items/DAItemSoul.h"
#include "Misc/Guid.h"
#include "Permadeath/DADeathWard.h"
#include "World/DAFableRenownAndCraftQuality.h"
#include "DAItemProvenance.generated.h"

class UDAItemDefinition;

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

	/** Stable key of the maker (the player's trader key, "npc:..." for NPCs). Empty for a session-only player.
	 * Server only: it identifies an account, so it is saved but never sent to clients. */
	UPROPERTY(NotReplicated, VisibleAnywhere, BlueprintReadOnly, Category = "Provenance")
	FString MakerKey;

	/** Region ID of the settlement it was made in, or None out in the wild. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Provenance")
	FName Origin;

	/** The tier of the craft's d20 roll (FDACraftQuality). Only means something with bRated. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Provenance")
	EDACraftQualityTier Quality = EDACraftQualityTier::Standard;

	/** False when quality rolls were switched off as it was made: the mark then says nothing about quality. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Provenance")
	bool bRated = false;

	/** UTC Unix seconds on the server clock when it was made. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Provenance")
	int64 CraftedAtUnixSeconds = 0;

	/**
	 * What makes the item a deathward: empty, or exactly one. A list only so that the many items without one stay small.
	 * Nothing fills it yet, and saves don't keep it yet (Docs/TDD/20-Permadeath-And-Wards.md).
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Provenance")
	TArray<FDADeathWard> DeathWard;

	/** The deathward, or null. */
	const FDADeathWard* FindDeathWard() const { return DeathWard.IsEmpty() ? nullptr : &DeathWard[0]; }

	/** Unique per item, so "that is the axe stolen from me" can be checked, and a duplicated item can be spotted. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Provenance")
	FGuid InstanceId;

	/** Notable events, oldest first, at most FDAMakersMarkRules::HistoryLines (the oldest falls off). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Provenance")
	TArray<FDAProvenanceEvent> History;

	/**
	 * What the item keeps of how its maker plays: empty, or exactly one. A list only so that the many items without one
	 * stay small. Nothing fills it yet, and saves don't keep it yet (Docs/TDD/18-Soul-Of-The-Maker.md).
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Provenance")
	TArray<FDAItemSoul> Soul;

	/** The soul, or null. */
	const FDAItemSoul* FindSoul() const { return Soul.IsEmpty() ? nullptr : &Soul[0]; }

	/** True when this is a real mark. An item with no mark has a default-constructed one. */
	bool IsSet() const { return InstanceId.IsValid(); }

	void Reset() { *this = FDAItemProvenance(); }

	bool operator==(const FDAItemProvenance& Other) const
	{
		return InstanceId == Other.InstanceId && DeathWard == Other.DeathWard && Quality == Other.Quality && bRated == Other.bRated && CraftedAtUnixSeconds == Other.CraftedAtUnixSeconds
			&& Origin == Other.Origin && MakerName.Equals(Other.MakerName, ESearchCase::CaseSensitive)
			&& MakerKey.Equals(Other.MakerKey, ESearchCase::CaseSensitive) && History == Other.History
			&& Soul == Other.Soul;
	}
	bool operator!=(const FDAItemProvenance& Other) const { return !(*this == Other); }
};

/** What designers can change about maker's marks. Edited in Project Settings > DarkAge Crafting. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAMakersMarkRules
{
	GENERATED_BODY()

	/** Off = new gear gets no mark, and so no quality either: the mark is where an item keeps it. Marks already made stay. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Maker's Marks")
	bool bMarkCraftedGear = true;

	/** Add a line to marked gear when another player takes it from someone's remains. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Maker's Marks")
	bool bRecordPlunder = true;

	/**
	 * On = what a merchant or NPC shop sells on has lost its maker, place, date and history: it keeps its quality, and reads
	 * "by an unknown hand". Players trading between themselves, regional markets included, keep the whole mark.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Maker's Marks")
	bool bTradersStripMarks = true;

	/** Lines of history an item keeps. The oldest falls off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Maker's Marks", meta = (ClampMin = "0", ClampMax = "16"))
	int32 HistoryLines = 4;

	/** How far from the middle of a settlement still counts as in it, as a multiple of its radius. 0 = marks never name a place. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Maker's Marks", meta = (ClampMin = "0.0", UIMax = "3.0"))
	float SettlementReach = 1.25f;

	/** The values in Project Settings. */
	static const FDAMakersMarkRules& Get();
};

/** Server rules for maker's marks, as functions so players, NPCs and tests share them. */
struct DAGAMEPLAY_API FDAItemProvenanceRules
{
	/** Longest name kept, in characters. Longer names are cut. */
	static constexpr int32 MaxNameChars = 48;

	/** Longest maker key kept. A longer key is dropped (it would not be a real key). */
	static constexpr int32 MaxKeyChars = 128;

	/** Most history lines any setting allows; a save with more is damaged. */
	static constexpr int32 MaxHistory = 16;

	/** Only items that never stack carry a mark: a stack of 20 arrows has no single maker. */
	static bool CanCarryProvenance(const UDAItemDefinition& Definition);

	/**
	 * A new mark for an item just crafted. InstanceId is new (FGuid::NewGuid). Names and key go through Sanitize.
	 * Quality is the tier the craft roll gave, unset if there was no roll.
	 */
	static FDAItemProvenance MakeCraftStamp(const FString& MakerName, const FString& MakerKey, FName Origin, const TOptional<EDACraftQualityTier>& Quality, int64 NowUnixSeconds);

	/** The mark for the Index-th copy when one craft makes several items: same maker, a distinct InstanceId. Index 0 is Stamp itself. */
	static FDAItemProvenance ForCopy(const FDAItemProvenance& Stamp, int32 Index);

	/**
	 * The mark a trader's customer gets, by FDAMakersMarkRules::bTradersStripMarks. InstanceId, Quality and bRated always stay:
	 * they are the item itself and what its stats and price come from. Anything listing a trader's goods must show this one.
	 */
	static FDAItemProvenance SoldOnByTrader(const FDAItemProvenance& Mark, const FDAMakersMarkRules& Rules = FDAMakersMarkRules::Get());

	/** Adds Event to the end of History, dropping the oldest past FDAMakersMarkRules::HistoryLines. Does nothing to an unset mark or an unset event. */
	static void RecordEvent(FDAItemProvenance& Provenance, const FDAProvenanceEvent& Event);

	/** Trims names, drops an over-long key, keeps the newest MaxHistory events and removes unset ones. Idempotent. */
	static void Sanitize(FDAItemProvenance& Provenance);

	/** Name as stored: control characters removed, trimmed, cut to MaxNameChars. */
	static FString CleanName(const FString& Name);
};

/** Player-facing text for a mark, for tooltips and the character screen. */
struct DAGAMEPLAY_API FDAItemProvenanceText
{
	/** Turns a region ID into its name. DAGameplay can't read the world's names; the UI passes FDAWorldNames. */
	using FPlaceNamer = TFunctionRef<FString(FName)>;

	/** "Crude", "Sound", "Fine", "Masterwork". */
	static FText QualityName(EDACraftQualityTier Quality);

	/** "Fine work by Edda, made in Coldford". Empty for an unset mark. */
	static FText MakerLine(const FDAItemProvenance& Provenance, FPlaceNamer PlaceName);

	/** "Taken from the remains of Bram by Wulf, in Coldford." */
	static FText EventLine(const FDAProvenanceEvent& Event, FPlaceNamer PlaceName);

	/** Maker line then one line per event, newline separated. Empty for an unset mark. */
	static FText Describe(const FDAItemProvenance& Provenance, FPlaceNamer PlaceName);

	/** The same with places named after their IDs ("Region_OldMill" reads "Old Mill"). */
	static FText Describe(const FDAItemProvenance& Provenance);
};

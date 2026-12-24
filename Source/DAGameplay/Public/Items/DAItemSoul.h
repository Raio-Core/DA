// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Items/DAWeaponTypes.h"
#include "Misc/Guid.h"
#include "DAItemSoul.generated.h"

// What a crafted item keeps of the player who made it. Data only: nothing fills or reads any of this yet.
// The system, the sums and the order to build it in are in Docs/TDD/18-Soul-Of-The-Maker.md.

/**
 * How the maker played, as it stood when the item was made. Leanings run 0 to 255 with 128 for no leaning either way;
 * UDASoulRulesAsset says how many steps of that range count as different.
 */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAHabitImprint
{
	GENERATED_BODY()

	static constexpr uint8 Neutral = 128;

	/** 0 = waits between swings, 255 = swings the moment it can. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Soul|Habits")
	uint8 SwingTempo = Neutral;

	/** 0 = light attacks only, 255 = heavy attacks only. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Soul|Habits")
	uint8 BlowWeight = Neutral;

	/** 0 = parries everything, 255 = dodges everything. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Soul|Habits")
	uint8 Defence = Neutral;

	/** Side of the target most hits land on, as an eighth of a turn clockwise from its front: 0 = front, 4 = back. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Soul|Habits")
	uint8 AngleSector = 0;

	/** How strongly that side is favoured. 0 = every side alike, 255 = always that one. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Soul|Habits")
	uint8 AngleFocus = 0;

	/** The damage type dealt most. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Soul|Habits")
	EDADamageType DamageType = EDADamageType::Slash;

	/** How strongly that type is favoured. 0 = all alike, 255 = nothing else. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Soul|Habits")
	uint8 DamageFocus = 0;

	/** 0 = strips a node bare, 255 = takes little and lets it grow back. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Soul|Habits")
	uint8 GatherPatience = Neutral;

	/** Run of good crafts with this item's main material. 0 = none, 255 = the longest run that counts. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Soul|Habits")
	uint8 MaterialStreak = 0;

	bool operator==(const FDAHabitImprint& Other) const
	{
		return SwingTempo == Other.SwingTempo && BlowWeight == Other.BlowWeight && Defence == Other.Defence
			&& AngleSector == Other.AngleSector && AngleFocus == Other.AngleFocus && DamageType == Other.DamageType
			&& DamageFocus == Other.DamageFocus && GatherPatience == Other.GatherPatience && MaterialStreak == Other.MaterialStreak;
	}
	bool operator!=(const FDAHabitImprint& Other) const { return !(*this == Other); }
};

/** What someone did to a material on its way into an item. Saved as a number: add new ones at the end. */
UENUM(BlueprintType)
enum class EDACustodyKind : uint8
{
	None,
	/** Logged, mined, skinned or picked it. */
	Gathered,
	/** Smelted, sawn, tanned: turned it into another material. */
	Worked,
	/** Sold or handed it on. */
	Traded,
};

/** One pair of hands a material passed through. Names are copied at the time, as in FDAProvenanceEvent. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDACustodyLink
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Soul|Lineage")
	EDACustodyKind Kind = EDACustodyKind::None;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Soul|Lineage")
	FString Name;

	/** Identifies an account, like FDAItemProvenance::MakerKey: saved, never sent to clients. */
	UPROPERTY(NotReplicated, VisibleAnywhere, BlueprintReadOnly, Category = "Soul|Lineage")
	FString Key;

	bool operator==(const FDACustodyLink& Other) const
	{
		return Kind == Other.Kind && Name.Equals(Other.Name, ESearchCase::CaseSensitive) && Key.Equals(Other.Key, ESearchCase::CaseSensitive);
	}
	bool operator!=(const FDACustodyLink& Other) const { return !(*this == Other); }
};

/** Where one of the item's materials came from. When a craft uses several batches, the one that gave most counts. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAMaterialLineage
{
	GENERATED_BODY()

	/** The recipe input this is about, such as Item_IronIngot. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Soul|Lineage")
	FName MaterialId;

	/** Stable ID of the node or hunting ground. None when unknown. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Soul|Lineage")
	FName NodeId;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Soul|Lineage")
	FName RegionId;

	/** Name of an EDASeason value as it was gathered. A name, because DAGameplay can't see DASimulation's enums. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Soul|Lineage")
	FName Season;

	/** Name of an EDAWeatherState value as it was gathered. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Soul|Lineage")
	FName Weather;

	/** Whose hands it passed through, oldest first. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Soul|Lineage")
	TArray<FDACustodyLink> Custody;

	bool operator==(const FDAMaterialLineage& Other) const
	{
		return MaterialId == Other.MaterialId && NodeId == Other.NodeId && RegionId == Other.RegionId
			&& Season == Other.Season && Weather == Other.Weather && Custody == Other.Custody;
	}
	bool operator!=(const FDAMaterialLineage& Other) const { return !(*this == Other); }
};

/** What the maker chose, and when, at the forge or bench. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDACraftRitual
{
	GENERATED_BODY()

	/** One of FDASoulRules::Heats. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Soul|Ritual")
	FName Heat;

	/** One of FDASoulRules::Quenches. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Soul|Ritual")
	FName Quench;

	/** Timing game result. 0 = missed every beat, 255 = perfect. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Soul|Ritual")
	uint8 Timing = 0;

	/** Eighth of the lunar cycle: 0 = new moon, 4 = full. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Soul|Ritual")
	uint8 MoonPhase = 0;

	/** Name the maker whispered to it. Player text: only the server writes it, and only after its name filter passed it. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Soul|Ritual")
	FString WhisperedName;

	bool operator==(const FDACraftRitual& Other) const
	{
		return Heat == Other.Heat && Quench == Other.Quench && Timing == Other.Timing && MoonPhase == Other.MoonPhase
			&& WhisperedName.Equals(Other.WhisperedName, ESearchCase::CaseSensitive);
	}
	bool operator!=(const FDACraftRitual& Other) const { return !(*this == Other); }
};

/** A catalyst worked into the item (FDACraftCatalyst) and the trait it gave. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDASoulCatalyst
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Soul|Catalysts")
	FName CatalystId;

	/** One of FDASoulRules::CatalystTraits. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Soul|Catalysts")
	FName TraitId;

	/** Who took it from the beast. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Soul|Catalysts")
	FString HarvestedBy;

	bool operator==(const FDASoulCatalyst& Other) const
	{
		return CatalystId == Other.CatalystId && TraitId == Other.TraitId && HarvestedBy.Equals(Other.HarvestedBy, ESearchCase::CaseSensitive);
	}
	bool operator!=(const FDASoulCatalyst& Other) const { return !(*this == Other); }
};

/** One of the item's affinities, asleep or awake. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDASoulAffinity
{
	GENERATED_BODY()

	/** One of FDASoulRules::Affinities. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Soul|Affinities")
	FName AffinityId;

	/** Uses by its maker that wake it. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Soul|Affinities")
	int32 UsesToWake = 0;

	bool operator==(const FDASoulAffinity& Other) const { return AffinityId == Other.AffinityId && UsesToWake == Other.UsesToWake; }
	bool operator!=(const FDASoulAffinity& Other) const { return !(*this == Other); }
};

/**
 * Everything an item keeps of its maker. It sits in the maker's mark (FDAItemProvenance::Soul), so it goes wherever the
 * item goes. Only the server writes it. What clients need all the time (looks, name, awake affinities) is replicated;
 * lineage and counts are for the inspect window to ask for, and sleeping affinities must never reach a client.
 */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAItemSoul
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Soul")
	FDAHabitImprint Habits;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Soul")
	FDACraftRitual Ritual;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Soul")
	TArray<FDASoulCatalyst> Catalysts;

	/** The strokes of the inscribed glyph, 3 bits each, worked out once at the craft: clients don't have the lineage it needs. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Soul")
	FGuid Glyph;

	/** Affinities that have woken, in the order they did. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Soul")
	TArray<FDASoulAffinity> Awake;

	/** Affinities nobody knows about yet. Server only: in a client's memory they would be no secret. */
	UPROPERTY(NotReplicated, VisibleAnywhere, BlueprintReadOnly, Category = "Soul")
	TArray<FDASoulAffinity> Sleeping;

	/** One entry per recipe input that has a known origin. */
	UPROPERTY(NotReplicated, VisibleAnywhere, BlueprintReadOnly, Category = "Soul")
	TArray<FDAMaterialLineage> Lineage;

	/** Times its maker used it: what wakes affinities. */
	UPROPERTY(NotReplicated, VisibleAnywhere, BlueprintReadOnly, Category = "Soul")
	int32 MakerUses = 0;

	/** Kills in anyone's hands. */
	UPROPERTY(NotReplicated, VisibleAnywhere, BlueprintReadOnly, Category = "Soul")
	int32 Kills = 0;

	bool operator==(const FDAItemSoul& Other) const
	{
		return Habits == Other.Habits && Ritual == Other.Ritual && Catalysts == Other.Catalysts && Glyph == Other.Glyph
			&& Awake == Other.Awake && Sleeping == Other.Sleeping && Lineage == Other.Lineage
			&& MakerUses == Other.MakerUses && Kills == Other.Kills;
	}
	bool operator!=(const FDAItemSoul& Other) const { return !(*this == Other); }
};

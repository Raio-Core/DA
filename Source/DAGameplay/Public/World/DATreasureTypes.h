// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Items/DAItemTypes.h"
#include "DATreasureTypes.generated.h"

struct FRandomStream;

/** Where a chest or a buried find stands. */
UENUM(BlueprintType)
enum class EDATreasureState : uint8
{
	/** Locked or still under the ground. */
	Closed,
	/** Opened, but what is inside did not fit the finder's bags and is waiting. */
	Open,
	/** Taken. */
	Empty,
};

/** One line of what may be inside. Rolled once, when the site is opened. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDATreasureItem
{
	GENERATED_BODY()

	FDATreasureItem() = default;
	FDATreasureItem(FName InItemId, int32 InMin, int32 InMax, float InChance = 1.f)
		: ItemId(InItemId), MinCount(InMin), MaxCount(InMax), Chance(InChance)
	{
	}

	/** An item asset, code preset or Items.json ID. Weapons and armour are refused: crafters make those. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Treasure")
	FName ItemId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Treasure", meta = (ClampMin = "1"))
	int32 MinCount = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Treasure", meta = (ClampMin = "1"))
	int32 MaxCount = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Treasure", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Chance = 1.f;
};

struct DAGAMEPLAY_API FDATreasureLogic
{
	/** Rolls each line once, in order, so the same stream gives the same find. */
	static TArray<FDAItemAmount> RollContents(TConstArrayView<FDATreasureItem> Lines, FRandomStream& Stream);
};

/**
 * Which sites have been emptied, and until when. Plain data keyed by the site's own saved ID, in real (UTC) time, so
 * a chest that takes hours to refill neither refills early nor pays out twice across a restart.
 */
struct DAGAMEPLAY_API FDATreasureLedger
{
	static constexpr uint32 SectionVersion = 1;
	static constexpr int64 Forever = 0;

	/** RefillsAt is UTC unix seconds, or Forever. */
	void MarkEmptied(FName SiteId, int64 RefillsAt);

	/** True if SiteId is empty at Now. OutRefillsAt is when that ends (Forever = never). */
	bool IsEmpty(FName SiteId, int64 Now, int64& OutRefillsAt) const;

	/** Drops sites that have refilled by Now, so the save does not grow for ever. */
	void Prune(int64 Now);

	int32 Num() const { return EmptyUntil.Num(); }

	void Write(TArray<uint8>& OutData) const;
	/** False, changing nothing, when the data is damaged or from an unknown version. */
	bool Read(uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError);

private:
	TMap<FName, int64> EmptyUntil;
};

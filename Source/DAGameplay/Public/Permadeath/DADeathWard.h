// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DADeathWard.generated.h"

/** Whose craft a ward is. Will be saved as a number: add new ones at the end. */
UENUM(BlueprintType)
enum class EDAWardTradition : uint8
{
	None,
	/** Sung into bronze by the Order of the Ashen Bell. The better chance, few charges. */
	AshenBell,
	/** Cut from a living white tree by the Rootwise. The lower chance, more charges. */
	Rootwise,
};

/** What a ward takes from its wearer when it saves them. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAWardSideEffects
{
	GENERATED_BODY()

	/** A scar for good. It costs no attributes; what scars do is in Docs/TDD/24-Death-As-Currency.md (PR 199). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ward")
	bool bScar = true;

	/** Levels lost from the wearer's best skill, below mastery too. They can be trained back. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ward")
	bool bRustBite = false;

	/** The Order knows the wearer on sight for some days, and guards are wary of them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ward")
	bool bMarkedByOrder = false;

	/** The maker is told that a ward of theirs was spent. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ward")
	bool bMakerFeelsPull = true;

	bool operator==(const FDAWardSideEffects& Other) const
	{
		return bScar == Other.bScar && bRustBite == Other.bRustBite && bMarkedByOrder == Other.bMarkedByOrder
			&& bMakerFeelsPull == Other.bMakerFeelsPull;
	}
	bool operator!=(const FDAWardSideEffects& Other) const { return !(*this == Other); }
};

/**
 * What makes one item a deathward. It is part of the item's maker's mark (FDAItemProvenance::DeathWard), so it goes wherever
 * the item goes, and the maker and quality are the mark's own MakerName, MakerKey and Quality.
 *
 * Data only: nothing makes, reads or saves one yet. The design is in Docs/TDD/20-Permadeath-And-Wards.md.
 */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDADeathWard
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ward")
	EDAWardTradition Tradition = EDAWardTradition::None;

	/** 0..1, fixed when it was made. Zone and debt are taken off when it is used, not here. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ward")
	float SaveChance = 0.f;

	/** Permanent deaths it can still be tried against. Every try costs one, whether or not it saves. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ward")
	int32 ChargesLeft = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ward")
	FDAWardSideEffects SideEffects;

	/** The dead wearer it was taken from, whose debt it carries. Empty when it carries none. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ward")
	FString DebtToName;

	bool IsSet() const { return Tradition != EDAWardTradition::None; }
	bool CarriesDebt() const { return !DebtToName.IsEmpty(); }

	bool operator==(const FDADeathWard& Other) const
	{
		return Tradition == Other.Tradition && SaveChance == Other.SaveChance && ChargesLeft == Other.ChargesLeft
			&& SideEffects == Other.SideEffects && DebtToName.Equals(Other.DebtToName, ESearchCase::CaseSensitive);
	}
	bool operator!=(const FDADeathWard& Other) const { return !(*this == Other); }
};

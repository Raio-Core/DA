// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "DASoulRules.generated.h"

class UStaticMesh;

/** The habits an item can take from its maker, one per leaning in FDAHabitImprint. */
UENUM(BlueprintType)
enum class EDAHabitAxis : uint8
{
	SwingTempo,
	BlowWeight,
	Defence,
	Angle,
	DamageType,
	GatherPatience,
	MaterialStreak,
};

/** How one habit counts. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAHabitAxisRule
{
	GENERATED_BODY()

	FDAHabitAxisRule() = default;
	FDAHabitAxisRule(EDAHabitAxis InAxis, int32 InSteps) : Axis(InAxis), Steps(InSteps) {}

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Habit")
	EDAHabitAxis Axis = EDAHabitAxis::SwingTempo;

	/** Off = items say nothing about this habit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Habit")
	bool bEnabled = true;

	/** How many strengths of this habit look and feel different. For Angle and Damage Type: of the focus on the favoured one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Habit", meta = (ClampMin = "2", ClampMax = "256"))
	int32 Steps = 16;

	/** Most this habit adds to the moves it is about, at its strongest. 0.01 = 1%. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Habit", meta = (ClampMin = "0.0", ClampMax = "0.1"))
	float MaxBonus = 0.01f;
};

/** A choice, trait or affinity: an ID that items keep, and what players read. Never rename the ID of one that has shipped. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDASoulOption
{
	GENERATED_BODY()

	FDASoulOption() = default;
	FDASoulOption(FName InId, const FText& InName) : Id(InId), DisplayName(InName) {}

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Soul")
	FName Id;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Soul")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Soul", meta = (MultiLine = "true"))
	FText Description;

	/** Most it adds to what it is about. 0 = looks and words only. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Soul", meta = (ClampMin = "0.0", ClampMax = "0.1"))
	float MaxBonus = 0.f;

	/** Colour it lays over the material. White = none. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Soul")
	FLinearColor Tint = FLinearColor::White;
};

/** The shapes one part of an item can take, such as its pommel. A habit picks which. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDASoulLookPart
{
	GENERATED_BODY()

	/** Socket on the item's mesh the part goes on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Looks")
	FName Socket;

	/** The habit that picks the shape: its weakest leaning takes the first, its strongest the last. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Looks")
	EDAHabitAxis PickedBy = EDAHabitAxis::SwingTempo;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Looks")
	TArray<TSoftObjectPtr<UStaticMesh>> Shapes;
};

/** Everything designers can change about the maker's soul. All numbers are proposals (Docs/TDD/18-Soul-Of-The-Maker.md). */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDASoulRules
{
	GENERATED_BODY()

	FDASoulRules();

	/** Off = new gear gets a maker's mark and no soul. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Soul")
	bool bEnabled = false;

	/** Most that habits, traits and affinities may add to any one stat together. 0.03 = 3%. Quality is on top. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Soul", meta = (ClampMin = "0.0", ClampMax = "0.25"))
	float MaxTotalBonus = 0.03f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Habits", meta = (TitleProperty = "Axis"))
	TArray<FDAHabitAxisRule> Habits;

	/** Moves of a kind to watch before that habit counts. Until then it stays neutral. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Habits", meta = (ClampMin = "1"))
	int32 MinSamples = 100;

	/** Moves after which an old one counts half, so habits follow how someone plays now. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Habits", meta = (ClampMin = "1"))
	int32 HalfLifeSamples = 1000;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lineage")
	bool bRecordLineage = true;

	/** Hands kept per material. Past this the middle ones fall out, never the first. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lineage", meta = (ClampMin = "1", ClampMax = "16", EditCondition = "bRecordLineage"))
	int32 MaxCustodyLinks = 4;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ritual", meta = (TitleProperty = "Id"))
	TArray<FDASoulOption> Heats;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ritual", meta = (TitleProperty = "Id"))
	TArray<FDASoulOption> Quenches;

	/** How many results of the timing game look and feel different. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ritual", meta = (ClampMin = "2", ClampMax = "256"))
	int32 TimingSteps = 16;

	/** Off = the moon over the forge changes nothing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ritual")
	bool bMoonMatters = true;

	/** Let makers name their work. Leave off until the server has a name filter: it has none today. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ritual")
	bool bWhisperedNames = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ritual", meta = (ClampMin = "1", ClampMax = "48", EditCondition = "bWhisperedNames"))
	int32 MaxNameChars = 24;

	/** Catalysts one craft can take. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Catalysts", meta = (ClampMin = "0", ClampMax = "8"))
	int32 CatalystSlots = 3;

	/** Traits catalysts give. IDs match FDACraftCatalyst::TraitTag. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Catalysts", meta = (TitleProperty = "Id"))
	TArray<FDASoulOption> CatalystTraits;

	/** Affinities an item can hide. Empty = nothing ever wakes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Affinities", meta = (TitleProperty = "Id"))
	TArray<FDASoulOption> Affinities;

	/** Maker's uses that wake the first, second and third affinity. How many entries there are is how many an item hides. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Affinities")
	TArray<int32> UsesToWake;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Looks", meta = (TitleProperty = "Socket"))
	TArray<FDASoulLookPart> LookParts;

	/** Inscribe the glyph on the item. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Looks")
	bool bShowGlyph = true;
};

/**
 * The soul rules as an asset. Make one with Miscellaneous > Data Asset under Content/DarkAge and pick it in Project
 * Settings > DarkAge Crafting > Soul Rules. Nothing reads it yet.
 */
UCLASS(BlueprintType, meta = (DisplayName = "DarkAge Soul Rules"))
class DAGAMEPLAY_API UDASoulRulesAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Soul", meta = (ShowOnlyInnerProperties))
	FDASoulRules Rules;
};

// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DACharacterTypes.generated.h"

/** Which set of bodies a character uses. Changes how they look and nothing else. */
UENUM(BlueprintType)
enum class EDACharacterSex : uint8
{
	Female,
	Male,
};

/** The option picked in one look slot, for example Cloak = Cloak_Wolf. Both are IDs from CharacterCreation.json. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDALookChoice
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character")
	FName Slot;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character")
	FName Option;

	bool operator==(const FDALookChoice& Other) const { return Slot == Other.Slot && Option == Other.Option; }
};

/**
 * How a character looks. Holds IDs, never asset paths, so a client can't make other players load anything the data
 * file doesn't offer, and art can be swapped without touching saves.
 */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDACharacterLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character")
	EDACharacterSex Sex = EDACharacterSex::Female;

	/** Body size in percent. Only the visible mesh is scaled: capsule, reach and speed are the same for everyone. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character")
	uint8 HeightPercent = 100;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character")
	TArray<FDALookChoice> Choices;

	/** The option picked for a slot, or None. */
	FName FindChoice(FName Slot) const
	{
		const FDALookChoice* Found = Choices.FindByPredicate([Slot](const FDALookChoice& C) { return C.Slot == Slot; });
		return Found ? Found->Option : FName();
	}

	bool operator==(const FDACharacterLook& Other) const
	{
		return Sex == Other.Sex && HeightPercent == Other.HeightPercent && Choices == Other.Choices;
	}
};

/** What a player asks for when they create a character. Nothing in it is trusted until the server has checked it. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDACharacterRequest
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character")
	FString CharacterName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character")
	FName Homeland;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character")
	FDACharacterLook Look;
};

/** A created character. Everyone nearby sees it. An empty name means the player has not created one. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDACharacterProfile
{
	GENERATED_BODY()

	/** Made by the server once and never reused, so an online database can key characters by it later. */
	UPROPERTY(NotReplicated)
	FGuid CharacterId;

	/** Unix seconds. */
	UPROPERTY(NotReplicated)
	int64 CreatedAt = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Character")
	FString CharacterName;

	UPROPERTY(BlueprintReadOnly, Category = "Character")
	FName Homeland;

	UPROPERTY(BlueprintReadOnly, Category = "Character")
	FDACharacterLook Look;

	bool IsCreated() const { return !CharacterName.IsEmpty(); }
};

/** The server's answer to a creation request. */
UENUM(BlueprintType)
enum class EDACharacterCreateResult : uint8
{
	Success,
	/** This player already has a character. */
	AlreadyCreated,
	/** Too short, too long, or characters that are not allowed. */
	BadName,
	/** Someone else has this name, or it is reserved. */
	NameTaken,
	BadHomeland,
	/** An option that does not exist or does not belong to the chosen homeland. */
	BadLook,
	/** The player's save is not loaded, or could not be. */
	NotReady,
	TooManyRequests,
};

// ---- Content/DarkAge/Data/CharacterCreation.json ----

/** Where a character grew up. Gives a small head start in some skills and never locks anything. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAHomelandDef
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Character")
	FName Id;

	UPROPERTY(BlueprintReadOnly, Category = "Character")
	FString Name;

	UPROPERTY(BlueprintReadOnly, Category = "Character")
	FString Description;

	/** Skills that start HomelandSkillLevels higher. */
	UPROPERTY(BlueprintReadOnly, Category = "Character")
	TArray<FName> Skills;
};

/**
 * One body mesh. Several share a sex: the one whose Family the player's face option names is tried first, then the
 * rest in file order, and the first that is installed and can play the player's animations is used.
 */
USTRUCT()
struct DAGAMEPLAY_API FDACharacterBodyDef
{
	GENERATED_BODY()

	UPROPERTY()
	FName Family;

	UPROPERTY()
	EDACharacterSex Sex = EDACharacterSex::Female;

	UPROPERTY()
	FString Mesh;

	/** Replaces {Set} in clothing paths: the folder with clothes cut for this body. */
	UPROPERTY()
	FString ClothesSet;

	/** Pieces the body always needs, such as a head that comes as its own mesh. */
	UPROPERTY()
	TArray<FString> Parts;

	/** Text swapped inside clothing paths, for a set that names a piece differently. */
	UPROPERTY()
	TMap<FString, FString> Rename;
};

USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDALookOptionDef
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Character")
	FName Id;

	UPROPERTY(BlueprintReadOnly, Category = "Character")
	FString Name;

	/** Empty = everyone. Otherwise only characters from these homelands. */
	UPROPERTY(BlueprintReadOnly, Category = "Character")
	TArray<FName> Homelands;

	/** Skeletal meshes to wear; {Set} becomes the body's ClothesSet. */
	UPROPERTY()
	TArray<FString> Meshes;

	/** For face options: the body family to use. */
	UPROPERTY()
	FName BodyFamily;
};

/** One row of the creation screen. The first option open to the character is the default. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDALookSlotDef
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Character")
	FName Id;

	UPROPERTY(BlueprintReadOnly, Category = "Character")
	FString Name;

	UPROPERTY(BlueprintReadOnly, Category = "Character")
	TArray<FDALookOptionDef> Options;
};

/** The whole file: every choice character creation offers. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDACharacterCreationData
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Character")
	int32 HomelandSkillLevels = 5;

	UPROPERTY(BlueprintReadOnly, Category = "Character")
	int32 MinHeightPercent = 94;

	UPROPERTY(BlueprintReadOnly, Category = "Character")
	int32 MaxHeightPercent = 106;

	/** Names nobody may take. Compared like any other name: case, spaces, hyphens and apostrophes don't matter. */
	UPROPERTY()
	TArray<FString> ReservedNames;

	UPROPERTY(BlueprintReadOnly, Category = "Character")
	TArray<FDAHomelandDef> Homelands;

	UPROPERTY()
	TArray<FDACharacterBodyDef> Bodies;

	/** Clothes every new character wears. */
	UPROPERTY()
	TArray<FString> BaseClothes;

	UPROPERTY(BlueprintReadOnly, Category = "Character")
	TArray<FDALookSlotDef> Slots;

	const FDAHomelandDef* FindHomeland(FName Id) const
	{
		return Homelands.FindByPredicate([Id](const FDAHomelandDef& H) { return H.Id == Id; });
	}
	const FDALookSlotDef* FindSlot(FName Id) const
	{
		return Slots.FindByPredicate([Id](const FDALookSlotDef& S) { return S.Id == Id; });
	}
};

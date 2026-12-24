// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Combat/DACombatCues.h"
#include "Items/DAWeaponTypes.h"
#include "DABodySounds.generated.h"

class USoundBase;

/** How much air a weapon moves. */
UENUM(BlueprintType)
enum class EDASwingWeight : uint8
{
	Light,
	Medium,
	Heavy,
	/** A string let loose. */
	Shot,
};

/** What is underfoot. Names are the ids in Audio.json ("Step.Grass.Walk"). */
UENUM(BlueprintType)
enum class EDAFootSurface : uint8
{
	Grass,
	Dirt,
	Stone,
	Wood,
	Mud,
	Snow,
	Gravel,
	Sand,
	Metal,
	Leaves,
};

UENUM(BlueprintType)
enum class EDAStepKind : uint8
{
	Walk,
	Jog,
	Run,
	Jump,
	Land,
};

UENUM(BlueprintType)
enum class EDAVoiceLine : uint8
{
	/** The grunt of a dodge roll. */
	Dodge,
	Hurt,
	Death,
	/** Out of stamina. */
	Breath,
};

/** Sounds for one occasion. One is picked at random. Empty = the ones in Content/DarkAge/Data/Audio.json. */
USTRUCT(BlueprintType)
struct DAAUDIO_API FDASoundSlot
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound")
	TArray<TSoftObjectPtr<USoundBase>> Sounds;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound", meta = (ClampMin = "0.0", ClampMax = "4.0"))
	float Volume = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound", meta = (ClampMin = "0.1", ClampMax = "4.0"))
	float PitchMin = 0.95f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound", meta = (ClampMin = "0.1", ClampMax = "4.0"))
	float PitchMax = 1.05f;
};

USTRUCT(BlueprintType)
struct DAAUDIO_API FDAFootstepSounds
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Footsteps")
	FDASoundSlot Walk;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Footsteps")
	FDASoundSlot Jog;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Footsteps")
	FDASoundSlot Run;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Footsteps")
	FDASoundSlot Jump;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Footsteps")
	FDASoundSlot Land;

	const FDASoundSlot& Get(EDAStepKind Kind) const;
};

USTRUCT(BlueprintType)
struct DAAUDIO_API FDAVoiceSounds
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Voice")
	FDASoundSlot Dodge;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Voice")
	FDASoundSlot Hurt;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Voice")
	FDASoundSlot Death;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Voice")
	FDASoundSlot Breath;

	const FDASoundSlot& Get(EDAVoiceLine Line) const;
};

/** Ground without a physical surface is told by name: its physical material, mesh or first material. */
USTRUCT(BlueprintType)
struct DAAUDIO_API FDASurfaceNameRule
{
	GENERATED_BODY()

	/** Part of the name, any case ("plank"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Surface")
	FString NameContains;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Surface")
	EDAFootSurface Surface = EDAFootSurface::Stone;
};

/** Which sound a moving, fighting body makes, as pure functions. No world, no audio device: testable. */
struct DAAUDIO_API FDABodySoundRules
{
	/** Weights wins over the built-in weight of a weapon kind. A heavy attack goes one step up if bHeavyStepsUp. */
	static EDASwingWeight SwingWeight(EDAWeaponKind Kind, bool bHeavy, const TMap<EDAWeaponKind, EDASwingWeight>& Weights, bool bHeavyStepsUp);

	static EDAStepKind Gait(float Speed, float JogSpeed, float RunSpeed);

	/** The first rule that fits any of Names, in the order of the rules. */
	static TOptional<EDAFootSurface> SurfaceFromNames(TConstArrayView<FString> Names, TConstArrayView<FDASurfaceNameRule> Rules);

	/** Open ground under rain or snow (0..1 each): soft ground turns to mud, and snow lies on everything. */
	static EDAFootSurface InWeather(EDAFootSurface Surface, float Rain, float Snow, float MudFromRain, float SnowFromSnow);

	/** The surface whose steps stand in when this one has no sounds. Itself at the end of the line. */
	static EDAFootSurface StandIn(EDAFootSurface Surface);

	/** What a blow into that surface sounds like. */
	static EDAImpactMaterial ImpactOn(EDAFootSurface Surface);

	/** Voices in the order to try them: the one Seed picks, then the rest of the list. */
	static TArray<FName> VoiceOrder(TConstArrayView<FName> Voices, uint32 Seed);

	// ---- Ids in Audio.json ----

	static FName SwingId(EDASwingWeight Weight);
	static FName ImpactId(EDAImpactMaterial Material);
	static FName ParryId();
	static FName StepId(EDAFootSurface Surface, EDAStepKind Kind);
	static FName ArmourId(EDAArmourClass Armour);
	static FName VoiceId(FName Voice, EDAVoiceLine Line);
};

/** Out of breath below one level of stamina, and until it is back above another. */
struct DAAUDIO_API FDABreath
{
	/** True while breathing hard. StaminaFraction is 0..1. */
	bool Update(float StaminaFraction, float Threshold, float Recovered);
	bool IsWinded() const { return bWinded; }

private:
	bool bWinded = false;
};

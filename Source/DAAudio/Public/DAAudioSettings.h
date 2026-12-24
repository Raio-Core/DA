// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Chaos/ChaosEngineInterface.h"
#include "DABodySounds.h"
#include "DAMusic.h"
#include "DAMusicSet.h"
#include "Engine/DeveloperSettings.h"
#include "DAAudioSettings.generated.h"

/**
 * Project Settings > Game > DarkAge Audio. Saved to Config/DefaultGame.ini. Which sound plays when is data:
 * Content/DarkAge/Data/Audio.json, and for music the Music Set asset below.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DarkAge Audio"))
class DAAUDIO_API UDAAudioSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UDAAudioSettings();

	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	UPROPERTY(Config, EditAnywhere, Category = "Ambience")
	bool bAmbienceEnabled = true;

	/** The mix, before the player's own ambience slider. */
	UPROPERTY(Config, EditAnywhere, Category = "Ambience", meta = (ClampMin = "0.0", ClampMax = "2.0"))
	float AmbienceVolume = 0.7f;

	/** How long a sound of the surroundings takes to come and go, and how far a loop overlaps itself. */
	UPROPERTY(Config, EditAnywhere, Category = "Ambience", meta = (ClampMin = "0.1", Units = "s"))
	float AmbienceFadeSeconds = 5.f;

	/** Town sounds fade out over this distance beyond a settlement's radius. */
	UPROPERTY(Config, EditAnywhere, Category = "Ambience", meta = (ClampMin = "0.0", Units = "cm"))
	float TownFadeDistance = 4000.f;

	/** Sounds with a direction (a crow, an owl) can be heard this far away. */
	UPROPERTY(Config, EditAnywhere, Category = "Ambience", meta = (ClampMin = "100.0", Units = "cm"))
	float OneShotFalloff = 8000.f;

	UPROPERTY(Config, EditAnywhere, Category = "Music")
	bool bMusicEnabled = true;

	/** The mix, before the player's own music slider. */
	UPROPERTY(Config, EditAnywhere, Category = "Music", meta = (ClampMin = "0.0", ClampMax = "2.0"))
	float MusicVolume = 0.5f;

	/** Which tracks play in which state. A state it leaves out, or no asset at all, uses Audio.json. */
	UPROPERTY(Config, EditAnywhere, Category = "Music")
	TSoftObjectPtr<UDAMusicSet> MusicSet = TSoftObjectPtr<UDAMusicSet>(FSoftObjectPath(TEXT("/Game/DarkAge/Music/DA_MusicSet.DA_MusicSet")));

	/** Ambience is multiplied by this while fight music plays, to leave it room. */
	UPROPERTY(Config, EditAnywhere, Category = "Music", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float AmbienceInFights = 0.6f;

	UPROPERTY(Config, EditAnywhere, Category = "Music", meta = (ShowOnlyInnerProperties))
	FDAMusicRules Music;

	// ---- Bodies: swings, impacts, footsteps, armour, voices. The player's Effects and Voice sliders come on top. ----

	UPROPERTY(Config, EditAnywhere, Category = "Effects")
	bool bEffectsEnabled = true;

	/** The mix for everything a body does, before the player's own sliders. */
	UPROPERTY(Config, EditAnywhere, Category = "Effects", meta = (ClampMin = "0.0", ClampMax = "2.0"))
	float EffectsVolume = 0.8f;

	/** Swings, blows and voices carry this far. */
	UPROPERTY(Config, EditAnywhere, Category = "Effects", meta = (ClampMin = "100.0", Units = "cm"))
	float EffectsDistance = 4000.f;

	/** Other characters' sounds playing at once. Beyond it new ones are left out; your own always play. */
	UPROPERTY(Config, EditAnywhere, Category = "Effects", meta = (ClampMin = "1", ClampMax = "128"))
	int32 MaxEffects = 32;

	/** Load every sound in Audio.json's Effects at the start. Off = the first use of each may come late or not at all. */
	UPROPERTY(Config, EditAnywhere, Category = "Effects")
	bool bPreloadEffects = true;

	// ---- Swings ----

	UPROPERTY(Config, EditAnywhere, Category = "Swings")
	bool bSwingsEnabled = true;

	UPROPERTY(Config, EditAnywhere, Category = "Swings", meta = (ClampMin = "0.0", ClampMax = "4.0"))
	float SwingVolume = 0.8f;

	/** The whoosh starts this long before the blow lands. */
	UPROPERTY(Config, EditAnywhere, Category = "Swings", meta = (ClampMin = "0.0", Units = "s"))
	float SwingLeadSeconds = 0.15f;

	/** Which weight each kind of weapon swings with. */
	UPROPERTY(Config, EditAnywhere, Category = "Swings")
	TMap<EDAWeaponKind, EDASwingWeight> SwingWeights;

	/** A heavy attack sounds one weight heavier. */
	UPROPERTY(Config, EditAnywhere, Category = "Swings")
	bool bHeavyAttackStepsUp = true;

	/** Enemies (not animals) are heard swinging too. */
	UPROPERTY(Config, EditAnywhere, Category = "Swings")
	bool bEnemySwings = true;

	/** Sounds for one weapon, by item ID (Item_IronSword). Wins over the two below. */
	UPROPERTY(Config, EditAnywhere, Category = "Swings")
	TMap<FName, FDASoundSlot> SwingByWeaponItem;

	/** Sounds for a kind of weapon. Wins over the weight. */
	UPROPERTY(Config, EditAnywhere, Category = "Swings")
	TMap<EDAWeaponKind, FDASoundSlot> SwingByWeaponKind;

	UPROPERTY(Config, EditAnywhere, Category = "Swings")
	TMap<EDASwingWeight, FDASoundSlot> SwingByWeight;

	// ---- Impacts ----

	UPROPERTY(Config, EditAnywhere, Category = "Impacts")
	bool bImpactsEnabled = true;

	UPROPERTY(Config, EditAnywhere, Category = "Impacts", meta = (ClampMin = "0.0", ClampMax = "4.0"))
	float ImpactVolume = 1.f;

	/** Heavy blows are louder by this. */
	UPROPERTY(Config, EditAnywhere, Category = "Impacts", meta = (ClampMin = "0.0", ClampMax = "4.0"))
	float HeavyImpactScale = 1.3f;

	UPROPERTY(Config, EditAnywhere, Category = "Impacts")
	TMap<EDAImpactMaterial, FDASoundSlot> ImpactByMaterial;

	/** Any blow turned aside, whatever was in hand. */
	UPROPERTY(Config, EditAnywhere, Category = "Impacts")
	FDASoundSlot Parry;

	// ---- Footsteps ----

	UPROPERTY(Config, EditAnywhere, Category = "Footsteps")
	bool bFootstepsEnabled = true;

	UPROPERTY(Config, EditAnywhere, Category = "Footsteps", meta = (ClampMin = "0.0", ClampMax = "4.0"))
	float FootstepVolume = 0.6f;

	/** Your own steps are scaled by this on top. */
	UPROPERTY(Config, EditAnywhere, Category = "Footsteps", meta = (ClampMin = "0.0", ClampMax = "4.0"))
	float OwnFootstepScale = 0.7f;

	UPROPERTY(Config, EditAnywhere, Category = "Footsteps", meta = (ClampMin = "100.0", Units = "cm"))
	float FootstepDistance = 2000.f;

	/** Only this many characters, the nearest, have footsteps. */
	UPROPERTY(Config, EditAnywhere, Category = "Footsteps", meta = (ClampMin = "0", ClampMax = "64"))
	int32 MaxWalkers = 12;

	/** Ground speed from which steps count as jogging and as running. */
	UPROPERTY(Config, EditAnywhere, Category = "Footsteps", meta = (ClampMin = "0.0", Units = "cm/s"))
	float JogSpeed = 250.f;
	UPROPERTY(Config, EditAnywhere, Category = "Footsteps", meta = (ClampMin = "0.0", Units = "cm/s"))
	float RunSpeed = 550.f;

	/** Ground covered between two steps. */
	UPROPERTY(Config, EditAnywhere, Category = "Footsteps", meta = (ClampMin = "10.0", Units = "cm"))
	float WalkStride = 80.f;
	UPROPERTY(Config, EditAnywhere, Category = "Footsteps", meta = (ClampMin = "10.0", Units = "cm"))
	float JogStride = 145.f;
	UPROPERTY(Config, EditAnywhere, Category = "Footsteps", meta = (ClampMin = "10.0", Units = "cm"))
	float RunStride = 190.f;

	/** Own sounds for a surface. Anything left empty comes from Audio.json. */
	UPROPERTY(Config, EditAnywhere, Category = "Footsteps")
	TMap<EDAFootSurface, FDAFootstepSounds> FootstepsBySurface;

	/** Looked at first: the Surface Type of the ground's physical material. Names are in Project Settings > Physics. */
	UPROPERTY(Config, EditAnywhere, Category = "Footsteps|Surfaces")
	TMap<TEnumAsByte<EPhysicalSurface>, EDAFootSurface> PhysicalSurfaces;

	/** Looked at next, top to bottom. */
	UPROPERTY(Config, EditAnywhere, Category = "Footsteps|Surfaces")
	TArray<FDASurfaceNameRule> SurfaceNames;

	/** Landscape that neither of them knows. */
	UPROPERTY(Config, EditAnywhere, Category = "Footsteps|Surfaces")
	EDAFootSurface DefaultGround = EDAFootSurface::Grass;

	/** Meshes that neither of them knows: mostly floors. */
	UPROPERTY(Config, EditAnywhere, Category = "Footsteps|Surfaces")
	EDAFootSurface DefaultMesh = EDAFootSurface::Wood;

	/** Rain this strong turns soft landscape to mud underfoot. Above 1 = never. */
	UPROPERTY(Config, EditAnywhere, Category = "Footsteps|Surfaces", meta = (ClampMin = "0.0", ClampMax = "2.0"))
	float MudFromRain = 0.5f;

	/** Snowfall this strong puts snow on the landscape underfoot. Above 1 = never. */
	UPROPERTY(Config, EditAnywhere, Category = "Footsteps|Surfaces", meta = (ClampMin = "0.0", ClampMax = "2.0"))
	float SnowFromSnowfall = 0.4f;

	// ---- Armour ----

	/** Clatter with every step, landing and roll, by the heaviest armour worn. */
	UPROPERTY(Config, EditAnywhere, Category = "Armour")
	bool bArmourClatterEnabled = true;

	UPROPERTY(Config, EditAnywhere, Category = "Armour", meta = (ClampMin = "0.0", ClampMax = "4.0"))
	float ArmourClatterVolume = 0.35f;

	/** On top of the volume above. A class that is missing here counts as 1. */
	UPROPERTY(Config, EditAnywhere, Category = "Armour")
	TMap<EDAArmourClass, float> ArmourClassVolume;

	/**
	 * Townspeople wear clothes, not items, so what they clatter like is set here: by trade (Soldier, Smith), or by
	 * archetype ID for archetypes made as assets. Anyone missing here makes no sound.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Armour")
	TMap<FName, EDAArmourClass> NpcArmourByRole;

	/** Own sounds for an armour class. Cloth and leather are silent until they get some. */
	UPROPERTY(Config, EditAnywhere, Category = "Armour")
	TMap<EDAArmourClass, FDASoundSlot> ArmourClatter;

	// ---- Breath: only your own, as other players' stamina is not sent to you. ----

	UPROPERTY(Config, EditAnywhere, Category = "Breath")
	bool bBreathEnabled = true;

	/** Breathing hard starts below this share of stamina... */
	UPROPERTY(Config, EditAnywhere, Category = "Breath", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float BreathThreshold = 0.25f;

	/** ...and stops above this one. */
	UPROPERTY(Config, EditAnywhere, Category = "Breath", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float BreathRecovered = 0.4f;

	UPROPERTY(Config, EditAnywhere, Category = "Breath", meta = (ClampMin = "0.0", ClampMax = "4.0"))
	float BreathVolume = 0.5f;

	/** Silence between one breath sound and the next. */
	UPROPERTY(Config, EditAnywhere, Category = "Breath", meta = (ClampMin = "0.0", Units = "s"))
	float BreathPauseSeconds = 0.4f;

	// ---- Voices ----

	UPROPERTY(Config, EditAnywhere, Category = "Voices")
	bool bDodgeGrunts = true;

	UPROPERTY(Config, EditAnywhere, Category = "Voices")
	bool bDeathSounds = true;

	/** How often a blow that gets past the guard draws a cry. */
	UPROPERTY(Config, EditAnywhere, Category = "Voices", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float HurtChance = 0.6f;

	/** One character doesn't cry out more often than this. */
	UPROPERTY(Config, EditAnywhere, Category = "Voices", meta = (ClampMin = "0.0", Units = "s"))
	float HurtCooldownSeconds = 0.8f;

	UPROPERTY(Config, EditAnywhere, Category = "Voices", meta = (ClampMin = "0.0", ClampMax = "4.0"))
	float VoiceVolume = 0.8f;

	/** Voices shared out among characters; each keeps its own. A name here is "Voice.<name>.<line>" in Audio.json. */
	UPROPERTY(Config, EditAnywhere, Category = "Voices")
	TArray<FName> MaleVoices;
	UPROPERTY(Config, EditAnywhere, Category = "Voices")
	TArray<FName> FemaleVoices;
	/** The Rootrot's own. Animals have none; give them Death Sounds on their enemy definition. */
	UPROPERTY(Config, EditAnywhere, Category = "Voices")
	TArray<FName> MonsterVoices;

	/** Own sounds for a voice, by its name. */
	UPROPERTY(Config, EditAnywhere, Category = "Voices")
	TMap<FName, FDAVoiceSounds> VoiceSounds;
};

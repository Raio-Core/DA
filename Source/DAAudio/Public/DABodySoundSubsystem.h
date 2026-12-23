// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DABodySounds.h"
#include "Subsystems/WorldSubsystem.h"
#include "DABodySoundSubsystem.generated.h"

class ACharacter;
class USoundAttenuation;
class USoundBase;
struct FDASoundLibrary;
struct FStreamableHandle;

/**
 * The sounds bodies make: footsteps, armour, swings, blows, rolls, hard breathing and dying. Runs only where there is a
 * screen. Steps, landings, deaths and enemy swings are worked out from what this machine already sees of each character;
 * player swings, rolls and blows arrive as cues (UDACombatCueComponent).
 *
 * Tuning and sounds: Project Settings > DarkAge Audio, then "Effects" in Content/DarkAge/Data/Audio.json.
 * To see what plays: console variable da.Audio.DebugBody 1.
 */
UCLASS()
class DAAUDIO_API UDABodySoundSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual void Deinitialize() override;

private:
	/** One sound picked for an occasion. No path = nothing to play. */
	struct FPick
	{
		FSoftObjectPath Path;
		float Volume = 1.f;
		float Pitch = 1.f;
	};

	enum class EFalloff : uint8 { Near, Far };

	/** A character this client hears. */
	struct FBody
	{
		TWeakObjectPtr<ACharacter> Character;
		FVector LastLocation = FVector::ZeroVector;
		/** Ground covered since the last step. */
		float Travelled = 0.f;
		float AirSeconds = 0.f;
		float FallSpeed = 0.f;
		bool bGrounded = true;
		bool bDead = false;
		/** Near enough to have footsteps. */
		bool bWalks = false;
		/** Four legs, no boots, no voice. */
		bool bAnimal = false;
		bool bMine = false;
		int32 TelegraphSerial = 0;
		EDAArmourClass Armour = EDAArmourClass::None;
		TArray<FName> Voices;
		double NextHurt = 0.0;
	};

	/** A sound that waits for its moment, or for its file. */
	struct FPending
	{
		FPick Pick;
		TSharedPtr<FStreamableHandle> Handle;
		FVector Location = FVector::ZeroVector;
		/** Set: play where this character is by then. */
		TWeakObjectPtr<ACharacter> Follow;
		/** A swing: called off if the character dies or staggers before it is due. */
		bool bNeedsAlive = false;
		bool bMine = false;
		/** The next breath waits for this one to end. */
		bool bBreath = false;
		EFalloff Falloff = EFalloff::Far;
		double PlayAt = 0.0;
	};

	void OnCue(AActor& Actor, const FDACombatCue& Cue);

	/** Finds who is near, and what they wear and sound like. */
	void GatherBodies(const FVector& Listener);
	void Describe(FBody& Body) const;
	FBody* FindBody(const AActor* Actor);

	void TickBody(FBody& Body, float DeltaTime);
	void TickBreath(float DeltaTime);
	void TickPending();

	void PlayStep(const FBody& Body, EDAStepKind Kind, float Scale);
	void PlayArmour(const FBody& Body, float Scale);
	/** Plays the first of the character's voices that has the line. */
	bool PlayVoice(const FBody& Body, EDAVoiceLine Line, float Scale);
	void PlaySwing(ACharacter& Character, const FDACombatCue& Cue, bool bMine);
	void PlayImpact(EDAImpactMaterial Material, bool bParried, bool bHeavy, const FVector& Location, bool bMine);

	EDAFootSurface SurfaceBelow(const ACharacter& Character) const;
	EDAFootSurface SurfaceOf(const FHitResult& Hit) const;

	/** From the designer's slot if it has sounds, else from Audio.json. False when neither has any. */
	bool PickSound(const FDASoundSlot* Slot, FName EffectId, FPick& Out);
	void Queue(FPending&& Pending, float Volume);
	TSharedPtr<FStreamableHandle> Load(const FSoftObjectPath& Path);
	void Start(const FPending& Pending, USoundBase& Sound);
	USoundAttenuation* GetAttenuation(EFalloff Falloff);

	UPROPERTY(Transient)
	TObjectPtr<USoundAttenuation> NearAttenuation;

	UPROPERTY(Transient)
	TObjectPtr<USoundAttenuation> FarAttenuation;

	TArray<FBody> Bodies;
	TArray<FPending> PendingSounds;
	/** Keeps every sound used so far loaded, so the next one is on time. */
	TMap<FSoftObjectPath, TSharedPtr<FStreamableHandle>> Loaded;
	/** When each of the others' sounds now playing ends. */
	TArray<double> PlayingUntil;

	FDABreath Breath;
	double NextBreath = 0.0;
	FRandomStream Random;
	FDelegateHandle CueHandle;
	float SecondsSinceGather = 1.0e6f;
};

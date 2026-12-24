// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAMusic.h"
#include "DASoundscape.h"
#include "Subsystems/WorldSubsystem.h"
#include "DAAudioSubsystem.generated.h"

class ADATownBell;
class UAudioComponent;
class USoundAttenuation;
class USoundBase;
struct FDASoundLibrary;
struct FStreamableHandle;

/**
 * Plays the world's ambience and music for the local player. Runs only where there is a screen (never on a dedicated
 * server) and only reads: the sky and weather on show, the nearest settlement, the zone, enemies' attacks. Nothing is
 * sent over the network. Sounds load in the background, so a big music file never stalls the game.
 *
 * Tuning: Project Settings > DarkAge Audio. Which sound plays when: Content/DarkAge/Data/Audio.json.
 * To see what is playing: console variable da.Audio.Debug 1.
 */
UCLASS()
class DAAUDIO_API UDAAudioSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual void Deinitialize() override;

	/** The mood the music is in, whether or not a track is playing. */
	UFUNCTION(BlueprintPure, Category = "DA|Audio")
	EDAMusicMood GetMusicMood() const { return Director.GetMood(); }

	/** The surroundings as last gathered. */
	const FDASoundscapeInput& GetSurroundings() const { return Surroundings; }

private:
	/** One sound being loaded or played. Its component is Components[Slot]. */
	struct FVoice
	{
		FSoftObjectPath Path;
		TSharedPtr<FStreamableHandle> Handle;
		int32 Slot = INDEX_NONE;
		float Age = 0.f;
		float Remaining = 0.f;
		float FadeIn = 0.f;
		/** Fade at the sound's own end. 0 = let it ring out as recorded. */
		float FadeOut = 0.f;
		/** Seconds left of being faded away early; negative = not being faded. */
		float StopLeft = -1.f;
		float StopSeconds = 1.f;
		/** Start somewhere inside the sound, so it is not the same each time. */
		bool bRandomStart = false;
		float Volume = 1.f;

		bool IsLoading() const { return Slot == INDEX_NONE; }
		bool IsStopping() const { return StopLeft >= 0.f; }
	};

	/** One ambience rule's voices: usually one, two while a loop crosses into its next round. */
	struct FLayer
	{
		float Presence = 0.f;
		float Target = 0.f;
		int32 LastSound = INDEX_NONE;
		float RetryIn = 0.f;
		TArray<FVoice> Voices;
	};

	/** A town bell was struck somewhere in this world. */
	void HandleBellStruck(const ADATownBell& Bell);

	void GatherSurroundings(const FVector& Listener);
	void WatchFights(const FVector& Listener);
	void TickAmbience(const FDASoundLibrary& Library, float DeltaTime);
	void TickOneShots(const FDASoundLibrary& Library, const FVector& Listener, float DeltaTime);
	void TickMusic(const FDASoundLibrary& Library, float DeltaTime);
	void ShowDebug(const FDASoundLibrary& Library) const;

	FVoice MakeVoice(const FSoftObjectPath& Path) const;
	/** Moves a voice on: starts it once loaded, ages it, sets its loudness. False when it is over. */
	bool TickVoice(FVoice& Voice, float DeltaTime, float Loudness);
	void StopVoice(FVoice& Voice);
	void StopAll();

	/** Keeps the components alive; entries are reused. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UAudioComponent>> Components;

	UPROPERTY(Transient)
	TObjectPtr<USoundAttenuation> OneShotAttenuation;

	UPROPERTY(Transient)
	TObjectPtr<USoundAttenuation> BellAttenuation;
	FDelegateHandle BellHandle;

	/** Same order as the library's Ambience. */
	TArray<FLayer> Layers;

	/** Same order as the library's OneShots. */
	TArray<float> OneShotTimers;
	struct FPendingOneShot
	{
		TSharedPtr<FStreamableHandle> Handle;
		FVector Location = FVector::ZeroVector;
		bool bDirectional = false;
		float Volume = 1.f;
	};
	TArray<FPendingOneShot> PendingOneShots;

	/** The current track is the last one; the others are fading out. */
	TArray<FVoice> MusicVoices;
	TMap<EDAMusicMood, int32> LastTracks;

	FDAMusicDirector Director;
	FDAFightMemory Fights;
	FDASoundscapeInput Surroundings;
	FRandomStream Random;
	float SecondsSinceGather = 1.0e6f;
	float AmbienceDuck = 1.f;
};

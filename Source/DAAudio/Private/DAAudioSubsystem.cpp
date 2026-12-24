// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAAudioSubsystem.h"
#include "Boss/DABossCharacter.h"
#include "Components/AudioComponent.h"
#include "DAAudio.h"
#include "DAAudioSettings.h"
#include "DAAudioVolumes.h"
#include "DASkyWeatherDriver.h"
#include "DASoundLibrary.h"
#include "Dungeon/DADungeon.h"
#include "Enemies/DAEnemyCharacter.h"
#include "Enemies/DAEnemyDefinition.h"
#include "Engine/AssetManager.h"
#include "Engine/Engine.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Settlements/DASettlement.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "Towns/DATownBell.h"
#include "World/DAWorldEnvironment.h"
#include "Zones/DAZoneRiskSubsystem.h"

namespace DAAudioSubsystemPrivate
{
	TAutoConsoleVariable<int32> CVarAudioDebug(TEXT("da.Audio.Debug"), 0, TEXT("1 = show the ambience and music state on screen."), ECVF_Cheat);

	/** Seconds between looks at the world. Loudness itself changes smoothly every frame. */
	constexpr float GatherSeconds = 0.5f;
	/** A playing voice is never quieter than this, or the engine may drop it as inaudible and it could not fade back. */
	constexpr float QuietestVoice = 0.0005f;
	/** Below this a layer counts as silent. */
	constexpr float SilentPresence = 0.02f;
	/** Wait before trying again after a sound failed to load or play. */
	constexpr float RetrySeconds = 10.f;
}

bool UDAAudioSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	if (!World || !World->IsGameWorld() || World->GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}
	return Super::ShouldCreateSubsystem(Outer);
}

TStatId UDAAudioSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UDAAudioSubsystem, STATGROUP_Tickables);
}

void UDAAudioSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	Random.Initialize(static_cast<int32>(FPlatformTime::Cycles()));
	BellHandle = ADATownBell::OnStruckNative.AddUObject(this, &UDAAudioSubsystem::HandleBellStruck);
#if WITH_EDITOR
	// Edits to the music set and Audio.json are heard without restarting the editor.
	FDASoundLibrary::ResetCache();
#endif
}

void UDAAudioSubsystem::Deinitialize()
{
	ADATownBell::OnStruckNative.Remove(BellHandle);
	StopAll();
	Super::Deinitialize();
}

void UDAAudioSubsystem::HandleBellStruck(const ADATownBell& Bell)
{
	const float Volume = Bell.GetStrikeVolume() * FDAAudioVolumes::Get(EDAAudioCategory::Effects);
	USoundBase* Sound = Bell.GetWorld() == GetWorld() && Volume > 0.f ? Bell.PickStrikeSound() : nullptr;
	if (!Sound)
	{
		return;
	}
	if (!BellAttenuation)
	{
		BellAttenuation = NewObject<USoundAttenuation>(this);
	}
	FSoundAttenuationSettings& Attenuation = BellAttenuation->Attenuation;
	Attenuation.bAttenuate = true;
	Attenuation.bSpatialize = true;
	Attenuation.AttenuationShape = EAttenuationShape::Sphere;
	Attenuation.AttenuationShapeExtents = FVector(Bell.GetFullVolumeRadius());
	Attenuation.FalloffDistance = FMath::Max(1.f, Bell.GetHearingDistance() - Bell.GetFullVolumeRadius());
	UGameplayStatics::PlaySoundAtLocation(this, Sound, Bell.GetSoundLocation(), FRotator::ZeroRotator, Volume, Bell.GetStrikePitch(), 0.f, BellAttenuation);
}

void UDAAudioSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	const UWorld* World = GetWorld();
	const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	if (!PC || !PC->IsLocalController() || !GEngine || !GEngine->UseSound() || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	FVector Listener;
	FRotator ViewRotation;
	PC->GetPlayerViewPoint(Listener, ViewRotation);

	SecondsSinceGather += DeltaTime;
	if (SecondsSinceGather >= DAAudioSubsystemPrivate::GatherSeconds)
	{
		SecondsSinceGather = 0.f;
		GatherSurroundings(Listener);
		WatchFights(Listener);
	}

	const FDASoundLibrary& Library = FDASoundLibrary::Get();
	TickMusic(Library, DeltaTime);
	TickAmbience(Library, DeltaTime);
	TickOneShots(Library, Listener, DeltaTime);

	if (DAAudioSubsystemPrivate::CVarAudioDebug.GetValueOnGameThread() != 0)
	{
		ShowDebug(Library);
	}
}

void UDAAudioSubsystem::GatherSurroundings(const FVector& Listener)
{
	Surroundings = FDASoundscapeInput();
	const UDAWorldEnvironmentSubsystem* EnvironmentSubsystem = UDAWorldEnvironmentSubsystem::Get(this);
	if (ADAWorldEnvironment* Environment = EnvironmentSubsystem ? EnvironmentSubsystem->GetEnvironment() : nullptr)
	{
		const FDASkyState Sky = Environment->GetSkyState();
		Surroundings.Daylight = Sky.Daylight;
		Surroundings.Season = Sky.Season;

		// The weather on screen is the sky driver's; without one, the first there is (as the HUD does).
		const TArray<FName> WeatherNames = Environment->GetWeatherRegions();
		FName Shown = WeatherNames.Num() > 0 ? WeatherNames[0] : NAME_None;
		for (TActorIterator<ADASkyWeatherDriver> It(GetWorld()); It; ++It)
		{
			// Only a name already in the list: asking the server for a new one would start weather there.
			if (WeatherNames.Contains(It->WeatherRegion))
			{
				Shown = It->WeatherRegion;
			}
			break;
		}
		FDAWeatherReport Weather;
		if (!Shown.IsNone() && Environment->GetWeather(Shown, Weather))
		{
			Surroundings.Rain = Weather.Look.Rain;
			Surroundings.Snow = Weather.Look.Snow;
			Surroundings.Wind = Weather.Look.Wind;
			Surroundings.Fog = Weather.Look.FogDensity;
			Surroundings.Lightning = Weather.Look.Lightning;
		}
	}

	const float FadeDistance = GetDefault<UDAAudioSettings>()->TownFadeDistance;
	for (TActorIterator<ADASettlement> It(GetWorld()); It; ++It)
	{
		// Every settlement, not just the nearest centre: a big town reaches farther than a hamlet next to it.
		const float Distance = static_cast<float>(FVector::Dist2D(It->GetActorLocation(), Listener));
		Surroundings.Town = FMath::Max(Surroundings.Town, FDASoundscape::TownPresence(Distance, It->GetRadius(), FadeDistance));
	}

	for (TActorIterator<ADADungeon> It(GetWorld()); It && !Surroundings.bDungeon; ++It)
	{
		Surroundings.bDungeon = FDASoundscape::IsInDungeon(It->GetLayout(), It->GetActorTransform().InverseTransformPosition(Listener));
	}

	if (const UDAZoneRiskSubsystem* Zones = UDAZoneRiskSubsystem::Get(this))
	{
		Surroundings.bWilds = Zones->GetTierAt(Listener) == EDAZoneRiskTier::Full;
	}
}

void UDAAudioSubsystem::WatchFights(const FVector& Listener)
{
	const double Now = GetWorld()->GetTimeSeconds();
	const FDAMusicRules& Rules = GetDefault<UDAAudioSettings>()->Music;
	for (TActorIterator<ADAEnemyCharacter> It(GetWorld()); It; ++It)
	{
		const ADAEnemyCharacter* Enemy = *It;
		if (FVector::DistSquared(Enemy->GetActorLocation(), Listener) > FMath::Square(static_cast<double>(Rules.FightRadius)))
		{
			continue;
		}
		const UDAEnemyDefinition* Definition = Enemy->GetDefinition();
		FDAEnemySighting Sighting;
		Sighting.Id = Enemy->GetUniqueID();
		Sighting.TelegraphSerial = Enemy->GetTelegraph().Serial;
		Sighting.HealthFraction = Enemy->GetHealthFraction();
		Sighting.bEngaged = Rules.bAggroStartsFight && Enemy->IsEngaged();
		Sighting.bAnimal = Definition && Definition->IsAnimal();
		Sighting.bBoss = Enemy->IsA<ADABossCharacter>();
		Sighting.bDead = Enemy->IsDead();
		Fights.Observe(Sighting, Now);
	}
	Fights.Forget(Now - 30.0);
}

UDAAudioSubsystem::FVoice UDAAudioSubsystem::MakeVoice(const FSoftObjectPath& Path) const
{
	FVoice Voice;
	Voice.Path = Path;
	Voice.Handle = UAssetManager::GetStreamableManager().RequestAsyncLoad(Path);
	return Voice;
}

bool UDAAudioSubsystem::TickVoice(FVoice& Voice, float DeltaTime, float Loudness)
{
	using namespace DAAudioSubsystemPrivate;
	if (Voice.IsLoading())
	{
		if (Voice.IsStopping() || !Voice.Handle.IsValid() || Voice.Handle->WasCanceled())
		{
			return false;
		}
		if (!Voice.Handle->HasLoadCompleted())
		{
			return true;
		}
		USoundBase* Sound = Cast<USoundBase>(Voice.Handle->GetLoadedAsset());
		if (!Sound)
		{
			UE_LOG(LogDAAudio, Warning, TEXT("Audio: %s did not load as a sound."), *Voice.Path.ToString());
			return false;
		}
		// The recording's own length: GetDuration() says "forever" for a file marked as looping, and voices end by themselves.
		const float Duration = Sound->Duration > 0.f ? Sound->Duration : Sound->GetDuration();
		const float Start = Voice.bRandomStart ? Random.FRandRange(0.f, Duration * 0.7f) : 0.f;
		UAudioComponent* Component = UGameplayStatics::CreateSound2D(this, Sound, 1.f, 1.f, Start, nullptr, false, false);
		if (!Component)
		{
			return false;
		}
		Component->bIsUISound = true;
		Component->SetVolumeMultiplier(QuietestVoice);
		Component->Play(Start);
		Voice.Slot = Components.IndexOfByPredicate([](const TObjectPtr<UAudioComponent>& Entry) { return Entry == nullptr; });
		if (Voice.Slot == INDEX_NONE)
		{
			Voice.Slot = Components.AddDefaulted();
		}
		Components[Voice.Slot] = Component;
		Voice.Remaining = FMath::Max(0.f, Duration - Start);
	}

	UAudioComponent* Component = Components.IsValidIndex(Voice.Slot) ? Components[Voice.Slot].Get() : nullptr;
	Voice.Age += DeltaTime;
	Voice.Remaining -= DeltaTime;
	float Fade = FDASoundscape::Envelope(Voice.Age, Voice.Remaining, Voice.FadeIn, Voice.FadeOut);
	if (Voice.IsStopping())
	{
		// Never below zero: a negative StopLeft means not stopping.
		Voice.StopLeft = FMath::Max(0.f, Voice.StopLeft - DeltaTime);
		// The same curve as Envelope, so a new track fading in over the same time keeps the loudness even.
		Fade *= FMath::Sin(FMath::Clamp(Voice.StopLeft / FMath::Max(0.01f, Voice.StopSeconds), 0.f, 1.f) * UE_HALF_PI);
	}
	// A track that rings out gets a moment more than its length, as playback starts a little after Play.
	const float Grace = Voice.FadeOut > 0.f ? 0.f : 0.5f;
	const bool bOver = Voice.Remaining <= -Grace || (Voice.IsStopping() && Voice.StopLeft <= 0.f);
	// The first moments are given to the audio thread to get going before IsPlaying is believed.
	if (!Component || bOver || (Voice.Age > 1.f && !Component->IsPlaying()))
	{
		StopVoice(Voice);
		return false;
	}
	Component->SetVolumeMultiplier(FMath::Max(QuietestVoice, Voice.Volume * Loudness * Fade));
	return true;
}

void UDAAudioSubsystem::StopVoice(FVoice& Voice)
{
	if (Components.IsValidIndex(Voice.Slot))
	{
		if (UAudioComponent* Component = Components[Voice.Slot])
		{
			Component->Stop();
			Component->DestroyComponent();
		}
		Components[Voice.Slot] = nullptr;
	}
	Voice.Slot = INDEX_NONE;
	Voice.Handle.Reset();
}

void UDAAudioSubsystem::StopAll()
{
	for (FLayer& Layer : Layers)
	{
		for (FVoice& Voice : Layer.Voices)
		{
			StopVoice(Voice);
		}
	}
	for (FVoice& Voice : MusicVoices)
	{
		StopVoice(Voice);
	}
	Layers.Reset();
	MusicVoices.Reset();
	PendingOneShots.Reset();
}

void UDAAudioSubsystem::TickAmbience(const FDASoundLibrary& Library, float DeltaTime)
{
	using namespace DAAudioSubsystemPrivate;
	const UDAAudioSettings* Settings = GetDefault<UDAAudioSettings>();
	const float FadeSeconds = FMath::Max(0.1f, Settings->AmbienceFadeSeconds);
	const float DuckTarget = FDAMusicDirector::IsFight(Director.GetMood()) && MusicVoices.Num() > 0 ? Settings->AmbienceInFights : 1.f;
	AmbienceDuck = FMath::FInterpConstantTo(AmbienceDuck, DuckTarget, DeltaTime, 0.5f);
	const float Mix = Settings->bAmbienceEnabled ? Settings->AmbienceVolume * FDAAudioVolumes::Get(EDAAudioCategory::Ambience) * AmbienceDuck : 0.f;

	Layers.SetNum(Library.Ambience.Num());
	for (int32 Index = 0; Index < Layers.Num(); ++Index)
	{
		const FDASoundRule& Rule = Library.Ambience[Index];
		FLayer& Layer = Layers[Index];
		Layer.Target = Mix > 0.f ? FDASoundscape::Presence(Rule, Surroundings) : 0.f;
		Layer.Presence = FMath::FInterpConstantTo(Layer.Presence, Layer.Target, DeltaTime, 1.f / FadeSeconds);
		Layer.RetryIn = FMath::Max(0.f, Layer.RetryIn - DeltaTime);

		if (Layer.Presence < SilentPresence && Layer.Target < SilentPresence)
		{
			// Gone quiet: free the sounds rather than play them unheard.
			for (FVoice& Voice : Layer.Voices)
			{
				StopVoice(Voice);
			}
			Layer.Voices.Reset();
			continue;
		}

		for (int32 VoiceIndex = Layer.Voices.Num() - 1; VoiceIndex >= 0; --VoiceIndex)
		{
			FVoice& Voice = Layer.Voices[VoiceIndex];
			if (!TickVoice(Voice, DeltaTime, Rule.Volume * Mix * Layer.Presence))
			{
				if (Voice.Age < 1.f)
				{
					// It never got going (missing file, no sound device): do not hammer it.
					Layer.RetryIn = RetrySeconds;
				}
				Layer.Voices.RemoveAt(VoiceIndex);
			}
		}

		// Start the next round while the last one is fading out, so there is no seam and no silence.
		const bool bNeedsVoice = Layer.Voices.Num() == 0
			|| (Layer.Voices.Num() == 1 && !Layer.Voices[0].IsLoading() && Layer.Voices[0].Remaining <= Layer.Voices[0].FadeOut);
		if (bNeedsVoice && Layer.RetryIn <= 0.f && Layer.Target >= SilentPresence)
		{
			Layer.LastSound = FDASoundscape::PickOther(Rule.Sounds.Num(), Layer.LastSound, Random);
			FVoice Voice = MakeVoice(Rule.Sounds[Layer.LastSound]);
			Voice.FadeIn = FadeSeconds;
			Voice.FadeOut = FadeSeconds;
			Voice.bRandomStart = Layer.Voices.Num() == 0;
			Layer.Voices.Add(MoveTemp(Voice));
		}
	}
}

void UDAAudioSubsystem::TickOneShots(const FDASoundLibrary& Library, const FVector& Listener, float DeltaTime)
{
	const UDAAudioSettings* Settings = GetDefault<UDAAudioSettings>();
	const float Mix = Settings->bAmbienceEnabled ? Settings->AmbienceVolume * FDAAudioVolumes::Get(EDAAudioCategory::Ambience) * AmbienceDuck : 0.f;

	if (OneShotTimers.Num() != Library.OneShots.Num())
	{
		OneShotTimers.Reset();
		for (const FDASoundRule& Rule : Library.OneShots)
		{
			OneShotTimers.Add(Random.FRandRange(0.f, Rule.IntervalMax));
		}
	}
	for (int32 Index = 0; Index < OneShotTimers.Num(); ++Index)
	{
		OneShotTimers[Index] -= DeltaTime;
		if (OneShotTimers[Index] > 0.f)
		{
			continue;
		}
		const FDASoundRule& Rule = Library.OneShots[Index];
		OneShotTimers[Index] = Random.FRandRange(Rule.IntervalMin, Rule.IntervalMax);
		// Half-met conditions mean half as often, not half as loud: a distant owl is still an owl.
		if (Mix <= 0.f || Random.FRand() >= FDASoundscape::Presence(Rule, Surroundings))
		{
			continue;
		}
		const FSoftObjectPath& Path = Rule.Sounds[Random.RandRange(0, Rule.Sounds.Num() - 1)];
		FPendingOneShot Pending;
		Pending.Handle = UAssetManager::GetStreamableManager().RequestAsyncLoad(Path);
		Pending.bDirectional = Rule.DistanceMax > 0.f;
		Pending.Volume = Rule.Volume * Random.FRandRange(0.8f, 1.f);
		if (Pending.bDirectional)
		{
			const float Angle = Random.FRandRange(0.f, UE_TWO_PI);
			const float Distance = Random.FRandRange(Rule.DistanceMin, Rule.DistanceMax);
			Pending.Location = Listener + FVector(FMath::Cos(Angle) * Distance, FMath::Sin(Angle) * Distance, 300.f);
		}
		PendingOneShots.Add(MoveTemp(Pending));
	}

	for (int32 Index = PendingOneShots.Num() - 1; Index >= 0; --Index)
	{
		const FPendingOneShot& Pending = PendingOneShots[Index];
		if (Pending.Handle.IsValid() && !Pending.Handle->WasCanceled() && !Pending.Handle->HasLoadCompleted())
		{
			continue;
		}
		USoundBase* Sound = Pending.Handle.IsValid() ? Cast<USoundBase>(Pending.Handle->GetLoadedAsset()) : nullptr;
		if (Sound && Mix > 0.f)
		{
			const float Pitch = Random.FRandRange(0.95f, 1.05f);
			if (Pending.bDirectional)
			{
				if (!OneShotAttenuation)
				{
					OneShotAttenuation = NewObject<USoundAttenuation>(this);
				}
				FSoundAttenuationSettings& Attenuation = OneShotAttenuation->Attenuation;
				Attenuation.bAttenuate = true;
				Attenuation.bSpatialize = true;
				Attenuation.AttenuationShape = EAttenuationShape::Sphere;
				Attenuation.AttenuationShapeExtents = FVector(500.0);
				Attenuation.FalloffDistance = Settings->OneShotFalloff;
				UGameplayStatics::PlaySoundAtLocation(this, Sound, Pending.Location, FRotator::ZeroRotator, Pending.Volume * Mix, Pitch, 0.f, OneShotAttenuation);
			}
			else
			{
				UGameplayStatics::PlaySound2D(this, Sound, Pending.Volume * Mix, Pitch);
			}
		}
		PendingOneShots.RemoveAtSwap(Index);
	}
}

void UDAAudioSubsystem::TickMusic(const FDASoundLibrary& Library, float DeltaTime)
{
	const UDAAudioSettings* Settings = GetDefault<UDAAudioSettings>();
	const FDAMusicRules& Rules = Settings->Music;
	const float Mix = Settings->bMusicEnabled ? Settings->MusicVolume * FDAAudioVolumes::Get(EDAAudioCategory::Music) : 0.f;

	// The old track waits at its loudness until the new one has loaded, so a slow disk leaves no hole in the cross-fade.
	const bool bNextLoading = MusicVoices.Num() > 0 && MusicVoices.Last().IsLoading() && !MusicVoices.Last().IsStopping();
	for (int32 Index = MusicVoices.Num() - 1; Index >= 0; --Index)
	{
		FVoice& Voice = MusicVoices[Index];
		if (bNextLoading && Voice.IsStopping())
		{
			Voice.StopLeft = FMath::Min(Voice.StopSeconds, Voice.StopLeft + DeltaTime);
		}
		if (!TickVoice(Voice, DeltaTime, Mix))
		{
			MusicVoices.RemoveAt(Index);
		}
	}
	if (Mix <= 0.f)
	{
		// Music switched off or turned right down: do not stream files nobody hears.
		for (FVoice& Voice : MusicVoices)
		{
			StopVoice(Voice);
		}
		MusicVoices.Reset();
		return;
	}

	// A track counts as playing until it is fading out. A fight's loop hands over during its closing fade.
	const FVoice* Current = MusicVoices.Num() > 0 ? &MusicVoices.Last() : nullptr;
	const bool bPlaying = Current && !Current->IsStopping()
		&& (Current->IsLoading() || Current->FadeOut <= 0.f || Current->Remaining > Current->FadeOut);

	const double Now = GetWorld()->GetTimeSeconds();
	const EDAMusicMood Wanted = FDAMusicDirector::ChooseMood(
		Fights.IsBossFight(Now, Rules.FightLingerSeconds), Fights.IsFighting(Now, Rules.FightLingerSeconds),
		Surroundings.bDungeon, Surroundings.Town, Surroundings.Daylight, Surroundings.bWilds);
	const FDAMusicOrder Order = Director.Update(DeltaTime, Wanted, bPlaying, Rules, Random);

	if (Order.bStop)
	{
		const float Fade = FDAMusicDirector::IsFight(Director.GetMood()) ? Rules.FightFadeSeconds : Rules.FadeSeconds;
		for (FVoice& Voice : MusicVoices)
		{
			if (!Voice.IsStopping())
			{
				Voice.StopSeconds = Voice.StopLeft = Fade;
			}
		}
	}
	if (Order.bStart)
	{
		const FDAMusicList* List = Library.FindMusic(Order.Mood);
		if (!List)
		{
			return;
		}
		int32& Last = LastTracks.FindOrAdd(Order.Mood, INDEX_NONE);
		Last = FDASoundscape::PickOther(List->Tracks.Num(), Last, Random);
		const bool bFight = FDAMusicDirector::IsFight(Order.Mood);
		// After a silence a calm track starts as recorded; over another one it fades in.
		const float CalmFadeIn = MusicVoices.Num() > 0 ? Rules.FadeSeconds : 0.5f;
		FVoice Voice = MakeVoice(List->Tracks[Last]);
		Voice.Volume = List->Volume;
		Voice.FadeIn = bFight ? Rules.FightFadeSeconds : CalmFadeIn;
		Voice.FadeOut = bFight ? Rules.FightFadeSeconds : 0.f;
		MusicVoices.Add(MoveTemp(Voice));
	}
}

void UDAAudioSubsystem::ShowDebug(const FDASoundLibrary& Library) const
{
	if (!GEngine)
	{
		return;
	}
	FString Text = FString::Printf(TEXT("Audio: daylight %.2f, town %.2f, wilds %d, dungeon %d, rain %.2f, snow %.2f, wind %.2f, fog %.2f, lightning %.2f\n"),
		Surroundings.Daylight, Surroundings.Town, Surroundings.bWilds ? 1 : 0, Surroundings.bDungeon ? 1 : 0, Surroundings.Rain, Surroundings.Snow, Surroundings.Wind,
		Surroundings.Fog, Surroundings.Lightning);
	Text += FString::Printf(TEXT("Music mood %s, next track in %.0f s\n"),
		*StaticEnum<EDAMusicMood>()->GetNameStringByValue(static_cast<int64>(Director.GetMood())), Director.GetQuietLeft());
	for (const FVoice& Voice : MusicVoices)
	{
		Text += FString::Printf(TEXT("  %s%s, %.0f s left\n"), *Voice.Path.GetAssetName(),
			Voice.IsLoading() ? TEXT(" (loading)") : (Voice.IsStopping() ? TEXT(" (fading out)") : TEXT("")), Voice.Remaining);
	}
	for (int32 Index = 0; Index < Layers.Num() && Index < Library.Ambience.Num(); ++Index)
	{
		if (Layers[Index].Voices.Num() > 0)
		{
			Text += FString::Printf(TEXT("  %s %.2f (%d)\n"), *Library.Ambience[Index].Id.ToString(), Layers[Index].Presence, Layers[Index].Voices.Num());
		}
	}
	GEngine->AddOnScreenDebugMessage(static_cast<uint64>(GetUniqueID()), 0.f, FColor::Cyan, Text);
}

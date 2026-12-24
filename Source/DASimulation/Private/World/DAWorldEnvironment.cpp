// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "World/DAWorldEnvironment.h"
#include "Performance/DAServerStats.h"
#include "DANpcSimulationSubsystem.h"
#include "DASimulation.h"
#include "DASimulationSettings.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"
#include "Persistence/DAPersistenceSubsystem.h"
#include "World/DAWorldEnvironmentSettings.h"

DECLARE_CYCLE_STAT(TEXT("World time and weather: tick"), STAT_DAWorldEnvironmentTick, STATGROUP_DAServer);

ADAWorldEnvironment::ADAWorldEnvironment()
{
	bReplicates = true;
	bAlwaysRelevant = true;
	SetNetUpdateFrequency(2.f);
	SetMinNetUpdateFrequency(1.f);
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
}

void ADAWorldEnvironment::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADAWorldEnvironment, TimeSync);
	DOREPLIFETIME(ADAWorldEnvironment, Regions);
}

void ADAWorldEnvironment::BeginPlay()
{
	Super::BeginPlay();

	if (UDAWorldEnvironmentSubsystem* Subsystem = UDAWorldEnvironmentSubsystem::Get(this))
	{
		Subsystem->RegisterEnvironment(this);
	}

	if (HasAuthority())
	{
		const UDAWorldEnvironmentSettings* Settings = GetDefault<UDAWorldEnvironmentSettings>();
		ReadServerTime(0.f, ServerWorldSeconds, ServerTimeRatio);
		LastRawSeconds = ServerWorldSeconds;
		ServerSkyDayFraction = FDAWorldTime::Compute(Settings->Time, ServerWorldSeconds).WorldHour / 24.0;
		SyncNpcClock();
		PublishTimeSync();
		for (const FDARegionClimate& Entry : Settings->RegionClimates)
		{
			RegisterRegion(Entry.Region);
		}
		RegisterWithPersistence();
	}
}

void ADAWorldEnvironment::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UDAWorldEnvironmentSubsystem* Subsystem = UDAWorldEnvironmentSubsystem::Get(this))
	{
		Subsystem->UnregisterEnvironment(this);
	}
	Super::EndPlay(EndPlayReason);
}

void ADAWorldEnvironment::ReadServerTime(float DeltaSeconds, double& OutWorldSeconds, float& OutRatio)
{
	const UDANpcSimulationSubsystem* Simulation = UDANpcSimulationSubsystem::Get(this);
	if (Simulation && Simulation->IsSimulationRunning())
	{
		// Whole steps plus the partial step waiting, so the sky moves smoothly instead of once per sim step.
		OutWorldSeconds = Simulation->GetSimTimeSeconds() + Simulation->GetClock().GetPendingSimSeconds();
		OutRatio = static_cast<float>(Simulation->GetClock().GetTimeRatio());
		return;
	}

	// No running simulation (turned off, or a map without one): keep time at the project's ratio.
	OutRatio = FallbackRatioOverride >= 0.f ? FallbackRatioOverride : FMath::Max(0.f, GetDefault<UDASimulationSettings>()->TimeRatio);
	FallbackSeconds += static_cast<double>(FMath::Max(0.f, DeltaSeconds)) * OutRatio;
	OutWorldSeconds = FallbackSeconds;
}

void ADAWorldEnvironment::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!HasAuthority())
	{
		return;
	}
	DA_SERVER_SCOPE(STAT_DAWorldEnvironmentTick, WorldEnvironmentTick);

	const UDAWorldEnvironmentSettings* Settings = GetDefault<UDAWorldEnvironmentSettings>();

	double Now = 0.0;
	float TimeRatioNow = 0.f;
	ReadServerTime(DeltaSeconds, Now, TimeRatioNow);
	// TEMPORARY (see Docs/TDD/11): if the simulation's own clock was restored from a save (feature/npc-market-trading),
	// raw sim time jumps forward. Re-anchor the offset so world time stays continuous and is not counted twice.
	const double RawJump = Now - LastRawSeconds;
	if (RawJump > 3600.0 + 2.0 * static_cast<double>(DeltaSeconds) * TimeRatioNow)
	{
		WorldOffsetSeconds = ServerWorldSeconds - Now;
		UE_LOG(LogDASimulation, Log, TEXT("World environment: simulation clock jumped %.0f s (restored); offset re-anchored."), RawJump);
	}
	LastRawSeconds = Now;

	// Never run backwards: a hitch that drops sim time must not rewind the sky.
	ServerWorldSeconds = FMath::Max(ServerWorldSeconds, Now + WorldOffsetSeconds);
	SyncNpcClock();

	// The sun and moon turn on real time, not world time, so the sky's pace does not depend on the 4:1 ratio.
	const float SkyDayRealSeconds = GetConfiguredSkyDayRealSeconds();
	if (SkyDayRealSeconds > 0.f)
	{
		ServerSkyDayFraction += static_cast<double>(DeltaSeconds) / SkyDayRealSeconds;
		ServerSkyDayFraction -= FMath::FloorToDouble(ServerSkyDayFraction);
	}
	else
	{
		ServerSkyDayFraction = FDAWorldTime::Compute(Settings->Time, ServerWorldSeconds).WorldHour / 24.0;
	}

	const bool bRatioChanged = !FMath::IsNearlyEqual(TimeRatioNow, ServerTimeRatio);
	ServerTimeRatio = TimeRatioNow;

	SecondsSinceSync += DeltaSeconds;
	if (bRatioChanged || SecondsSinceSync >= Settings->TimeSyncIntervalSeconds)
	{
		PublishTimeSync();
	}

	bool bRegionsChanged = false;
	for (TPair<FName, FDAWeatherTimeline>& Pair : Timelines)
	{
		FDARegionWeather* Entry = Regions.FindByPredicate([&Pair](const FDARegionWeather& Candidate) { return Candidate.Region == Pair.Key; });
		if (!Entry)
		{
			continue;
		}
		const EDAWeatherState Before = Entry->Current.State;
		if (Pair.Value.AdvanceTo(Settings->Weather, Settings->FindClimate(Pair.Key), Settings->Time, Pair.Key, ServerWorldSeconds) > 0)
		{
			Entry->Current = Pair.Value.GetCurrent();
			Entry->Next = Pair.Value.GetNext();
			bRegionsChanged = true;
			if (Entry->Current.State != Before)
			{
				OnWeatherChanged.Broadcast(Pair.Key, Before, Entry->Current.State);
			}
		}
	}
	if (bRegionsChanged)
	{
		ForceNetUpdate();
	}
}

double ADAWorldEnvironment::GetWorldSeconds() const
{
	if (HasAuthority())
	{
		return ServerWorldSeconds;
	}
	const UWorld* World = GetWorld();
	const double RealNow = World ? World->GetTimeSeconds() : ClientBaseRealSeconds;
	return ClientBaseSeconds + FMath::Max(0.0, RealNow - ClientBaseRealSeconds) * static_cast<double>(TimeSync.TimeRatio);
}

float ADAWorldEnvironment::GetTimeRatio() const
{
	return HasAuthority() ? ServerTimeRatio : TimeSync.TimeRatio;
}

float ADAWorldEnvironment::GetConfiguredSkyDayRealSeconds()
{
	return FMath::Max(0.f, GetDefault<UDAWorldEnvironmentSettings>()->SkyDayRealSeconds);
}

double ADAWorldEnvironment::GetSkyDayFraction() const
{
	if (HasAuthority())
	{
		return ServerSkyDayFraction;
	}
	if (TimeSync.SkyDayRealSeconds <= 0.f)
	{
		return FDAWorldTime::Compute(GetDefault<UDAWorldEnvironmentSettings>()->Time, GetWorldSeconds()).WorldHour / 24.0;
	}
	const UWorld* World = GetWorld();
	const double RealNow = World ? World->GetTimeSeconds() : ClientBaseRealSeconds;
	const double Fraction = ClientBaseSkyFraction + FMath::Max(0.0, RealNow - ClientBaseRealSeconds) / TimeSync.SkyDayRealSeconds;
	return Fraction - FMath::FloorToDouble(Fraction);
}

FDASkyState ADAWorldEnvironment::GetSkyState() const
{
	const FDAWorldTimeRules& Rules = GetDefault<UDAWorldEnvironmentSettings>()->Time;
	return FDAWorldTime::ComputeWithSkyClock(Rules, GetWorldSeconds(), GetSkyDayFraction());
}

void ADAWorldEnvironment::PublishTimeSync()
{
	SecondsSinceSync = 0.f;
	TimeSync.WorldSeconds = ServerWorldSeconds;
	TimeSync.TimeRatio = ServerTimeRatio;
	TimeSync.SkyDayFraction = ServerSkyDayFraction;
	TimeSync.SkyDayRealSeconds = GetConfiguredSkyDayRealSeconds();
}

void ADAWorldEnvironment::RegisterWithPersistence()
{
	UDAPersistenceSubsystem* Persistence = UDAPersistenceSubsystem::GetServer(this);
	if (!Persistence)
	{
		return;
	}
	// Registered even if saving is off, so a server that turns saving on later finds nothing missing.
	TWeakObjectPtr<ADAWorldEnvironment> WeakThis(this);
	Persistence->RegisterWorldSection(DAWorldClockPersistence::SectionId, DAWorldClockPersistence::SectionVersion,
		[WeakThis](TArray<uint8>& OutData)
		{
			const ADAWorldEnvironment* Self = WeakThis.Get();
			if (!Self)
			{
				return false;
			}
			FDAWorldClockSave Clock;
			Clock.WorldSeconds = Self->ServerWorldSeconds;
			Clock.SkyDayFraction = Self->ServerSkyDayFraction;
			DAWorldClockPersistence::Write(Clock, OutData);
			return true;
		},
		[WeakThis](uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError)
		{
			ADAWorldEnvironment* Self = WeakThis.Get();
			FDAWorldClockSave Clock;
			if (!Self || !DAWorldClockPersistence::Read(SavedVersion, Data, Clock, OutError))
			{
				return false;
			}
			Self->RestoreClock(Clock);
			return true;
		});
}

void ADAWorldEnvironment::SyncNpcClock()
{
	if (!HasAuthority())
	{
		return;
	}
	// World seconds = simulation seconds + WorldOffsetSeconds (admin skips and restored saves move only the offset).
	UDANpcSimulationSubsystem* Simulation = UDANpcSimulationSubsystem::Get(this);
	if (Simulation && !FMath::IsNearlyEqual(WorldOffsetSeconds, Simulation->GetWorldClockOffset(), 0.5))
	{
		Simulation->SetWorldClockOffset(WorldOffsetSeconds);
	}
}

void ADAWorldEnvironment::RestoreClock(const FDAWorldClockSave& Saved)
{
	if (!HasAuthority())
	{
		return;
	}
	double RawNow = 0.0;
	float TimeRatioNow = 0.f;
	ReadServerTime(0.f, RawNow, TimeRatioNow);

	// TEMPORARY: the simulation restarts at 0 until NPC persistence (feature/npc-market-trading) lands; the offset
	// carries the world on from the save.
	WorldOffsetSeconds = Saved.WorldSeconds - RawNow;
	LastRawSeconds = RawNow;
	ServerWorldSeconds = Saved.WorldSeconds;
	ServerSkyDayFraction = GetConfiguredSkyDayRealSeconds() > 0.f
		? Saved.SkyDayFraction
		: FDAWorldTime::Compute(GetDefault<UDAWorldEnvironmentSettings>()->Time, ServerWorldSeconds).WorldHour / 24.0;
	SyncNpcClock();
	RestartWeather();
	PublishTimeSync();
	ForceNetUpdate();
	UE_LOG(LogDASimulation, Log, TEXT("World environment: clock restored to world second %.0f."), Saved.WorldSeconds);
}

void ADAWorldEnvironment::RestartWeather()
{
	TArray<FName> Known;
	Timelines.GetKeys(Known);
	Timelines.Reset();
	Regions.Reset();
	for (const FName Region : Known)
	{
		StartRegion(Region);
	}
}

const FDARegionWeather* ADAWorldEnvironment::FindRegion(FName Region) const
{
	return Regions.FindByPredicate([Region](const FDARegionWeather& Candidate) { return Candidate.Region == Region; });
}

bool ADAWorldEnvironment::GetWeather(FName Region, FDAWeatherReport& Report)
{
	Report = FDAWeatherReport();
	if (Region.IsNone())
	{
		return false;
	}
	if (HasAuthority())
	{
		StartRegion(Region);
	}
	const FDARegionWeather* Found = FindRegion(Region);
	if (!Found)
	{
		return false;
	}

	const UDAWorldEnvironmentSettings* Settings = GetDefault<UDAWorldEnvironmentSettings>();
	Report = FDAWeatherTimeline::Evaluate(Found->Current, Found->Next, GetWorldSeconds(), Settings->Weather.TransitionSeconds(), &Settings->LookOverrides);
	return true;
}

void ADAWorldEnvironment::RegisterRegion(FName Region)
{
	if (HasAuthority())
	{
		StartRegion(Region);
	}
}

void ADAWorldEnvironment::StartRegion(FName Region)
{
	if (Region.IsNone() || Timelines.Contains(Region))
	{
		return;
	}
	if (Timelines.Num() >= MaxRegions)
	{
		UE_LOG(LogDASimulation, Warning, TEXT("World environment: region limit (%d) reached, '%s' has no weather."), MaxRegions, *Region.ToString());
		return;
	}

	const UDAWorldEnvironmentSettings* Settings = GetDefault<UDAWorldEnvironmentSettings>();
	FDAWeatherTimeline& Timeline = Timelines.Add(Region);
	Timeline.Reset(Settings->Weather, Settings->FindClimate(Region), Settings->Time, Region);
	Timeline.AdvanceTo(Settings->Weather, Settings->FindClimate(Region), Settings->Time, Region, ServerWorldSeconds);

	FDARegionWeather& Entry = Regions.AddDefaulted_GetRef();
	Entry.Region = Region;
	Entry.Current = Timeline.GetCurrent();
	Entry.Next = Timeline.GetNext();
	ForceNetUpdate();
}

void ADAWorldEnvironment::OnRep_TimeSync()
{
	const UWorld* World = GetWorld();
	ClientBaseSeconds = TimeSync.WorldSeconds;
	ClientBaseSkyFraction = TimeSync.SkyDayFraction;
	ClientBaseRealSeconds = World ? World->GetTimeSeconds() : 0.0;
}

void ADAWorldEnvironment::OnRep_Regions()
{
	for (const FDARegionWeather& Entry : Regions)
	{
		const EDAWeatherState* Previous = LastSeenStates.Find(Entry.Region);
		if (Previous && *Previous != Entry.Current.State)
		{
			OnWeatherChanged.Broadcast(Entry.Region, *Previous, Entry.Current.State);
		}
		LastSeenStates.Add(Entry.Region, Entry.Current.State);
	}
}

// ---- Admin control ----

bool ADAWorldEnvironment::AdminSetSkyHour(double SkyHour)
{
	if (!HasAuthority() || !FMath::IsFinite(SkyHour))
	{
		return false;
	}
	SkyHour = FMath::Fmod(SkyHour, 24.0);
	if (SkyHour < 0.0)
	{
		SkyHour += 24.0;
	}

	if (GetConfiguredSkyDayRealSeconds() > 0.f)
	{
		ServerSkyDayFraction = SkyHour / 24.0;
	}
	else
	{
		const double NowHour = FDAWorldTime::Compute(GetDefault<UDAWorldEnvironmentSettings>()->Time, ServerWorldSeconds).WorldHour;
		double HoursAhead = FMath::Fmod(SkyHour - NowHour + 24.0, 24.0);
		if (HoursAhead < 0.0)
		{
			HoursAhead += 24.0;
		}
		AdminAdvanceWorldTime(HoursAhead * 3600.0);
		ServerSkyDayFraction = SkyHour / 24.0;
	}
	PublishTimeSync();
	ForceNetUpdate();
	UE_LOG(LogDASimulation, Log, TEXT("World environment: sky set to hour %.2f by admin."), SkyHour);
	return true;
}

bool ADAWorldEnvironment::AdminAdvanceWorldTime(double WorldSeconds)
{
	if (!HasAuthority() || !FMath::IsFinite(WorldSeconds) || WorldSeconds <= 0.0)
	{
		return false;
	}
	// Same offset the restore path uses, so the simulation's raw clock is untouched and the sky never runs backwards.
	WorldOffsetSeconds += WorldSeconds;
	ServerWorldSeconds += WorldSeconds;
	SyncNpcClock();
	if (GetConfiguredSkyDayRealSeconds() <= 0.f)
	{
		ServerSkyDayFraction = FDAWorldTime::Compute(GetDefault<UDAWorldEnvironmentSettings>()->Time, ServerWorldSeconds).WorldHour / 24.0;
	}
	PublishTimeSync();
	ForceNetUpdate(); // weather catches up in the next Tick
	UE_LOG(LogDASimulation, Log, TEXT("World environment: skipped %.0f world seconds by admin."), WorldSeconds);
	return true;
}

bool ADAWorldEnvironment::AdminSetTimeRatio(float NewRatio)
{
	if (!HasAuthority() || !FMath::IsFinite(NewRatio) || NewRatio < 0.f)
	{
		return false;
	}
	if (UDANpcSimulationSubsystem* Simulation = UDANpcSimulationSubsystem::Get(this); Simulation && Simulation->IsSimulationRunning())
	{
		Simulation->SetTimeRatio(NewRatio);
	}
	FallbackRatioOverride = NewRatio; // also covers the simulation stopping later
	// Tick sees the new ratio and publishes it to clients at once.
	return true;
}

bool ADAWorldEnvironment::AdminForceWeather(FName Region, EDAWeatherState State, float Intensity, double DurationWorldSeconds)
{
	if (!HasAuthority() || !FMath::IsFinite(DurationWorldSeconds) || DurationWorldSeconds <= 0.0)
	{
		return false;
	}

	TArray<FName> Targets;
	if (Region.IsNone())
	{
		Timelines.GetKeys(Targets);
	}
	else
	{
		StartRegion(Region);
		Targets.Add(Region);
	}

	const UDAWorldEnvironmentSettings* Settings = GetDefault<UDAWorldEnvironmentSettings>();
	bool bAny = false;
	for (const FName Target : Targets)
	{
		FDAWeatherTimeline* Timeline = Timelines.Find(Target);
		FDARegionWeather* Entry = Regions.FindByPredicate([Target](const FDARegionWeather& Candidate) { return Candidate.Region == Target; });
		if (!Timeline || !Entry)
		{
			continue;
		}
		const EDAWeatherState Before = Entry->Current.State;
		Timeline->ForceCurrent(Settings->Weather, Settings->FindClimate(Target), Settings->Time, Target, State, Intensity,
			ServerWorldSeconds, DurationWorldSeconds);
		Entry->Current = Timeline->GetCurrent();
		Entry->Next = Timeline->GetNext();
		if (Before != State)
		{
			OnWeatherChanged.Broadcast(Target, Before, State);
		}
		bAny = true;
	}
	if (bAny)
	{
		ForceNetUpdate();
	}
	return bAny;
}

TArray<FName> ADAWorldEnvironment::GetWeatherRegions() const
{
	TArray<FName> Out;
	Out.Reserve(Regions.Num());
	for (const FDARegionWeather& Entry : Regions)
	{
		Out.Add(Entry.Region);
	}
	return Out;
}

// ---- UDAWorldEnvironmentSubsystem ----

UDAWorldEnvironmentSubsystem* UDAWorldEnvironmentSubsystem::Get(const UObject* WorldContextObject)
{
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	return World ? World->GetSubsystem<UDAWorldEnvironmentSubsystem>() : nullptr;
}

bool UDAWorldEnvironmentSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	if (!Super::ShouldCreateSubsystem(Outer))
	{
		return false;
	}
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld();
}

void UDAWorldEnvironmentSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	if (InWorld.GetNetMode() == NM_Client || !GetDefault<UDAWorldEnvironmentSettings>()->bEnabled)
	{
		return;
	}

	// A level may have placed one already; use it. Actor begin-play order against this call is not guaranteed.
	for (TActorIterator<ADAWorldEnvironment> It(&InWorld); It; ++It)
	{
		RegisterEnvironment(*It);
		return;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Environment = InWorld.SpawnActor<ADAWorldEnvironment>(ADAWorldEnvironment::StaticClass(), FTransform::Identity, Params);
	if (!Environment.IsValid())
	{
		UE_LOG(LogDASimulation, Error, TEXT("World environment: could not spawn ADAWorldEnvironment."));
	}
}

void UDAWorldEnvironmentSubsystem::RegisterEnvironment(ADAWorldEnvironment* InEnvironment)
{
	if (Environment.IsValid() && Environment.Get() != InEnvironment)
	{
		UE_LOG(LogDASimulation, Warning, TEXT("World environment: a second ADAWorldEnvironment (%s) was ignored; keeping %s."),
			*GetNameSafe(InEnvironment), *GetNameSafe(Environment.Get()));
		return;
	}
	Environment = InEnvironment;
}

void UDAWorldEnvironmentSubsystem::UnregisterEnvironment(ADAWorldEnvironment* InEnvironment)
{
	if (Environment.Get() == InEnvironment)
	{
		Environment.Reset();
	}
}

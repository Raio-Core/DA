// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Season/DASeasonSubsystem.h"
#include "DAGameplay.h"
#include "DAPlayerState.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Infamy/DAInfamySubsystem.h"
#include "Infamy/DAInfamyTypes.h"
#include "Misc/DateTime.h"
#include "Season/DASeasonState.h"
#include "TimerManager.h"
#include "Zones/DAZoneRiskSubsystem.h"

UDASeasonSubsystem* UDASeasonSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDASeasonSubsystem>() : nullptr;
}

bool UDASeasonSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

bool UDASeasonSubsystem::IsServerWorld() const
{
	const UWorld* World = GetWorld();
	return World && World->GetNetMode() != NM_Client;
}

void UDASeasonSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	// Infamy loads its own SeasonRule config in Initialize; we read it at begin play, so make sure it exists first.
	Collection.InitializeDependency<UDAInfamySubsystem>();
	Collection.InitializeDependency<UDAZoneRiskSubsystem>();
	Super::Initialize(Collection);

	// Net mode is not always settled this early, so load on every world; only the server ever reads it.
	// A small asset that references a handful of rules; load now so a season change never waits on disk.
	LoadedCalendar = Calendar.IsNull() ? nullptr : Calendar.LoadSynchronous();
	if (!Calendar.IsNull() && !LoadedCalendar)
	{
		UE_LOG(LogDAGameplay, Warning, TEXT("Season: Calendar %s did not load; no seasons"), *Calendar.ToString());
	}
	if (LoadedCalendar)
	{
		TArray<FDASeasonWindow> Windows;
		LoadedCalendar->BuildWindows(Windows);
		TArray<FString> Errors;
		if (!FDASeasonSchedule::Validate(Windows, Errors))
		{
			for (const FString& Error : Errors)
			{
				UE_LOG(LogDAGameplay, Error, TEXT("Season: calendar problem: %s"), *Error);
			}
		}
	}
	InfamyRuleCopy = NewObject<UDAPvPSeasonRule>(this, TEXT("DASeasonActiveRule"), RF_Transient);
	ForcedKey = StartupForcedSeason.IsEmpty() ? NAME_None : FName(*StartupForcedSeason);
}

void UDASeasonSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (!IsServerWorld())
	{
		return;
	}

	if (const UDAInfamySubsystem* Infamy = UDAInfamySubsystem::Get(this))
	{
		InfamyConfigModifiers = Infamy->GetSeasonModifiers();
	}

	if (UDAZoneRiskSubsystem* Zones = UDAZoneRiskSubsystem::Get(this))
	{
		TWeakObjectPtr<UDASeasonSubsystem> WeakThis(this);
		Zones->SetDeathDropRulesModifier([WeakThis](EDAZoneRiskTier Tier, FDADeathDropRules& Rules)
		{
			if (const UDASeasonSubsystem* Self = WeakThis.Get())
			{
				Self->Active.Rule.Loot.Apply(Tier, Rules);
			}
		});
	}

	if (!ForcedKey.IsNone())
	{
		UE_LOG(LogDAGameplay, Warning, TEXT("Season: StartupForcedSeason '%s' is set; when it names a calendar season or a preset it wins over the clock until DA.Season.Clear"), *ForcedKey.ToString());
	}

	SpawnStateIfNeeded(InWorld);
	Refresh(/*bApplyAlways*/ true);
	InWorld.GetTimerManager().SetTimer(CheckHandle, FTimerDelegate::CreateUObject(this, &UDASeasonSubsystem::Refresh, false),
		FMath::Max(1.f, CheckIntervalSeconds), true);
}

void UDASeasonSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(CheckHandle);
		if (UDAZoneRiskSubsystem* Zones = World->GetSubsystem<UDAZoneRiskSubsystem>())
		{
			Zones->SetDeathDropRulesModifier(nullptr);
		}
	}
	OnSeasonChangedNative.Clear();
	OnSeasonChanged.Clear();
	State.Reset();
	Super::Deinitialize();
}

void UDASeasonSubsystem::SpawnStateIfNeeded(UWorld& InWorld)
{
	if (State.IsValid())
	{
		return;
	}
	for (TActorIterator<ADASeasonState> It(&InWorld); It; ++It)
	{
		State = *It;
		return;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	State = InWorld.SpawnActor<ADASeasonState>(ADASeasonState::StaticClass(), FTransform::Identity, Params);
	if (!State.IsValid())
	{
		UE_LOG(LogDAGameplay, Error, TEXT("Season: could not spawn ADASeasonState; clients will not see the season"));
	}
}

void UDASeasonSubsystem::RegisterState(ADASeasonState* InState)
{
	if (!InState)
	{
		return;
	}
	if (State.IsValid() && State.Get() != InState)
	{
		UE_LOG(LogDAGameplay, Warning, TEXT("Season: a second ADASeasonState (%s) was ignored"), *GetNameSafe(InState));
		return;
	}
	State = InState;
	if (IsServerWorld())
	{
		if (bHasActive)
		{
			InState->SetSnapshot(Active);
		}
	}
	else if (InState->GetSnapshot().ServerUnixAtBuild != 0)
	{
		// The first replication can arrive before BeginPlay, when OnRep found no subsystem link yet.
		HandleReplicatedSnapshot(InState->GetSnapshot());
	}
}

void UDASeasonSubsystem::UnregisterState(ADASeasonState* InState)
{
	if (State.Get() == InState)
	{
		State.Reset();
	}
}

// ---- Reads ----

FDASeasonSnapshot UDASeasonSubsystem::GetActiveSeason() const
{
	return Active;
}

bool UDASeasonSubsystem::HasSeasonInfo() const
{
	return bHasActive;
}

int64 UDASeasonSubsystem::GetServerUnixNow() const
{
	return FDateTime::UtcNow().ToUnixTimestamp() + DevClockOffsetSeconds;
}

float UDASeasonSubsystem::GetPvPDamageMultiplier(AActor* Source, AActor* Target)
{
	if (!Source || !Target || Source == Target)
	{
		return 1.f;
	}
	const UWorld* World = Target->GetWorld();
	if (!World || World->GetNetMode() == NM_Client)
	{
		return 1.f;
	}
	const UDASeasonSubsystem* Seasons = World->GetSubsystem<UDASeasonSubsystem>();
	if (!Seasons || Seasons->Active.Rule.Damage.IsNeutral())
	{
		return 1.f;
	}
	const ADAPlayerState* SourcePlayer = UDAZoneRiskSubsystem::ResolvePlayerState(Source);
	const ADAPlayerState* TargetPlayer = UDAZoneRiskSubsystem::ResolvePlayerState(Target);
	if (!SourcePlayer || !TargetPlayer || SourcePlayer == TargetPlayer)
	{
		return 1.f;
	}
	const UDAZoneRiskSubsystem* Zones = World->GetSubsystem<UDAZoneRiskSubsystem>();
	const EDAZoneRiskTier Tier = Zones ? Zones->GetTierAt(Target->GetActorLocation()) : EDAZoneRiskTier::Safe;
	return Seasons->Active.Rule.Damage.GetPvPMultiplier(Tier);
}

// ---- Resolution ----

FDASeasonSnapshot UDASeasonSubsystem::BuildSnapshot() const
{
	FDASeasonSnapshot Snapshot;
	const int64 Now = GetServerUnixNow();
	Snapshot.ServerUnixAtBuild = Now;

	TArray<FDASeasonWindow> Windows;
	if (LoadedCalendar)
	{
		LoadedCalendar->BuildWindows(Windows);
	}
	const FDASeasonResolution Resolution = FDASeasonSchedule::Resolve(Windows, Now, ForcedKey);

	EDASeasonRulePreset ForcedPreset = EDASeasonRulePreset::Neutral;
	const bool bForcedPreset = !Resolution.bForced && !ForcedKey.IsNone() && FDASeasonPresets::FindByName(ForcedKey.ToString(), ForcedPreset);

	if (Resolution.ActiveIndex != INDEX_NONE)
	{
		const UDASeasonDefinition* Season = LoadedCalendar->Seasons[Resolution.ActiveIndex];
		Snapshot.SeasonId = Season->SeasonId;
		Snapshot.SeasonName = Season->DisplayName;
		Snapshot.SeasonDescription = Season->Description;
		Snapshot.StartUnix = Windows[Resolution.ActiveIndex].StartUnix;
		Snapshot.EndUnix = Windows[Resolution.ActiveIndex].EndUnix;
		Snapshot.bForced = Resolution.bForced;
		Snapshot.Rule = FDASeasonRuleSet::FromAsset(Season->Rule);
	}
	else if (bForcedPreset)
	{
		Snapshot.Rule = FDASeasonPresets::Make(ForcedPreset);
		Snapshot.SeasonId = Snapshot.Rule.Infamy.SeasonId;
		Snapshot.SeasonName = Snapshot.Rule.Infamy.DisplayName;
		Snapshot.bForced = true;
	}
	else if (LoadedCalendar)
	{
		Snapshot.bOffSeason = true;
		Snapshot.Rule = FDASeasonRuleSet::FromAsset(LoadedCalendar->OffSeasonRule);
	}
	else
	{
		// No calendar and nothing forced: infamy keeps its own config rule, loot and damage stay neutral.
		Snapshot.Rule.Infamy = InfamyConfigModifiers;
	}

	FString RuleError;
	if (!Snapshot.Rule.Validate(RuleError))
	{
		// Bad numbers are sanitised where they are used, but say so loudly: someone typed something wrong.
		UE_LOG(LogDAGameplay, Error, TEXT("Season: rule '%s' has bad numbers: %s"), *Snapshot.Rule.Infamy.SeasonId.ToString(), *RuleError);
	}

	if (Resolution.NextIndex != INDEX_NONE)
	{
		const UDASeasonDefinition* Next = LoadedCalendar->Seasons[Resolution.NextIndex];
		Snapshot.NextSeasonId = Next->SeasonId;
		Snapshot.NextSeasonName = Next->DisplayName;
		Snapshot.NextStartUnix = Windows[Resolution.NextIndex].StartUnix;
	}
	return Snapshot;
}

void UDASeasonSubsystem::Refresh(bool bApplyAlways)
{
	if (!IsServerWorld())
	{
		return;
	}
	const FDASeasonSnapshot Snapshot = BuildSnapshot();
	if (bApplyAlways || !bHasActive || !Snapshot.IsSameAs(Active))
	{
		Apply(Snapshot);
	}
}

void UDASeasonSubsystem::Apply(const FDASeasonSnapshot& Snapshot)
{
	Active = Snapshot;
	bHasActive = true;

	if (UDAInfamySubsystem* Infamy = UDAInfamySubsystem::Get(this))
	{
		if (InfamyRuleCopy)
		{
			InfamyRuleCopy->Modifiers = Active.Rule.Infamy;
			InfamyRuleCopy->Loot = Active.Rule.Loot;
			InfamyRuleCopy->Damage = Active.Rule.Damage;
		}
		Infamy->SetSeasonRule(InfamyRuleCopy);
	}
	if (ADASeasonState* StateActor = State.Get())
	{
		StateActor->SetSnapshot(Active);
	}

	UE_LOG(LogDAGameplay, Log, TEXT("Season: '%s' (%s%s), rule '%s'; next '%s' at %lld"),
		*Active.SeasonId.ToString(), Active.bForced ? TEXT("forced") : TEXT("calendar"), Active.bOffSeason ? TEXT(", off-season") : TEXT(""),
		*Active.Rule.Infamy.SeasonId.ToString(), *Active.NextSeasonId.ToString(), Active.NextStartUnix);

	OnSeasonChangedNative.Broadcast(Active);
	OnSeasonChanged.Broadcast(Active);
}

void UDASeasonSubsystem::HandleReplicatedSnapshot(const FDASeasonSnapshot& Snapshot)
{
	if (IsServerWorld())
	{
		return;
	}
	Active = Snapshot;
	bHasActive = true;
	OnSeasonChangedNative.Broadcast(Active);
	OnSeasonChanged.Broadcast(Active);
}

// ---- Changes ----

bool UDASeasonSubsystem::ForceSeason(FName SeasonIdOrPreset)
{
	if (!IsServerWorld() || SeasonIdOrPreset.IsNone())
	{
		return false;
	}
	TArray<FDASeasonWindow> Windows;
	if (LoadedCalendar)
	{
		LoadedCalendar->BuildWindows(Windows);
	}
	EDASeasonRulePreset Preset;
	if (FDASeasonSchedule::FindById(Windows, SeasonIdOrPreset) == INDEX_NONE && !FDASeasonPresets::FindByName(SeasonIdOrPreset.ToString(), Preset))
	{
		UE_LOG(LogDAGameplay, Warning, TEXT("Season: '%s' is neither a calendar season nor a preset"), *SeasonIdOrPreset.ToString());
		return false;
	}
	ForcedKey = SeasonIdOrPreset;
	Refresh(/*bApplyAlways*/ true);
	return true;
}

void UDASeasonSubsystem::ClearForcedSeason()
{
	if (!IsServerWorld())
	{
		return;
	}
	ForcedKey = NAME_None;
	Refresh(/*bApplyAlways*/ true);
}

void UDASeasonSubsystem::DevAdvanceClock(int64 Seconds)
{
	if (!IsServerWorld())
	{
		return;
	}
	DevClockOffsetSeconds += Seconds;
	UE_LOG(LogDAGameplay, Log, TEXT("Season: clock offset is now %lld s (now %lld)"), DevClockOffsetSeconds, GetServerUnixNow());
	Refresh(/*bApplyAlways*/ false);
}

void UDASeasonSubsystem::DevDump() const
{
	UE_LOG(LogDAGameplay, Log, TEXT("Season: clock %lld (offset %lld s), calendar %s, forced '%s'"),
		GetServerUnixNow(), DevClockOffsetSeconds, LoadedCalendar ? *GetNameSafe(LoadedCalendar) : TEXT("none"), *ForcedKey.ToString());
	if (LoadedCalendar)
	{
		for (const UDASeasonDefinition* Season : LoadedCalendar->Seasons)
		{
			if (Season)
			{
				const FDASeasonWindow Window = Season->ToWindow();
				UE_LOG(LogDAGameplay, Log, TEXT("  %s  %lld .. %lld  rule %s"), *Window.SeasonId.ToString(), Window.StartUnix, Window.EndUnix, *GetNameSafe(Season->Rule));
			}
		}
	}
	const FDASeasonRuleSet& Rule = Active.Rule;
	UE_LOG(LogDAGameplay, Log, TEXT("  active '%s' rule '%s'%s%s"), *Active.SeasonId.ToString(), *Rule.Infamy.SeasonId.ToString(),
		Active.bForced ? TEXT(" [forced]") : TEXT(""), Active.bOffSeason ? TEXT(" [off-season]") : TEXT(""));
	UE_LOG(LogDAGameplay, Log, TEXT("  infamy gain x%.2f, gap S/P/F x%.2f/%.2f/%.2f, decay x%.2f, bounty x%.2f"),
		Rule.Infamy.InfamyGainMultiplier, Rule.Infamy.SafeZoneGapMultiplier, Rule.Infamy.PartialZoneGapMultiplier, Rule.Infamy.FullZoneGapMultiplier,
		Rule.Infamy.DecayMultiplier, Rule.Infamy.BountyRewardMultiplier);
	UE_LOG(LogDAGameplay, Log, TEXT("  loot bag x%.2f, gear x%.2f, exclusive x%.2f, lifetime x%.2f; PvP damage S/P/F x%.2f/%.2f/%.2f"),
		Rule.Loot.PartialInventoryDropShareMultiplier, Rule.Loot.PartialEquipmentDropShareMultiplier, Rule.Loot.ExclusiveLootSecondsMultiplier,
		Rule.Loot.ContainerLifetimeMultiplier, Rule.Damage.SafePvPDamageMultiplier, Rule.Damage.PartialPvPDamageMultiplier, Rule.Damage.FullPvPDamageMultiplier);
}

// ---- Console (dev builds) ----

#if !UE_BUILD_SHIPPING

namespace DASeasonConsole
{
	UDASeasonSubsystem* ServerSubsystem(UWorld* World)
	{
		if (!World || World->GetNetMode() == NM_Client)
		{
			UE_LOG(LogDAGameplay, Warning, TEXT("Season: run this on the server (dedicated server console or listen server)"));
			return nullptr;
		}
		return World->GetSubsystem<UDASeasonSubsystem>();
	}

	FAutoConsoleCommandWithWorld DumpCommand(TEXT("DA.Season.Dump"), TEXT("Logs the season calendar, the season clock and the active PvP rule."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			if (const UDASeasonSubsystem* Seasons = ServerSubsystem(World))
			{
				Seasons->DevDump();
			}
		}));

	FAutoConsoleCommandWithWorldAndArgs ForceCommand(TEXT("DA.Season.Force"),
		TEXT("DA.Season.Force <SeasonId|Preset>: dev only, forces a calendar season or a built-in rule (BloodMoon, Truce, WardensWatch, Plunder, IronSkin, HuntingSeason, Neutral) until DA.Season.Clear."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UDASeasonSubsystem* Seasons = ServerSubsystem(World);
			if (Seasons && Args.Num() >= 1)
			{
				Seasons->ForceSeason(FName(*Args[0]));
			}
		}));

	FAutoConsoleCommandWithWorld ClearCommand(TEXT("DA.Season.Clear"), TEXT("Dev only: hands the season back to the calendar."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			if (UDASeasonSubsystem* Seasons = ServerSubsystem(World))
			{
				Seasons->ClearForcedSeason();
			}
		}));

	FAutoConsoleCommandWithWorldAndArgs ClockCommand(TEXT("DA.Season.AdvanceClock"),
		TEXT("DA.Season.AdvanceClock <Seconds>: dev only, moves the season clock (reach the next season without waiting). Negative goes back."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UDASeasonSubsystem* Seasons = ServerSubsystem(World);
			if (Seasons && Args.Num() >= 1)
			{
				Seasons->DevAdvanceClock(FCString::Atoi64(*Args[0]));
			}
		}));
}

#endif // !UE_BUILD_SHIPPING

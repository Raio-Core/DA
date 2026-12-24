// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Forensics/DADeathSiteSubsystem.h"
#include "Chat/DAChatSubsystem.h"
#include "CollisionQueryParams.h"
#include "DAAttributeSet.h"
#include "DAGameplay.h"
#include "DAPlayerState.h"
#include "Engine/World.h"
#include "Forensics/DADeathMarker.h"
#include "Forensics/DAForensicsPersistence.h"
#include "Forensics/DAForensicsSettings.h"
#include "Forensics/DATrailSign.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "Items/DAEquipmentComponent.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Items/DAItemDefinition.h"
#include "EngineUtils.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Loot/DALootContainer.h"
#include "Persistence/DAPersistenceSubsystem.h"
#include "Skills/DASkillComponent.h"
#include "TimerManager.h"
#include "Zones/DAZoneRiskSubsystem.h"

namespace DADeathSitePrivate
{
	constexpr float PruneIntervalSeconds = 60.f;
	/** A new trail point is kept only once the killer has moved at least this far from the last one, in cm. */
	constexpr float MinTrailStep = 150.f;
	/** How far below the site to look for the ground, in cm. */
	constexpr float GroundTraceDepth = 300.f;
}

UDADeathSiteSubsystem* UDADeathSiteSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDADeathSiteSubsystem>() : nullptr;
}

bool UDADeathSiteSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UDADeathSiteSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UDAZoneRiskSubsystem>();

	Rules.PlayerSiteLifetime = FMath::Max(60.f, PlayerSiteLifetimeSeconds);
	Rules.NpcGraveLifetime = FMath::Max(60.f, NpcGraveLifetimeSeconds);
	Rules.TrackLifetime = FMath::Max(0.f, TrackLifetimeSeconds);
	Rules.InspectRadius = FMath::Max(50.f, InspectRadius);
	Rules.MinTrackDistance = FMath::Max(0.f, MinTrackDistance);
	Rules.MaxRecords = FMath::Max(1, MaxRecords);
	Rules.BasePrecision = FMath::Clamp(BasePrecision, 0.f, 1.f);

	LoadedMarkerClass = MarkerClass.IsNull() ? nullptr : MarkerClass.LoadSynchronous();
	LoadedTrailSignClass = TrailSignClass.IsNull() ? nullptr : TrailSignClass.LoadSynchronous();
}

bool UDADeathSiteSubsystem::IsServerWorld() const
{
	const UWorld* World = GetWorld();
	return World && World->GetNetMode() != NM_Client;
}

void UDADeathSiteSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (!IsServerWorld())
	{
		return;
	}

	if (UDAZoneRiskSubsystem* Zone = UDAZoneRiskSubsystem::Get(this))
	{
		DeathHandle = Zone->OnPlayerDiedNative.AddUObject(this, &UDADeathSiteSubsystem::HandlePlayerDied);
	}

	if (UDAPersistenceSubsystem* Persistence = UDAPersistenceSubsystem::GetServer(this))
	{
		TWeakObjectPtr<UDADeathSiteSubsystem> WeakThis(this);
		Persistence->RegisterWorldSection(DAForensicsPersistence::SectionId, DAForensicsPersistence::SectionVersion,
			[WeakThis](TArray<uint8>& OutData)
			{
				const UDADeathSiteSubsystem* Self = WeakThis.Get();
				return Self && Self->ExportSaved(OutData);
			},
			[WeakThis](uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError)
			{
				UDADeathSiteSubsystem* Self = WeakThis.Get();
				return Self && Self->ImportSaved(SavedVersion, Data, OutError);
			});
	}

	DamageHandle = UDAAttributeSet::OnAnyDamageTakenNative.AddUObject(this, &UDADeathSiteSubsystem::HandleDamageTaken);

	InWorld.GetTimerManager().SetTimer(PruneHandle, this, &UDADeathSiteSubsystem::PruneExpired, DADeathSitePrivate::PruneIntervalSeconds, true);
	InWorld.GetTimerManager().SetTimer(ExposureHandle, this, &UDADeathSiteSubsystem::SampleExposure,
		FMath::Max(1.f, UDAForensicsSettings::Get().ExposureSampleSeconds), true);
}

void UDADeathSiteSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PruneHandle);
		World->GetTimerManager().ClearAllTimersForObject(this);
		if (UDAZoneRiskSubsystem* Zone = World->GetSubsystem<UDAZoneRiskSubsystem>())
		{
			Zone->OnPlayerDiedNative.Remove(DeathHandle);
		}
	}
	DeathHandle.Reset();
	UDAAttributeSet::OnAnyDamageTakenNative.Remove(DamageHandle);
	DamageHandle.Reset();
	KillerDescribers.Reset();
	WorldClockProvider = nullptr;
	EnvironmentProvider = nullptr;
	RecentHits.Reset();
	Passers.Reset();
	TrainedBy.Reset();
	SignsUntil.Reset();
	TrailActors.Reset();
	Markers.Reset();
	ContainerRecords.Reset();
	OnDeathRecordedNative.Clear();
	Super::Deinitialize();
}

double UDADeathSiteSubsystem::GetWorldNow() const
{
	if (WorldClockProvider)
	{
		const double Provided = WorldClockProvider();
		if (Provided >= 0.0)
		{
			return Provided;
		}
	}
	const UWorld* World = GetWorld();
	return World ? World->GetTimeSeconds() * FMath::Max(0.f, FallbackTimeRatio) : 0.0;
}

int32 UDADeathSiteSubsystem::AddKillerDescriber(FDAKillerDescriber Describer)
{
	const int32 Handle = NextDescriberHandle++;
	KillerDescribers.Add(Handle, MoveTemp(Describer));
	return Handle;
}

void UDADeathSiteSubsystem::RemoveKillerDescriber(int32 Handle)
{
	KillerDescribers.Remove(Handle);
}

// ---- Recording ----

void UDADeathSiteSubsystem::HandlePlayerDied(const FDAPlayerDeathEvent& Event)
{
	FDADeathRecord Record;
	Record.Kind = EDADeathSiteKind::PlayerRemains;
	Record.Location = Event.Location;
	// A death by one's own hand (or a fall the victim "caused") has no killer to read.
	AActor* Killer = Event.InstigatorActor.Get();
	if (Killer && UDAZoneRiskSubsystem::ResolvePlayerState(Killer) == Event.Victim.Get())
	{
		Killer = nullptr;
	}
	Record.AttackerCount = CountRecentAttackers(Event.Victim.Get());
	RecentHits.Remove(Event.Victim.Get());
	RecordDeath(MoveTemp(Record), Killer, Event.LootContainer.Get());
}

AActor* UDADeathSiteSubsystem::DescribeKiller(AActor* Killer, FDADeathRecord& InOutRecord) const
{
	if (!Killer)
	{
		return nullptr;
	}
	if (const AController* Controller = Cast<AController>(Killer))
	{
		if (Controller->GetPawn())
		{
			Killer = Controller->GetPawn();
		}
	}

	// A player: the weapon in their hand is the wound, their pawn leaves the trail.
	if (ADAPlayerState* KillerState = UDAZoneRiskSubsystem::ResolvePlayerState(Killer))
	{
		InOutRecord.bHadKiller = true;
		InOutRecord.Cause = EDAForensicCause::Violence;
		InOutRecord.TrackMaker = EDAForensicTrackMaker::Person;
		if (InOutRecord.Wound == EDAForensicWound::None)
		{
			const UDAEquipmentComponent* Equipment = KillerState->GetEquipmentComponent();
			const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this);
			const FName WeaponId = Equipment ? Equipment->GetWieldedWeaponItem() : NAME_None;
			const UDAItemDefinition* Definition = (Catalog && !WeaponId.IsNone()) ? Catalog->FindItemDefinition(WeaponId) : nullptr;
			const FDAWeaponStats Weapon = Definition ? Definition->Weapon : FDAWeaponRules::MakePreset(EDAWeaponKind::Unarmed);
			InOutRecord.Wound = FDAForensics::WoundFromWeapon(Weapon);
			InOutRecord.WeaponKind = Weapon.Kind;
			InOutRecord.bWeaponKindKnown = true;
		}
		return KillerState->GetPawn();
	}

	// Anything else: ask the describers (creatures live in another module).
	for (const TPair<int32, FDAKillerDescriber>& Pair : KillerDescribers)
	{
		if (Pair.Value && Pair.Value(*Killer, InOutRecord))
		{
			InOutRecord.bHadKiller = true;
			if (InOutRecord.Cause == EDAForensicCause::Unknown)
			{
				InOutRecord.Cause = EDAForensicCause::Violence;
			}
			return Killer;
		}
	}
	return nullptr;
}

int64 UDADeathSiteSubsystem::RecordDeath(FDADeathRecord Record, AActor* Killer, ADALootContainer* Container)
{
	UWorld* World = GetWorld();
	if (!World || !IsServerWorld())
	{
		return 0;
	}
	const double Now = GetWorldNow();
	Record.DeathWorldTime = Now;
	Record.ExpiresWorldTime = Now + (Record.Kind == EDADeathSiteKind::NpcGrave ? Rules.NpcGraveLifetime : Rules.PlayerSiteLifetime);
	Record.bHasHeading = false;
	AActor* Trail = DescribeKiller(Killer, Record);
	FillConditions(Record, Trail, Killer ? PersonOf(Killer) : nullptr);
	Record.LastExposureWorldTime = Now;
	if (Record.bHadKiller && Record.AttackerCount <= 0)
	{
		Record.AttackerCount = 1;
	}
	if (Record.Kind == EDADeathSiteKind::PlayerRemains)
	{
		Record.bRemainsGone = !IsValid(Container);
	}

	TArray<int64> Evicted;
	const int64 RecordId = Ledger.Add(Record, Rules.MaxRecords, &Evicted);
	for (const int64 Gone : Evicted)
	{
		RemoveMarker(Gone);
		TrailActors.Remove(Gone);
		Passers.Remove(Gone);
		TrainedBy.Remove(Gone);
		SignsUntil.Remove(Gone);
	}
	const FDADeathRecord* Stored = Ledger.Find(RecordId);
	if (!Stored)
	{
		return 0;
	}

	if (IsValid(Container) && Record.Kind == EDADeathSiteKind::PlayerRemains)
	{
		ContainerRecords.Add(Container, RecordId);
		Container->OnDestroyed.AddUniqueDynamic(this, &UDADeathSiteSubsystem::HandleContainerDestroyed);
	}
	else
	{
		SpawnMarker(*Stored);
	}

	// Whoever is standing here now (the killer, the body) does not count as trampling the site later.
	TSet<TWeakObjectPtr<const AActor>>& Present = Passers.Add(RecordId);
	const float Radius = UDAForensicsSettings::Get().Tuning.TrafficRadius;
	if (const AGameStateBase* GameState = World->GetGameState())
	{
		for (APlayerState* Candidate : GameState->PlayerArray)
		{
			const APawn* CandidatePawn = Candidate ? Candidate->GetPawn() : nullptr;
			if (CandidatePawn && FVector::Dist2D(CandidatePawn->GetActorLocation(), Stored->Location) <= Radius)
			{
				Present.Add(CandidatePawn);
			}
		}
	}

	if (Trail)
	{
		Present.Add(Trail);
		TrailActors.Add(RecordId, Trail);
		FTimerHandle Unused;
		World->GetTimerManager().SetTimer(Unused, FTimerDelegate::CreateWeakLambda(this, [this, RecordId]() { SampleTrack(RecordId, 1); }),
			UDAForensicsSettings::Get().Tuning.TrailPointIntervalSeconds, false);
	}

	UE_LOG(LogDAGameplay, Verbose, TEXT("Death site %lld recorded (%s)"), RecordId,
		Stored->Kind == EDADeathSiteKind::NpcGrave ? TEXT("grave") : TEXT("player"));
	OnDeathRecordedNative.Broadcast(*Stored);
	return RecordId;
}

void UDADeathSiteSubsystem::SampleTrack(int64 RecordId, int32 Attempt)
{
	const FDATrackingTuning& Tuning = UDAForensicsSettings::Get().Tuning;
	FDADeathRecord* Record = Ledger.Find(RecordId);
	const TWeakObjectPtr<AActor>* Found = TrailActors.Find(RecordId);
	const AActor* Trail = Found ? Found->Get() : nullptr;
	if (!Record || !Trail)
	{
		TrailActors.Remove(RecordId);
		return;
	}

	// Keep a point each time the killer has moved on; the first point far enough out sets the direction.
	const FVector Where = Trail->GetActorLocation();
	const FVector LastPoint = Record->TrailPoints.Num() > 0 ? Record->TrailPoints.Last() : Record->Location;
	const float FromSite = FVector::Dist2D(Where, Record->Location);
	if (FVector::Dist2D(Where, LastPoint) >= DADeathSitePrivate::MinTrailStep)
	{
		Record->TrailPoints.Add(Where);
		Record->TrackDistance = FromSite;
	}
	if (!Record->bHasHeading && FromSite >= Rules.MinTrackDistance)
	{
		Record->bHasHeading = true;
		Record->HeadingDegrees = FDAForensics::BearingDegrees(Record->Location, Where);
	}

	if (Attempt >= Tuning.TrailPoints || Record->TrailPoints.Num() >= Tuning.TrailPoints)
	{
		// Done following. A killer who never went far leaves no clear trail.
		TrailActors.Remove(RecordId);
		return;
	}
	if (UWorld* World = GetWorld())
	{
		const int32 NextAttempt = Attempt + 1;
		FTimerHandle Unused;
		World->GetTimerManager().SetTimer(Unused, FTimerDelegate::CreateWeakLambda(this, [this, RecordId, NextAttempt]() { SampleTrack(RecordId, NextAttempt); }),
			FMath::Max(1.f, Tuning.TrailPointIntervalSeconds), false);
	}
}

const AActor* UDADeathSiteSubsystem::PersonOf(AActor* Actor)
{
	if (!Actor)
	{
		return nullptr;
	}
	if (const ADAPlayerState* State = UDAZoneRiskSubsystem::ResolvePlayerState(Actor))
	{
		return State;
	}
	if (const AController* Controller = Cast<AController>(Actor))
	{
		return Controller->GetPawn() ? static_cast<const AActor*>(Controller->GetPawn()) : Controller;
	}
	return Actor;
}

void UDADeathSiteSubsystem::HandleDamageTaken(AActor* Victim, AActor* Instigator, float Damage)
{
	if (!Victim || !Instigator || Damage <= 0.f || Victim->GetWorld() != GetWorld() || !IsServerWorld())
	{
		return;
	}
	const AActor* Attacker = PersonOf(Instigator);
	if (!Attacker || Attacker == Victim)
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	const double Window = UDAForensicsSettings::Get().AttackerWindowSeconds;
	TArray<FRecentHit>& Hits = RecentHits.FindOrAdd(Victim);
	Hits.RemoveAll([Now, Window](const FRecentHit& Hit) { return !Hit.Attacker.IsValid() || Now - Hit.Time > Window; });
	if (FRecentHit* Existing = Hits.FindByPredicate([Attacker](const FRecentHit& Hit) { return Hit.Attacker.Get() == Attacker; }))
	{
		Existing->Time = Now;
	}
	else if (Hits.Num() < 32)
	{
		FRecentHit& Added = Hits.AddDefaulted_GetRef();
		Added.Attacker = Attacker;
		Added.Time = Now;
	}
}

int32 UDADeathSiteSubsystem::CountRecentAttackers(const AActor* Victim) const
{
	const TArray<FRecentHit>* Hits = Victim ? RecentHits.Find(Victim) : nullptr;
	const UWorld* World = GetWorld();
	if (!Hits || !World)
	{
		return 0;
	}
	const double Now = World->GetTimeSeconds();
	const double Window = UDAForensicsSettings::Get().AttackerWindowSeconds;
	int32 Count = 0;
	for (const FRecentHit& Hit : *Hits)
	{
		Count += (Hit.Attacker.IsValid() && Now - Hit.Time <= Window) ? 1 : 0;
	}
	return Count;
}

void UDADeathSiteSubsystem::FillConditions(FDADeathRecord& InOutRecord, AActor* KillerOrTrail, const AActor* KillerState) const
{
	const FDATrackingTuning& Tuning = UDAForensicsSettings::Get().Tuning;

	// The ground: the physical material under the site.
	InOutRecord.Softness = Tuning.DefaultSoftness;
	if (const UWorld* World = GetWorld())
	{
		FCollisionQueryParams Params(SCENE_QUERY_STAT(DADeathSiteGround), false);
		Params.bReturnPhysicalMaterial = true;
		if (KillerOrTrail)
		{
			Params.AddIgnoredActor(KillerOrTrail);
		}
		FHitResult Hit;
		const FVector Start = InOutRecord.Location + FVector(0.0, 0.0, 50.0);
		const FVector End = InOutRecord.Location - FVector(0.0, 0.0, DADeathSitePrivate::GroundTraceDepth);
		if (World->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params) && Hit.PhysMaterial.IsValid())
		{
			InOutRecord.Softness = Tuning.SoftnessFor(Hit.PhysMaterial->GetName());
		}
	}

	// The killer: how heavy (armour) and how careful (a stealth skill, when one is set).
	InOutRecord.Heft = 0.5f;
	InOutRecord.Stealth = 0.f;
	if (const ADAPlayerState* KillerPlayer = Cast<ADAPlayerState>(KillerState))
	{
		const UDAEquipmentComponent* Equipment = KillerPlayer->GetEquipmentComponent();
		const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this);
		const EDAArmourClass Armour = (Equipment && Catalog)
			? FDAWeaponRules::HeaviestArmour(*Catalog, Equipment->GetEquipment().Items) : EDAArmourClass::None;
		InOutRecord.Heft = Tuning.HeftFor(Armour);
		const UDASkillComponent* Skills = KillerPlayer->GetSkillComponent();
		if (Skills && !Tuning.StealthSkillId.IsNone())
		{
			InOutRecord.Stealth = FMath::Clamp(static_cast<float>(Skills->GetSkillLevel(Tuning.StealthSkillId)) / 100.f, 0.f, 1.f);
		}
	}
	else if (InOutRecord.bHadKiller)
	{
		InOutRecord.Heft = Tuning.HeftCreature;
	}
}

void UDADeathSiteSubsystem::SampleExposure()
{
	UWorld* World = GetWorld();
	if (!World || !IsServerWorld())
	{
		return;
	}
	const UDAForensicsSettings& Settings = UDAForensicsSettings::Get();
	const FDATrackingTuning& Tuning = Settings.Tuning;
	const double Now = GetWorldNow();
	const double MaxAge = static_cast<double>(Settings.ExposureMaxAgeHours) * 3600.0;

	// Who could be walking over a site: players, or every pawn when the designer asks for it.
	TArray<const APawn*> Walkers;
	if (Tuning.bCountAllPawns)
	{
		for (TActorIterator<APawn> It(World); It; ++It)
		{
			Walkers.Add(*It);
		}
	}
	else if (const AGameStateBase* GameState = World->GetGameState())
	{
		for (APlayerState* Candidate : GameState->PlayerArray)
		{
			if (const APawn* CandidatePawn = Candidate ? Candidate->GetPawn() : nullptr)
			{
				Walkers.Add(CandidatePawn);
			}
		}
	}

	for (const FDADeathRecord& Entry : Ledger.GetRecords())
	{
		FDADeathRecord* Site = Ledger.Find(Entry.Id);
		if (!Site || Site->IsExpired(Now) || Now - Site->DeathWorldTime > MaxAge)
		{
			continue;
		}
		const double Hours = FMath::Max(0.0, Now - Site->LastExposureWorldTime) / 3600.0;
		Site->LastExposureWorldTime = Now;

		EDAForensicWeather Weather = EDAForensicWeather::Dry;
		float Light = 1.f;
		if (EnvironmentProvider && EnvironmentProvider(Site->Location, Weather, Light))
		{
			Site->Washout += Tuning.WashPerHour(Weather) * static_cast<float>(Hours);
		}

		TSet<TWeakObjectPtr<const AActor>>& Counted = Passers.FindOrAdd(Site->Id);
		for (const APawn* Walker : Walkers)
		{
			if (Walker && !Counted.Contains(Walker) && FVector::Dist2D(Walker->GetActorLocation(), Site->Location) <= Tuning.TrafficRadius)
			{
				Counted.Add(Walker);
				++Site->Traffic;
			}
		}
	}
}

void UDADeathSiteSubsystem::HandleContainerDestroyed(AActor* DestroyedActor)
{
	ADALootContainer* Container = Cast<ADALootContainer>(DestroyedActor);
	int64 RecordId = 0;
	if (!Container || !ContainerRecords.RemoveAndCopyValue(Container, RecordId))
	{
		return;
	}
	UWorld* World = GetWorld();
	FDADeathRecord* Record = Ledger.Find(RecordId);
	if (!Record || !World || World->bIsTearingDown || Record->IsExpired(GetWorldNow()))
	{
		return;
	}
	Record->bRemainsGone = true;
	SpawnMarker(*Record);
}

void UDADeathSiteSubsystem::PruneExpired()
{
	TArray<int64> Removed;
	Ledger.Prune(GetWorldNow(), &Removed);
	for (const int64 Gone : Removed)
	{
		RemoveMarker(Gone);
		TrailActors.Remove(Gone);
		Passers.Remove(Gone);
		TrainedBy.Remove(Gone);
		SignsUntil.Remove(Gone);
	}
	for (auto It = RecentHits.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid() || It.Value().IsEmpty())
		{
			It.RemoveCurrent();
		}
	}
	for (auto It = ContainerRecords.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid() || !Ledger.Find(It.Value()))
		{
			It.RemoveCurrent();
		}
	}
}

void UDADeathSiteSubsystem::SpawnMarker(const FDADeathRecord& Record)
{
	UWorld* World = GetWorld();
	if (!World || World->bIsTearingDown || Markers.Contains(Record.Id))
	{
		return;
	}
	UClass* ClassToSpawn = LoadedMarkerClass ? LoadedMarkerClass.Get() : ADADeathMarker::StaticClass();
	const FTransform SpawnTransform(FRotator::ZeroRotator, Record.Location);
	ADADeathMarker* Marker = World->SpawnActorDeferred<ADADeathMarker>(ClassToSpawn, SpawnTransform, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Marker)
	{
		UE_LOG(LogDAGameplay, Warning, TEXT("Death site %lld: marker did not spawn"), Record.Id);
		return;
	}
	Marker->InitializeMarker(Record.Id, Record.Kind);
	Marker->FinishSpawning(SpawnTransform);
	Markers.Add(Record.Id, Marker);
}

void UDADeathSiteSubsystem::RemoveMarker(int64 RecordId)
{
	TWeakObjectPtr<ADADeathMarker> Marker;
	if (Markers.RemoveAndCopyValue(RecordId, Marker) && Marker.IsValid())
	{
		Marker->Destroy();
	}
}

void UDADeathSiteSubsystem::SpawnMarkersForLoadedRecords()
{
	TSet<int64> WithRemains;
	for (const TPair<TWeakObjectPtr<ADALootContainer>, int64>& Pair : ContainerRecords)
	{
		WithRemains.Add(Pair.Value);
	}
	for (const FDADeathRecord& Entry : Ledger.GetRecords())
	{
		if (!WithRemains.Contains(Entry.Id))
		{
			SpawnMarker(Entry);
		}
	}
}

// ---- Reading ----

int32 UDADeathSiteSubsystem::GetTrackingLevel(const ADAPlayerState& Player) const
{
	const FName SkillId = UDAForensicsSettings::Get().TrackingSkillId;
	const UDASkillComponent* Skills = Player.GetSkillComponent();
	return (Skills && !SkillId.IsNone()) ? Skills->GetSkillLevel(SkillId) : 0;
}

float UDADeathSiteSubsystem::GetPrecisionFor(const ADAPlayerState& Player) const
{
	return FDAForensics::PrecisionFromSkill(GetTrackingLevel(Player), Rules.BasePrecision);
}

FDAForensicReading UDADeathSiteSubsystem::ReadFor(const ADAPlayerState& Player, const FDADeathRecord& Record) const
{
	const UDAForensicsSettings& Settings = UDAForensicsSettings::Get();
	if (!Settings.bUseFactorReading)
	{
		return FDAForensicReading::FromPrecision(GetPrecisionFor(Player));
	}
	FDAForensicReadInput Input;
	Input.SkillLevel = GetTrackingLevel(Player);
	Input.ElapsedSeconds = FMath::Max(0.0, GetWorldNow() - Record.DeathWorldTime);
	Input.Washout = Record.Washout;
	Input.Traffic = Record.Traffic;
	Input.Softness = Record.Softness;
	Input.Heft = Record.Heft;
	Input.Stealth = Record.Stealth;
	Input.bRootrot = Record.bRootrotTouched;
	EDAForensicWeather Weather = EDAForensicWeather::Dry;
	float Light = 1.f;
	if (EnvironmentProvider && EnvironmentProvider(Record.Location, Weather, Light))
	{
		Input.Light = Light;
	}
	return FDAForensicReading::Compute(Settings.Tuning, Input);
}

FText UDADeathSiteSubsystem::DescribeFor(const ADAPlayerState& Player, int64 RecordId) const
{
	const FDADeathRecord* Record = Ledger.Find(RecordId);
	const double Now = GetWorldNow();
	if (!Record || Record->IsExpired(Now))
	{
		return FText::GetEmpty();
	}
	const uint64 Seed = FDAForensics::MakeSeed(Record->Id, Player.GetPlayerId());
	return FDAForensics::DescribeReading(*Record, Now, ReadFor(Player, *Record), Seed, Rules);
}

void UDADeathSiteSubsystem::TrainTracking(ADAPlayerState& Player, const FDADeathRecord& Record, const FDAForensicReading& Reading)
{
	const UDAForensicsSettings& Settings = UDAForensicsSettings::Get();
	UDASkillComponent* Skills = Player.GetSkillComponent();
	if (!Skills || Settings.TrackingSkillId.IsNone())
	{
		return;
	}
	// One lesson per site per player: looking again teaches nothing.
	TSet<int32>& Learned = TrainedBy.FindOrAdd(Record.Id);
	if (Learned.Contains(Player.GetPlayerId()))
	{
		return;
	}
	Learned.Add(Player.GetPlayerId());

	const FDATrackingTuning& Tuning = Settings.Tuning;
	const double AgeHours = FMath::Max(0.0, GetWorldNow() - Record.DeathWorldTime) / 3600.0;
	const float Weight = Tuning.InspectWeight + (AgeHours <= Tuning.FreshHours ? Tuning.FreshWeightBonus : 0.f);
	const float Challenge = FMath::Clamp(Reading.Difficulty * Tuning.ChallengeAtFullDifficulty, 1.f, 100.f);
	const FName Activity = TEXT("Check.Track");
	const FName SourceKey(*FString::Printf(TEXT("DeathSite.%lld"), Record.Id));
	Skills->ServerRecordUse(MakeArrayView(&Activity, 1), Challenge, Weight, SourceKey);
}

void UDADeathSiteSubsystem::ShowTrailSigns(ADAPlayerState& Player, const FDADeathRecord& Record)
{
	UWorld* World = GetWorld();
	AController* Viewer = Cast<AController>(Player.GetOwner());
	if (!World || !Viewer || Record.TrailPoints.IsEmpty() || !UDAForensicsSettings::Get().bTrailSigns)
	{
		return;
	}
	// Signs already up for this reader stay; no second set.
	const double RealNow = World->GetTimeSeconds();
	double& Until = SignsUntil.FindOrAdd(Record.Id).FindOrAdd(Player.GetPlayerId());
	if (Until > RealNow)
	{
		return;
	}
	const float Lifetime = UDAForensicsSettings::Get().Tuning.TrailSignLifetimeSeconds;
	Until = RealNow + Lifetime;

	UClass* ClassToSpawn = LoadedTrailSignClass ? LoadedTrailSignClass.Get() : ADATrailSign::StaticClass();
	for (int32 Step = 0; Step < Record.TrailPoints.Num(); ++Step)
	{
		const FTransform SignTransform(FRotator::ZeroRotator, Record.TrailPoints[Step]);
		ADATrailSign* Sign = World->SpawnActorDeferred<ADATrailSign>(ClassToSpawn, SignTransform, Viewer, nullptr,
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (Sign)
		{
			Sign->InitializeSign(Step);
			Sign->FinishSpawning(SignTransform);
			Sign->SetLifeSpan(Lifetime);
		}
	}
}

int64 UDADeathSiteSubsystem::FindRecordForActor(const AActor& Target) const
{
	if (const ADADeathMarker* Marker = Cast<ADADeathMarker>(&Target))
	{
		return Marker->GetRecordId();
	}
	for (const TPair<TWeakObjectPtr<ADALootContainer>, int64>& Pair : ContainerRecords)
	{
		if (Pair.Key.Get() == &Target)
		{
			return Pair.Value;
		}
	}
	const FDADeathRecord* Nearest = Ledger.FindNearest(Target.GetActorLocation(), Rules.InspectRadius, GetWorldNow());
	return Nearest ? Nearest->Id : 0;
}

EDAInteractResult UDADeathSiteSubsystem::ServerInspect(ADAPlayerState& Player, const AActor& Target)
{
	if (!IsServerWorld())
	{
		return EDAInteractResult::InvalidTarget;
	}
	const FDADeathRecord* Record = Ledger.Find(FindRecordForActor(Target));
	const double Now = GetWorldNow();
	if (!Record || Record->IsExpired(Now))
	{
		return EDAInteractResult::NotAvailable;
	}
	const FDAForensicReading Reading = ReadFor(Player, *Record);
	const FText Text = FDAForensics::DescribeReading(*Record, Now, Reading, FDAForensics::MakeSeed(Record->Id, Player.GetPlayerId()), Rules);
	if (Text.IsEmpty())
	{
		return EDAInteractResult::NotAvailable;
	}
	TrainTracking(Player, *Record, Reading);
	if (Reading.bTrailSigns && Record->bHasHeading)
	{
		ShowTrailSigns(Player, *Record);
	}
	if (UDAInteractionComponent* Interaction = Player.GetInteractionComponent())
	{
		Interaction->ServerNotify(Text);
	}
	// Also in chat, where it can be read again. Never pass null here: that would tell every player.
	if (UDAChatSubsystem* Chat = UDAChatSubsystem::Get(this))
	{
		Chat->SendSystemMessage(&Player, Text.ToString());
	}
	return EDAInteractResult::Ok;
}

// ---- Saving ----

bool UDADeathSiteSubsystem::ExportSaved(TArray<uint8>& OutData) const
{
	DAForensicsPersistence::Write(Ledger, GetWorldNow(), OutData);
	return true;
}

bool UDADeathSiteSubsystem::ImportSaved(uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError)
{
	TArray<FDADeathRecord> Loaded;
	int64 LoadedNextId = 0;
	if (!DAForensicsPersistence::Read(SavedVersion, Data, GetWorldNow(), Loaded, LoadedNextId, OutError))
	{
		return false;
	}
	// Normally nothing has died yet when the save arrives; if something did, keep it under a new id.
	TArray<FDADeathRecord> Merged = MoveTemp(Loaded);
	int64 HighestLoaded = LoadedNextId - 1;
	TMap<int64, int64> NewIds;
	for (const FDADeathRecord& Live : Ledger.GetRecords())
	{
		FDADeathRecord Copy = Live;
		Copy.Id = ++HighestLoaded;
		NewIds.Add(Live.Id, Copy.Id);
		RemoveMarker(Live.Id);
		Merged.Add(MoveTemp(Copy));
	}
	for (auto It = ContainerRecords.CreateIterator(); It; ++It)
	{
		const int64* Renamed = NewIds.Find(It.Value());
		if (Renamed && It.Key().IsValid())
		{
			It.Value() = *Renamed;
		}
		else
		{
			It.RemoveCurrent();
		}
	}
	TrailActors.Reset();
	Passers.Reset();
	TrainedBy.Reset();
	SignsUntil.Reset();
	Ledger.Restore(MoveTemp(Merged), HighestLoaded + 1);

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]() { SpawnMarkersForLoadedRecords(); }));
	}
	UE_LOG(LogDAGameplay, Log, TEXT("Death sites: loaded %d"), Ledger.Num());
	return true;
}

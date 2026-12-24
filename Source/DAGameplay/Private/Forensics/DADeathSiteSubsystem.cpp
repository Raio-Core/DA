// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Forensics/DADeathSiteSubsystem.h"
#include "Chat/DAChatSubsystem.h"
#include "DAGameplay.h"
#include "DAPlayerState.h"
#include "Engine/World.h"
#include "Forensics/DADeathMarker.h"
#include "Forensics/DAForensicsPersistence.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "Items/DAEquipmentComponent.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Items/DAItemDefinition.h"
#include "Loot/DALootContainer.h"
#include "Persistence/DAPersistenceSubsystem.h"
#include "Skills/DASkillComponent.h"
#include "TimerManager.h"
#include "Zones/DAZoneRiskSubsystem.h"

namespace DADeathSitePrivate
{
	/** Looks at where the killer went this many times, TrackSampleIntervalSeconds apart. */
	constexpr int32 TrackSampleAttempts = 3;
	constexpr float PruneIntervalSeconds = 60.f;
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

	InWorld.GetTimerManager().SetTimer(PruneHandle, this, &UDADeathSiteSubsystem::PruneExpired, DADeathSitePrivate::PruneIntervalSeconds, true);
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
	KillerDescribers.Reset();
	WorldClockProvider = nullptr;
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

	if (Trail)
	{
		TrailActors.Add(RecordId, Trail);
		FTimerHandle Unused;
		World->GetTimerManager().SetTimer(Unused, FTimerDelegate::CreateWeakLambda(this, [this, RecordId]() { SampleTrack(RecordId, 1); }),
			FMath::Max(1.f, TrackSampleIntervalSeconds), false);
	}

	UE_LOG(LogDAGameplay, Verbose, TEXT("Death site %lld recorded (%s)"), RecordId,
		Stored->Kind == EDADeathSiteKind::NpcGrave ? TEXT("grave") : TEXT("player"));
	OnDeathRecordedNative.Broadcast(*Stored);
	return RecordId;
}

void UDADeathSiteSubsystem::SampleTrack(int64 RecordId, int32 Attempt)
{
	FDADeathRecord* Record = Ledger.Find(RecordId);
	const TWeakObjectPtr<AActor>* Found = TrailActors.Find(RecordId);
	const AActor* Trail = Found ? Found->Get() : nullptr;
	if (!Record || !Trail)
	{
		TrailActors.Remove(RecordId);
		return;
	}
	const FVector Where = Trail->GetActorLocation();
	if (FVector::Dist2D(Where, Record->Location) >= Rules.MinTrackDistance)
	{
		Record->bHasHeading = true;
		Record->HeadingDegrees = FDAForensics::BearingDegrees(Record->Location, Where);
		TrailActors.Remove(RecordId);
		return;
	}
	if (Attempt >= DADeathSitePrivate::TrackSampleAttempts)
	{
		// They stayed close (or circled back): no clear trail.
		TrailActors.Remove(RecordId);
		return;
	}
	if (UWorld* World = GetWorld())
	{
		const int32 NextAttempt = Attempt + 1;
		FTimerHandle Unused;
		World->GetTimerManager().SetTimer(Unused, FTimerDelegate::CreateWeakLambda(this, [this, RecordId, NextAttempt]() { SampleTrack(RecordId, NextAttempt); }),
			FMath::Max(1.f, TrackSampleIntervalSeconds), false);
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

float UDADeathSiteSubsystem::GetPrecisionFor(const ADAPlayerState& Player) const
{
	const UDASkillComponent* Skills = Player.GetSkillComponent();
	const int32 Level = (Skills && !PrecisionSkillId.IsNone()) ? Skills->GetSkillLevel(PrecisionSkillId) : 0;
	return FDAForensics::PrecisionFromSkill(Level, Rules.BasePrecision);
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
	return FDAForensics::Describe(*Record, Now, GetPrecisionFor(Player), Seed, Rules);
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
	const FText Text = DescribeFor(Player, FindRecordForActor(Target));
	if (Text.IsEmpty())
	{
		return EDAInteractResult::NotAvailable;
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
	Ledger.Restore(MoveTemp(Merged), HighestLoaded + 1);

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]() { SpawnMarkersForLoadedRecords(); }));
	}
	UE_LOG(LogDAGameplay, Log, TEXT("Death sites: loaded %d"), Ledger.Num());
	return true;
}

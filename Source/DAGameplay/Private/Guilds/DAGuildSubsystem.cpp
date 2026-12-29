// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Guilds/DAGuildSubsystem.h"
#include "AbilitySystemComponent.h"
#include "DAGameplay.h"
#include "DAGameplayTags.h"
#include "DAPlayerState.h"
#include "Economy/DAWalletBountyBank.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "Guilds/DAGuildComponent.h"
#include "Guilds/DAGuildSettings.h"
#include "Guilds/DAGuildTreasury.h"
#include "Economy/DAEconomyJournal.h"
#include "Economy/DAEconomySubsystem.h"
#include "HAL/IConsoleManager.h"
#include "Infamy/DAInfamySubsystem.h"
#include "Misc/DateTime.h"
#include "Persistence/DAGuildPersistence.h"
#include "Persistence/DAPersistenceSubsystem.h"
#include "Territory/DASiegeObjective.h"
#include "Territory/DATerritoryVolume.h"
#include "TimerManager.h"
#include "Zones/DAZoneRiskSubsystem.h"

namespace DAGuildSubsystemPrivate
{
	const TCHAR* EventName(EDATerritoryEventType Type)
	{
		switch (Type)
		{
		case EDATerritoryEventType::Claimed: return TEXT("claimed");
		case EDATerritoryEventType::Released: return TEXT("released");
		case EDATerritoryEventType::UpkeepPaid: return TEXT("upkeep paid");
		case EDATerritoryEventType::UpkeepMissed: return TEXT("upkeep missed");
		case EDATerritoryEventType::LostToUpkeep: return TEXT("lost to unpaid upkeep");
		case EDATerritoryEventType::WindowChanged: return TEXT("siege window moved");
		case EDATerritoryEventType::SiegeDeclared: return TEXT("siege declared");
		case EDATerritoryEventType::SiegeStarted: return TEXT("siege started");
		case EDATerritoryEventType::ObjectiveTaken: return TEXT("objective taken");
		case EDATerritoryEventType::ObjectiveRetaken: return TEXT("objective retaken");
		case EDATerritoryEventType::SiegeWonByAttackers: return TEXT("siege won by attackers");
		case EDATerritoryEventType::SiegeWonByDefenders: return TEXT("siege held by defenders");
		case EDATerritoryEventType::SiegeCancelled: return TEXT("siege cancelled");
		case EDATerritoryEventType::KeepBroken: return TEXT("keep broken");
		case EDATerritoryEventType::TaxCollected: return TEXT("tax collected");
		default: return TEXT("event");
		}
	}

	template <typename TAsset, typename TRules>
	TRules LoadRules(const TSoftObjectPtr<TAsset>& Asset, const TRules& FromSettings, const TCHAR* What)
	{
		TRules Rules = FromSettings;
		if (!Asset.IsNull())
		{
			if (const TAsset* Loaded = Asset.LoadSynchronous())
			{
				Rules = Loaded->Rules;
			}
			else
			{
				UE_LOG(LogDAGameplay, Warning, TEXT("Guilds: %s %s did not load; using Project Settings"), What, *Asset.ToString());
			}
		}
		FString Error;
		if (!Rules.Validate(Error))
		{
			UE_LOG(LogDAGameplay, Error, TEXT("Guilds: %s are invalid (%s); using built-in rules"), What, *Error);
			Rules = TRules();
		}
		return Rules;
	}
}

UDAGuildSubsystem* UDAGuildSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDAGuildSubsystem>() : nullptr;
}

bool UDAGuildSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UDAGuildSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Collection.InitializeDependency<UDAZoneRiskSubsystem>();
	Collection.InitializeDependency<UDAInfamySubsystem>();
	Super::Initialize(Collection);

	const UDAGuildSettings* Settings = GetDefault<UDAGuildSettings>();
	GuildRules = DAGuildSubsystemPrivate::LoadRules<UDAGuildRulesAsset, FDAGuildRules>(GuildRulesAsset, Settings->Guilds, TEXT("guild rules"));
	TerritoryRules = DAGuildSubsystemPrivate::LoadRules<UDATerritoryRulesAsset, FDATerritoryRules>(TerritoryRulesAsset, Settings->Territory, TEXT("territory rules"));
	TaxRules = Settings->Taxes;

	// The roster asks the map before letting a guild in a siege disband. Both live and die with this subsystem.
	Roster.IsSiegeLocked = [this](const FDAGuildId& Guild) { return Map.IsSiegeLocked(Guild); };
}

bool UDAGuildSubsystem::ImportSaved(uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError)
{
	FDAGuildRoster LoadedRoster;
	FDATerritoryMap LoadedMap;
	if (!DAGuildPersistence::Read(SavedVersion, Data, LoadedRoster, LoadedMap, OutError))
	{
		bSaveRefused = true;
		return false;
	}
	// Volumes may have registered their territories already. Keep their real definitions, and keep any territory
	// that has no saved state yet as unowned.
	for (const TPair<FName, FDATerritoryState>& Live : Map.Territories)
	{
		if (FDATerritoryState* Saved = LoadedMap.Territories.Find(Live.Key))
		{
			Saved->Definition = Live.Value.Definition;
		}
		else
		{
			LoadedMap.Territories.Add(Live.Key, Live.Value);
		}
	}
	LoadedRoster.IsSiegeLocked = Roster.IsSiegeLocked;
	Roster = MoveTemp(LoadedRoster);
	Map = MoveTemp(LoadedMap);
	UE_LOG(LogDAGameplay, Log, TEXT("Guilds: restored %d guilds and %d territories from the save"), Roster.Guilds.Num(), Map.Territories.Num());
	return true;
}

bool UDAGuildSubsystem::IsServerWorld() const
{
	const UWorld* World = GetWorld();
	return World && World->GetNetMode() != NM_Client;
}

void UDAGuildSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (!IsServerWorld())
	{
		return;
	}

	if (bInstallInfamyHooks)
	{
		if (UDAInfamySubsystem* Infamy = UDAInfamySubsystem::Get(this))
		{
			TWeakObjectPtr<UDAGuildSubsystem> WeakThis(this);
			Infamy->SetAssociationProvider([WeakThis](const FDAPlayerKey& A, const FDAPlayerKey& B)
			{
				const UDAGuildSubsystem* Self = WeakThis.Get();
				return Self && Self->Roster.AreGuildmates(A, B);
			});
			Infamy->SetSanctionedKillProvider([WeakThis](const FDAPlayerKey& Killer, const FDAPlayerKey& Victim, const FVector& Location)
			{
				const UDAGuildSubsystem* Self = WeakThis.Get();
				return Self && Self->IsSanctionedKillAt(Killer, Victim, Location);
			});
		}
		else
		{
			UE_LOG(LogDAGameplay, Warning, TEXT("Guilds: no infamy subsystem, so guildmates and sieges are not known to infamy"));
		}
	}

	// Guilds and territories are saved with the world checkpoint. The section is registered even if saving is off,
	// so a server that turns saving on later finds nothing missing.
	if (UDAPersistenceSubsystem* Persistence = UDAPersistenceSubsystem::GetServer(this))
	{
		TWeakObjectPtr<UDAGuildSubsystem> WeakThis(this);
		Persistence->RegisterWorldSection(DAGuildPersistence::SectionId, DAGuildPersistence::SectionVersion,
			[WeakThis](TArray<uint8>& OutData)
			{
				const UDAGuildSubsystem* Self = WeakThis.Get();
				if (!Self)
				{
					return false;
				}
				DAGuildPersistence::Write(Self->Roster, Self->Map, OutData);
				return true;
			},
			[WeakThis](uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError)
			{
				UDAGuildSubsystem* Self = WeakThis.Get();
				return Self && Self->ImportSaved(SavedVersion, Data, OutError);
			});

		// Treasury coins need a save to survive a restart, so deposits and withdrawals work only while saving runs.
		if (!CoinBank && Persistence->GetState() != EDAPersistenceState::Disabled)
		{
			TWeakObjectPtr<UDAPersistenceSubsystem> WeakPersistence(Persistence);
			CoinBank = MakeShared<FDAWalletGuildBank>(GetWorld(), [WeakPersistence]()
			{
				const UDAPersistenceSubsystem* P = WeakPersistence.Get();
				return P && P->GetState() == EDAPersistenceState::Running;
			});
		}
	}

	LastTickTime = InWorld.GetTimeSeconds();
	InWorld.GetTimerManager().SetTimer(TickHandle, this, &UDAGuildSubsystem::TickGuilds, FMath::Max(0.25f, TickIntervalSeconds), true);
	UE_LOG(LogDAGameplay, Log, TEXT("Guilds: active"));
}

void UDAGuildSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(TickHandle);
	}
	Roster.IsSiegeLocked = nullptr;
	CoinBank.Reset();
	TaxSource.Reset();
	KeepHooks = FDAKeepHooks();
	OnTerritoryEventNative.Clear();
	Super::Deinitialize();
}

// ---- Level actors ----

void UDAGuildSubsystem::RegisterTerritoryVolume(ADATerritoryVolume* Volume)
{
	if (!Volume || !IsServerWorld())
	{
		return;
	}
	if (!Volume->Definition || Volume->GetTerritoryId().IsNone())
	{
		UE_LOG(LogDAGameplay, Error, TEXT("Guilds: territory volume %s has no definition or territory id; ignored"), *GetNameSafe(Volume));
		return;
	}
	TerritoryVolumes.AddUnique(Volume);
	// Registered on the next pass, once the zone volumes it sits in have registered too.
	PendingVolumes.AddUnique(Volume);
}

void UDAGuildSubsystem::UnregisterTerritoryVolume(ADATerritoryVolume* Volume)
{
	TerritoryVolumes.Remove(Volume);
	PendingVolumes.Remove(Volume);
}

void UDAGuildSubsystem::RegisterSiegeObjective(ADASiegeObjective* Objective)
{
	if (Objective && IsServerWorld())
	{
		Objectives.AddUnique(Objective);
	}
}

void UDAGuildSubsystem::UnregisterSiegeObjective(ADASiegeObjective* Objective)
{
	Objectives.Remove(Objective);
}

void UDAGuildSubsystem::FlushPendingTerritories()
{
	if (PendingVolumes.IsEmpty())
	{
		return;
	}
	const UDAZoneRiskSubsystem* Zones = UDAZoneRiskSubsystem::Get(this);
	for (const TWeakObjectPtr<ADATerritoryVolume>& Weak : PendingVolumes)
	{
		const ADATerritoryVolume* Volume = Weak.Get();
		if (!Volume || !Volume->Definition)
		{
			continue;
		}
		FDATerritoryDefinitionData Data = Volume->Definition->Data;
		// The tier comes from the zone volumes, never from the definition, so a territory can't sit in the heartland
		// by mistake. An unknown zone counts as the heartland: safe until a zone volume says otherwise.
		Data.ZoneTier = Zones ? Zones->GetTierAt(Volume->GetActorLocation()) : EDAZoneRiskTier::Safe;

		if (const FDATerritoryState* Known = Map.FindTerritory(Data.TerritoryId))
		{
			const FDATerritoryDefinitionData& Old = Known->Definition;
			if (Old.ClaimCost != Data.ClaimCost || Old.UpkeepCost != Data.UpkeepCost || Old.NumObjectives != Data.NumObjectives
				|| Old.ZoneTier != Data.ZoneTier)
			{
				UE_LOG(LogDAGameplay, Warning, TEXT("Guilds: volumes for territory %s disagree on its definition or zone; the last one wins"),
					*Data.TerritoryId.ToString());
			}
		}
		if (!Map.RegisterTerritory(Data))
		{
			UE_LOG(LogDAGameplay, Error, TEXT("Guilds: territory %s could not be registered"), *Data.TerritoryId.ToString());
		}
	}
	PendingVolumes.Reset();
}

ADATerritoryVolume* UDAGuildSubsystem::FindVolumeAt(const FVector& Location) const
{
	for (const TWeakObjectPtr<ADATerritoryVolume>& Weak : TerritoryVolumes)
	{
		ADATerritoryVolume* Volume = Weak.Get();
		if (Volume && Volume->EncompassesPoint(Location))
		{
			return Volume;
		}
	}
	return nullptr;
}

FName UDAGuildSubsystem::GetTerritoryIdAt(const FVector& Location) const
{
	const ADATerritoryVolume* Volume = FindVolumeAt(Location);
	return Volume ? Volume->GetTerritoryId() : NAME_None;
}

// ---- Reads ----

int64 UDAGuildSubsystem::GetNow() const
{
	return FDateTime::UtcNow().ToUnixTimestamp() + DevClockOffsetSeconds;
}

bool UDAGuildSubsystem::IsSanctionedKillAt(const FDAPlayerKey& Killer, const FDAPlayerKey& Victim, const FVector& Location) const
{
	const FName TerritoryId = GetTerritoryIdAt(Location);
	return !TerritoryId.IsNone() && Map.IsSanctionedKill(Killer, Victim, TerritoryId, Roster);
}

EDASiegeSide UDAGuildSubsystem::GetSideInSiege(const FDAPlayerKey& Player, FName TerritoryId) const
{
	const FDASiege* Siege = Map.FindActiveSiegeAt(TerritoryId);
	return Siege ? Map.GetSiegeSide(*Siege, Player, Roster) : EDASiegeSide::None;
}

EDATerritoryResult UDAGuildSubsystem::BreakKeep(FName TerritoryId)
{
	if (!IsServerWorld())
	{
		return EDATerritoryResult::ServerError;
	}
	TArray<FDATerritoryEvent> Events;
	const EDATerritoryResult Result = Map.BreakKeep(TerritoryId, GetNow(), Roster, TerritoryRules, &Events);
	HandleEvents(Events);
	return Result;
}

void UDAGuildSubsystem::ShowKeeps(const TMap<FName, FIntPoint>& Keeps)
{
	for (const TWeakObjectPtr<ADATerritoryVolume>& Weak : TerritoryVolumes)
	{
		if (ADATerritoryVolume* Volume = Weak.Get())
		{
			const FIntPoint Health = Keeps.FindRef(Volume->GetTerritoryId());
			Volume->SetServerKeep(Health.X, Health.Y);
		}
	}
}

FDAPlayerKey UDAGuildSubsystem::KeyOf(const ADAPlayerState* PlayerState)
{
	return FDAPlayerKey::FromPlayerState(PlayerState);
}

bool UDAGuildSubsystem::IsAlive(const ADAPlayerState* PlayerState)
{
	const APawn* Pawn = PlayerState ? PlayerState->GetPawn() : nullptr;
	if (!IsValid(Pawn))
	{
		return false;
	}
	const UAbilitySystemComponent* ASC = PlayerState->GetAbilitySystemComponent();
	return ASC && !ASC->HasMatchingGameplayTag(DAGameplayTags::State_Dead);
}

// ---- Guild requests ----

EDAGuildResult UDAGuildSubsystem::CreateGuild(ADAPlayerState* Actor, const FString& Name, const FString& Tag)
{
	if (!Actor || !IsServerWorld())
	{
		return EDAGuildResult::ServerError;
	}
	FDAGuildId Id;
	const EDAGuildResult Result = Roster.CreateGuild(KeyOf(Actor), Name, Tag, GetNow(), GuildRules, &Id);
	if (Result == EDAGuildResult::Ok)
	{
		UE_LOG(LogDAGameplay, Log, TEXT("Guilds: %s founded %s [%s]"), *KeyOf(Actor).ToString(), *Id.ToString(), *Roster.FindGuild(Id)->Tag);
		RefreshViews();
	}
	return Result;
}

EDAGuildResult UDAGuildSubsystem::Invite(ADAPlayerState* Actor, ADAPlayerState* Target)
{
	if (!Actor || !IsServerWorld())
	{
		return EDAGuildResult::ServerError;
	}
	if (!IsValid(Target))
	{
		return EDAGuildResult::InvalidPlayer;
	}
	const EDAGuildResult Result = Roster.Invite(KeyOf(Actor), KeyOf(Target), GetNow(), GuildRules);
	if (Result == EDAGuildResult::Ok)
	{
		RefreshViews();
	}
	return Result;
}

EDAGuildResult UDAGuildSubsystem::RespondToInvite(ADAPlayerState* Actor, const FDAGuildId& Guild, bool bAccept)
{
	if (!Actor || !IsServerWorld())
	{
		return EDAGuildResult::ServerError;
	}
	const FDAPlayerKey Key = KeyOf(Actor);
	const EDAGuildResult Result = bAccept ? Roster.AcceptInvite(Key, Guild, GetNow(), GuildRules) : Roster.DeclineInvite(Key, Guild);
	if (Result == EDAGuildResult::Ok)
	{
		if (bAccept)
		{
			UE_LOG(LogDAGameplay, Log, TEXT("Guilds: %s joined %s"), *Key.ToString(), *Guild.ToString());
		}
		RefreshViews();
	}
	return Result;
}

EDAGuildResult UDAGuildSubsystem::Leave(ADAPlayerState* Actor)
{
	if (!Actor || !IsServerWorld())
	{
		return EDAGuildResult::ServerError;
	}
	FDAGuildId Disbanded;
	const EDAGuildResult Result = Roster.Leave(KeyOf(Actor), GetNow(), GuildRules, &Disbanded);
	if (Result == EDAGuildResult::Ok)
	{
		if (Disbanded.IsValid())
		{
			UE_LOG(LogDAGameplay, Log, TEXT("Guilds: %s disbanded as its last member left"), *Disbanded.ToString());
		}
		RefreshViews();
	}
	return Result;
}

EDAGuildResult UDAGuildSubsystem::Kick(ADAPlayerState* Actor, const FDAPlayerKey& Target)
{
	if (!Actor || !IsServerWorld())
	{
		return EDAGuildResult::ServerError;
	}
	const EDAGuildResult Result = Roster.Kick(KeyOf(Actor), Target, GetNow(), GuildRules);
	if (Result == EDAGuildResult::Ok)
	{
		UE_LOG(LogDAGameplay, Log, TEXT("Guilds: %s removed %s"), *KeyOf(Actor).ToString(), *Target.ToString());
		RefreshViews();
	}
	return Result;
}

EDAGuildResult UDAGuildSubsystem::SetRank(ADAPlayerState* Actor, const FDAPlayerKey& Target, EDAGuildRank NewRank)
{
	if (!Actor || !IsServerWorld())
	{
		return EDAGuildResult::ServerError;
	}
	const EDAGuildResult Result = Roster.SetRank(KeyOf(Actor), Target, NewRank, GuildRules);
	if (Result == EDAGuildResult::Ok)
	{
		RefreshViews();
	}
	return Result;
}

EDAGuildResult UDAGuildSubsystem::TransferLeadership(ADAPlayerState* Actor, const FDAPlayerKey& Target)
{
	if (!Actor || !IsServerWorld())
	{
		return EDAGuildResult::ServerError;
	}
	const EDAGuildResult Result = Roster.TransferLeadership(KeyOf(Actor), Target);
	if (Result == EDAGuildResult::Ok)
	{
		UE_LOG(LogDAGameplay, Log, TEXT("Guilds: %s handed leadership to %s"), *KeyOf(Actor).ToString(), *Target.ToString());
		RefreshViews();
	}
	return Result;
}

EDAGuildResult UDAGuildSubsystem::Disband(ADAPlayerState* Actor)
{
	if (!Actor || !IsServerWorld())
	{
		return EDAGuildResult::ServerError;
	}
	FDAGuildId Disbanded;
	const EDAGuildResult Result = Roster.Disband(KeyOf(Actor), GetNow(), GuildRules, &Disbanded);
	if (Result == EDAGuildResult::Ok)
	{
		UE_LOG(LogDAGameplay, Log, TEXT("Guilds: %s disbanded %s"), *KeyOf(Actor).ToString(), *Disbanded.ToString());
		// Its territory is released on the next clock pass (the map frees land whose owner no longer exists).
		RefreshViews();
	}
	return Result;
}

EDAGuildResult UDAGuildSubsystem::Deposit(ADAPlayerState* Actor, int64 Coins)
{
	if (!Actor || !IsServerWorld())
	{
		return EDAGuildResult::ServerError;
	}
	const EDAGuildResult Gate = CheckCoinMoveAllowed(Actor);
	if (Gate != EDAGuildResult::Ok)
	{
		return Gate;
	}
	const FDAPlayerKey Key = KeyOf(Actor);
	FDAGuildId GuildId;
	const EDAGuildResult Result = DAGuildTreasury::Deposit(Roster, CoinBank.Get(), Key, Coins, &GuildId);
	if (Result == EDAGuildResult::Ok)
	{
		UE_LOG(LogDAGameplay, Log, TEXT("Guilds: %s deposited %lld coins into %s"), *Key.ToString(), Coins, *GuildId.ToString());
		RefreshViews();
	}
	return Result;
}

EDAGuildResult UDAGuildSubsystem::Withdraw(ADAPlayerState* Actor, int64 Coins)
{
	if (!Actor || !IsServerWorld())
	{
		return EDAGuildResult::ServerError;
	}
	const EDAGuildResult Gate = CheckCoinMoveAllowed(Actor);
	if (Gate != EDAGuildResult::Ok)
	{
		return Gate;
	}
	const FDAPlayerKey Key = KeyOf(Actor);
	FDAGuildId GuildId;
	const EDAGuildResult Result = DAGuildTreasury::Withdraw(Roster, CoinBank.Get(), Key, Coins, GuildRules, &GuildId);
	if (Result == EDAGuildResult::Ok)
	{
		UE_LOG(LogDAGameplay, Log, TEXT("Guilds: %s withdrew %lld coins from %s"), *Key.ToString(), Coins, *GuildId.ToString());
		RefreshViews();
	}
	return Result;
}

EDAGuildResult UDAGuildSubsystem::CheckCoinMoveAllowed(const ADAPlayerState* Actor) const
{
	if (!CoinBank)
	{
		return EDAGuildResult::NoCoinBank;
	}
	// The treasury is saved in the world checkpoint and the wallet in the player's record. Both sides must be
	// saved together, so a player whose own record isn't loaded or isn't written (load failed, a second login
	// with the same ID, a session-only ID) can't move coin in or out: it would be duplicated or lost on restart.
	if (bRequireSavedPlayerForCoin && !UDAPersistenceSubsystem::IsPlayerSaved(Actor))
	{
		return EDAGuildResult::SaveNotReady;
	}
	return EDAGuildResult::Ok;
}

// ---- Territory requests ----

EDATerritoryResult UDAGuildSubsystem::ClaimTerritory(ADAPlayerState* Actor, ADATerritoryVolume* Volume)
{
	if (!Actor || !IsServerWorld())
	{
		return EDATerritoryResult::ServerError;
	}
	if (!IsValid(Volume) || Volume->GetTerritoryId().IsNone())
	{
		return EDATerritoryResult::UnknownTerritory;
	}
	// Planting a banner: the claimer's own living body has to stand on the land. The client's word is not enough.
	const APawn* Pawn = Actor->GetPawn();
	if (!IsAlive(Actor) || !Pawn || !Volume->EncompassesPoint(Pawn->GetActorLocation()))
	{
		return EDATerritoryResult::NotInTerritory;
	}
	FlushPendingTerritories();
	// Taken land answers AlreadyOwned below, whether or not the claimer has a Keep.
	const FDAGuildId Guild = Roster.GetGuildOf(KeyOf(Actor));
	if (FDAKeepRules::Get().bKeepsEnabled && Guild.IsValid() && !Map.GetOwner(Volume->GetTerritoryId()).IsValid()
		&& !(KeepHooks.CanClaimWith && KeepHooks.CanClaimWith(Volume->GetTerritoryId(), Guild)))
	{
		return EDATerritoryResult::NoKeep;
	}
	TArray<FDATerritoryEvent> Events;
	const int64 TreasuryBefore = TreasuryTotal();
	const EDATerritoryResult Result = Map.Claim(KeyOf(Actor), Volume->GetTerritoryId(), GetNow(), Roster, GuildRules, TerritoryRules, &Events);
	PostTreasuryChange(TreasuryBefore, DAEconomyReasons::Territory, DAEconomyHolders::World);
	HandleEvents(Events);
	return Result;
}

EDATerritoryResult UDAGuildSubsystem::ReleaseTerritory(ADAPlayerState* Actor, ADATerritoryVolume* Volume)
{
	if (!Actor || !IsServerWorld())
	{
		return EDATerritoryResult::ServerError;
	}
	if (!IsValid(Volume) || Volume->GetTerritoryId().IsNone())
	{
		return EDATerritoryResult::UnknownTerritory;
	}
	FlushPendingTerritories();
	TArray<FDATerritoryEvent> Events;
	const int64 TreasuryBefore = TreasuryTotal();
	const EDATerritoryResult Result = Map.Release(KeyOf(Actor), Volume->GetTerritoryId(), GetNow(), Roster, GuildRules, &Events);
	PostTreasuryChange(TreasuryBefore, DAEconomyReasons::Territory, DAEconomyHolders::World);
	HandleEvents(Events);
	return Result;
}

EDATerritoryResult UDAGuildSubsystem::DeclareSiege(ADAPlayerState* Actor, ADATerritoryVolume* Volume)
{
	if (!Actor || !IsServerWorld())
	{
		return EDATerritoryResult::ServerError;
	}
	if (!IsValid(Volume) || Volume->GetTerritoryId().IsNone())
	{
		return EDATerritoryResult::UnknownTerritory;
	}
	FlushPendingTerritories();
	TArray<FDATerritoryEvent> Events;
	const int64 TreasuryBefore = TreasuryTotal();
	const EDATerritoryResult Result = Map.DeclareSiege(KeyOf(Actor), Volume->GetTerritoryId(), GetNow(), Roster, GuildRules, TerritoryRules,
		nullptr, &Events);
	PostTreasuryChange(TreasuryBefore, DAEconomyReasons::Territory, DAEconomyHolders::World);
	HandleEvents(Events);
	return Result;
}

EDATerritoryResult UDAGuildSubsystem::SetSiegeWindow(ADAPlayerState* Actor, ADATerritoryVolume* Volume, int32 HourOfWeek)
{
	if (!Actor || !IsServerWorld())
	{
		return EDATerritoryResult::ServerError;
	}
	if (!IsValid(Volume) || Volume->GetTerritoryId().IsNone())
	{
		return EDATerritoryResult::UnknownTerritory;
	}
	FlushPendingTerritories();
	TArray<FDATerritoryEvent> Events;
	const EDATerritoryResult Result = Map.SetSiegeWindow(KeyOf(Actor), Volume->GetTerritoryId(), HourOfWeek, GetNow(), Roster, GuildRules,
		TerritoryRules, &Events);
	HandleEvents(Events);
	return Result;
}

// ---- Clock ----

void UDAGuildSubsystem::TickGuilds()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const double WorldNow = World->GetTimeSeconds();
	const float Delta = static_cast<float>(FMath::Max(0.0, WorldNow - LastTickTime));
	LastTickTime = WorldNow;
	const int64 Now = GetNow();

	FlushPendingTerritories();
	Roster.Expire(Now);

	TArray<FDATerritoryEvent> Events;
	// Upkeep, siege refunds and siege outcomes move treasury coin in and out of the economy (Territory, in the journal).
	const int64 TreasuryBefore = TreasuryTotal();
	Map.Advance(Now, Roster, TerritoryRules, &Events);

	AttackersPresent.Reset();
	TArray<int64> Active;
	for (const auto& Pair : Map.Sieges)
	{
		if (Pair.Value.Phase == EDASiegePhase::Active)
		{
			Active.Add(Pair.Key);
		}
	}
	if (!Active.IsEmpty())
	{
		const TMap<FDAPlayerKey, ADAPlayerState*> Online = GatherOnlinePlayers();
		for (const int64 SiegeId : Active)
		{
			const FDASiege* Siege = Map.FindSiege(SiegeId);
			if (!Siege)
			{
				continue;
			}
			const TArray<FDASiegePresence> Presence = CountPresence(*Siege, Online);
			const FDAKeepRules& Keeps = FDAKeepRules::Get();
			const bool bAboutKeep = Keeps.bKeepsEnabled && !Keeps.bCapturePointsAlsoWin && KeepHooks.IsStanding && KeepHooks.IsStanding(Siege->TerritoryId);
			Map.StepSiege(SiegeId, Presence, Delta, Now, Roster, TerritoryRules, &Events, !bAboutKeep);
		}
	}
	PostTreasuryChange(TreasuryBefore, DAEconomyReasons::Territory, DAEconomyHolders::World);
	CollectTaxes(Now, Events);
	HandleEvents(Events);
	// Cheap when nothing changed (every setter compares first), and catches players who just logged in.
	RefreshViews();
}

int64 UDAGuildSubsystem::TreasuryTotal() const
{
	int64 Total = 0;
	for (const TPair<FDAGuildId, FDAGuild>& Pair : Roster.Guilds)
	{
		Total += Pair.Value.Treasury;
	}
	return Total;
}

void UDAGuildSubsystem::PostTreasuryChange(int64 TreasuryBefore, FName Reason, FName OtherSide) const
{
	const int64 Change = TreasuryTotal() - TreasuryBefore;
	if (Change == 0)
	{
		return;
	}
	if (UDAEconomySubsystem* Economy = UDAEconomySubsystem::Get(this))
	{
		Economy->PostCoinAs(Reason, DAEconomyHolders::GuildTreasuries, Change);
		Economy->PostCoinAs(Reason, OtherSide, -Change);
	}
}

void UDAGuildSubsystem::CollectTaxes(int64 Now, TArray<FDATerritoryEvent>& OutEvents)
{
	const int64 Period = Now / FMath::Max<int64>(60, TaxRules.IntervalSeconds);
	const bool bDue = LastTaxPeriod >= 0 && Period > LastTaxPeriod;
	LastTaxPeriod = Period;
	if (bDue && TaxRules.bTaxes && TaxSource)
	{
		// Town treasuries to guild treasuries: both sides posted here, since the town side lives in another module.
		const int64 TreasuryBefore = TreasuryTotal();
		FDATerritoryTax::Collect(*TaxSource, Map, Roster, TaxRules, &OutEvents);
		PostTreasuryChange(TreasuryBefore, DAEconomyReasons::TerritoryTax, DAEconomyHolders::TownTreasuries);
	}
}

TArray<FDASiegePresence> UDAGuildSubsystem::CountPresence(const FDASiege& Siege, const TMap<FDAPlayerKey, ADAPlayerState*>& Online)
{
	TArray<FDASiegePresence> Presence;
	Presence.SetNum(Siege.Objectives.Num());

	TArray<const ADASiegeObjective*> Points;
	Points.SetNumZeroed(Siege.Objectives.Num());
	for (const TWeakObjectPtr<ADASiegeObjective>& Weak : Objectives)
	{
		const ADASiegeObjective* Objective = Weak.Get();
		if (Objective && Objective->GetTerritoryId() == Siege.TerritoryId && Points.IsValidIndex(Objective->ObjectiveIndex))
		{
			Points[Objective->ObjectiveIndex] = Objective;
		}
	}
	if (Points.Contains(nullptr) && !WarnedMissingObjectives.Contains(Siege.Id))
	{
		WarnedMissingObjectives.Add(Siege.Id);
		UE_LOG(LogDAGameplay, Warning, TEXT("Guilds: siege %lld at %s is missing objective actors; those count as empty"), Siege.Id,
			*Siege.TerritoryId.ToString());
	}

	for (const auto& Pair : Online)
	{
		const EDASiegeSide Side = Map.GetSiegeSide(Siege, Pair.Key, Roster);
		if (Side == EDASiegeSide::None || !IsAlive(Pair.Value))
		{
			continue;
		}
		const FVector Location = Pair.Value->GetPawn()->GetActorLocation();
		if (Side == EDASiegeSide::Attacker && GetTerritoryIdAt(Location) == Siege.TerritoryId)
		{
			++AttackersPresent.FindOrAdd(Siege.TerritoryId);
		}
		for (int32 Index = 0; Index < Points.Num(); ++Index)
		{
			if (Points[Index] && Points[Index]->IsWithinRadius(Location))
			{
				int32& Count = Side == EDASiegeSide::Attacker ? Presence[Index].Attackers : Presence[Index].Defenders;
				++Count;
			}
		}
	}
	return Presence;
}

void UDAGuildSubsystem::HandleEvents(const TArray<FDATerritoryEvent>& Events)
{
	for (const FDATerritoryEvent& Event : Events)
	{
		// Upkeep and taxes come round for every holder; only the changes are worth a log line.
		if (Event.Type != EDATerritoryEventType::UpkeepPaid && Event.Type != EDATerritoryEventType::TaxCollected)
		{
			UE_LOG(LogDAGameplay, Log, TEXT("Territory %s: %s (guild %s, other %s, siege %lld, coins %lld)"), *Event.TerritoryId.ToString(),
				DAGuildSubsystemPrivate::EventName(Event.Type), *Event.Guild.ToString(), *Event.OtherGuild.ToString(), Event.SiegeId, Event.Coins);
		}
		if (Event.Type == EDATerritoryEventType::SiegeWonByAttackers || Event.Type == EDATerritoryEventType::SiegeWonByDefenders
			|| Event.Type == EDATerritoryEventType::SiegeCancelled)
		{
			WarnedMissingObjectives.Remove(Event.SiegeId);
		}
		OnTerritoryEventNative.Broadcast(Event);
	}
	if (!Events.IsEmpty())
	{
		RefreshViews();
	}
}

// ---- Replicated views ----

TMap<FDAPlayerKey, ADAPlayerState*> UDAGuildSubsystem::GatherOnlinePlayers()
{
	TMap<FDAPlayerKey, ADAPlayerState*> Online;
	const UWorld* World = GetWorld();
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	if (!GameState)
	{
		return Online;
	}
	for (APlayerState* PlayerState : GameState->PlayerArray)
	{
		ADAPlayerState* DAPlayerState = Cast<ADAPlayerState>(PlayerState);
		if (!IsValid(DAPlayerState) || DAPlayerState->IsInactive())
		{
			continue;
		}
		const FDAPlayerKey Key = KeyOf(DAPlayerState);
		if (Key.IsValid())
		{
			Online.Add(Key, DAPlayerState);
			LastKnownNames.Add(Key, DAPlayerState->GetPlayerName());
		}
	}
	return Online;
}

void UDAGuildSubsystem::RefreshViews()
{
	const int64 Now = GetNow();
	const TMap<FDAPlayerKey, ADAPlayerState*> Online = GatherOnlinePlayers();

	for (const auto& Pair : Online)
	{
		UDAGuildComponent* Component = Pair.Value->GetGuildComponent();
		if (!Component)
		{
			continue;
		}
		TArray<FDAGuildMemberView> MemberViews;
		TArray<FDAGuildInviteView> InviteViews;
		const FDAGuild* Guild = Roster.FindGuildOf(Pair.Key);
		EDAGuildRank Rank = EDAGuildRank::Recruit;
		if (Guild)
		{
			MemberViews.Reserve(Guild->Members.Num());
			for (const FDAGuildMember& Member : Guild->Members)
			{
				FDAGuildMemberView& View = MemberViews.AddDefaulted_GetRef();
				View.PlayerKey = Member.Player.ToString();
				const FString* Name = LastKnownNames.Find(Member.Player);
				View.DisplayName = Name ? *Name : FString();
				View.Rank = Member.Rank;
				View.bOnline = Online.Contains(Member.Player);
				if (Member.Player == Pair.Key)
				{
					Rank = Member.Rank;
				}
			}
		}
		for (const FDAGuildInvite& Invite : Roster.Invites)
		{
			const FDAGuild* Inviting = (Invite.Invitee == Pair.Key && Invite.ExpiresAt > Now) ? Roster.FindGuild(Invite.Guild) : nullptr;
			if (Inviting)
			{
				FDAGuildInviteView& View = InviteViews.AddDefaulted_GetRef();
				View.GuildId = Invite.Guild.Value;
				View.GuildName = Inviting->Name;
				View.GuildTag = Inviting->Tag;
				View.ExpiresAt = Invite.ExpiresAt;
			}
		}
		Component->SetServerState(Guild ? Guild->Id : FDAGuildId(), Guild ? Guild->Name : FString(), Guild ? Guild->Tag : FString(), Rank,
			MemberViews, InviteViews, Guild ? Guild->Treasury : 0);
	}

	for (const TWeakObjectPtr<ADATerritoryVolume>& Weak : TerritoryVolumes)
	{
		ADATerritoryVolume* Volume = Weak.Get();
		const FDATerritoryState* State = Volume ? Map.FindTerritory(Volume->GetTerritoryId()) : nullptr;
		if (!State)
		{
			continue;
		}
		const FDAGuild* Owner = Roster.FindGuild(State->Owner);
		const FDASiege* Siege = State->SiegeId != 0 ? Map.FindSiege(State->SiegeId) : nullptr;
		const FDAGuild* Attacker = Siege ? Roster.FindGuild(Siege->Attacker) : nullptr;
		Volume->SetServerStatus(Owner ? State->Owner : FDAGuildId(), Owner ? Owner->Tag : FString(), State->WindowHourOfWeek, Siege,
			Attacker ? Attacker->Tag : FString());
	}

	for (const TWeakObjectPtr<ADASiegeObjective>& Weak : Objectives)
	{
		ADASiegeObjective* Objective = Weak.Get();
		if (!Objective)
		{
			continue;
		}
		const FDASiege* Siege = Map.FindActiveSiegeAt(Objective->GetTerritoryId());
		if (Siege && Siege->Objectives.IsValidIndex(Objective->ObjectiveIndex))
		{
			const FDASiegeObjectiveState& State = Siege->Objectives[Objective->ObjectiveIndex];
			Objective->SetServerState(true, State.Progress, State.Holder);
		}
		else
		{
			Objective->SetServerState(false, 0.f, EDASiegeSide::None);
		}
	}
}

// ---- Dev tools ----

#if !UE_BUILD_SHIPPING

bool UDAGuildSubsystem::DevGrantTreasury(const FString& Tag, int64 Coins)
{
	const FDAGuild* Guild = Roster.FindGuildByTag(Tag);
	const int64 TreasuryBefore = TreasuryTotal();
	if (!Guild || Roster.AddToTreasury(Guild->Id, Coins) != EDAGuildResult::Ok)
	{
		return false;
	}
	PostTreasuryChange(TreasuryBefore, DAEconomyReasons::Admin, DAEconomyHolders::World);
	UE_LOG(LogDAGameplay, Warning, TEXT("Guilds: DEV granted %lld coins to [%s]"), Coins, *Guild->Tag);
	RefreshViews();
	return true;
}

void UDAGuildSubsystem::DevAdvanceClock(int64 Seconds)
{
	DevClockOffsetSeconds += FMath::Clamp<int64>(Seconds, 0, 30 * 24 * 3600);
	UE_LOG(LogDAGameplay, Warning, TEXT("Guilds: DEV clock is now %lld seconds ahead"), DevClockOffsetSeconds);
	TickGuilds();
}

void UDAGuildSubsystem::DevDump() const
{
	const int64 Now = GetNow();
	UE_LOG(LogDAGameplay, Log, TEXT("Guilds: now %lld (hour of week %d), %d guilds, %d territories, %d sieges"), Now,
		FDATerritoryMap::HourOfWeek(Now), Roster.Guilds.Num(), Map.Territories.Num(), Map.Sieges.Num());
	for (const auto& Pair : Roster.Guilds)
	{
		UE_LOG(LogDAGameplay, Log, TEXT("  %s [%s] %s: %d members, %lld coins"), *Pair.Key.ToString(), *Pair.Value.Tag, *Pair.Value.Name,
			Pair.Value.NumMembers(), Pair.Value.Treasury);
	}
	for (const auto& Pair : Map.Territories)
	{
		UE_LOG(LogDAGameplay, Log, TEXT("  %s: owner %s, protected until %lld, window hour %d, siege %lld"), *Pair.Key.ToString(),
			*Pair.Value.Owner.ToString(), Pair.Value.ProtectedUntil, Pair.Value.WindowHourOfWeek, Pair.Value.SiegeId);
	}
	for (const auto& Pair : Map.Sieges)
	{
		UE_LOG(LogDAGameplay, Log, TEXT("  siege %lld at %s: %s vs %s, phase %d, %lld to %lld"), Pair.Key, *Pair.Value.TerritoryId.ToString(),
			*Pair.Value.Attacker.ToString(), *Pair.Value.Defender.ToString(), static_cast<int32>(Pair.Value.Phase), Pair.Value.StartsAt,
			Pair.Value.EndsAt);
	}
}

namespace DAGuildSubsystemPrivate
{
	UDAGuildSubsystem* ServerSubsystem(UWorld* World)
	{
		if (!World || World->GetNetMode() == NM_Client)
		{
			UE_LOG(LogDAGameplay, Warning, TEXT("Guilds: run this on the server (dedicated server console or listen server)"));
			return nullptr;
		}
		return World->GetSubsystem<UDAGuildSubsystem>();
	}

	FAutoConsoleCommandWithWorld DumpCommand(TEXT("DA.Guild.Dump"), TEXT("Logs every guild, territory and siege on this server."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			if (const UDAGuildSubsystem* Guilds = ServerSubsystem(World))
			{
				Guilds->DevDump();
			}
		}));

	FAutoConsoleCommandWithWorldAndArgs GrantCommand(TEXT("DA.Guild.GrantTreasury"),
		TEXT("DA.Guild.GrantTreasury <TAG> <Coins>: dev only, adds coins to a guild treasury out of nothing."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UDAGuildSubsystem* Guilds = ServerSubsystem(World);
			const int64 Coins = Args.Num() >= 2 ? FCString::Atoi64(*Args[1]) : 0;
			if (Guilds && Coins > 0 && !Guilds->DevGrantTreasury(Args[0], Coins))
			{
				UE_LOG(LogDAGameplay, Warning, TEXT("Guilds: no guild with tag %s"), *Args[0]);
			}
		}));

	FAutoConsoleCommandWithWorldAndArgs ClockCommand(TEXT("DA.Guild.AdvanceClock"),
		TEXT("DA.Guild.AdvanceClock <Seconds>: dev only, moves the guild clock forward (reach a siege window without waiting)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UDAGuildSubsystem* Guilds = ServerSubsystem(World);
			if (Guilds && Args.Num() >= 1)
			{
				Guilds->DevAdvanceClock(FCString::Atoi64(*Args[0]));
			}
		}));
}

#endif // !UE_BUILD_SHIPPING

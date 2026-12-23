// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAKeepSubsystem.h"
#include "Combat/DACombatHit.h"
#include "DABuilding.h"
#include "DAPlayerBuildSubsystem.h"
#include "DAPlayerState.h"
#include "DAStructureLedger.h"
#include "DAStructureSettings.h"
#include "DAStructureSubsystem.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "Guilds/DAGuildSubsystem.h"
#include "Items/DAInventoryComponent.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Territory/DAKeepTypes.h"
#include "TimerManager.h"

namespace DAKeepSubsystemPrivate
{
	FDAPlayerKey GetKey(const ADAPlayerState& Player)
	{
		return FDAPlayerKey::FromPlayerState(&Player);
	}

	int64 GetSeconds(double Hours)
	{
		return FMath::RoundToInt64(FMath::Max(0.0, Hours) * 3600.0);
	}

	/** Flat distance from a point to the edge of a plot, 0 inside it. */
	double GetDistance(const FDAStructureRequest& Request, const FVector& Location)
	{
		const FVector Local = Request.Transform.InverseTransformPosition(Location);
		return FVector2D(FMath::Max(FMath::Abs(Local.X) - Request.PlotHalfExtent.X, 0.0), FMath::Max(FMath::Abs(Local.Y) - Request.PlotHalfExtent.Y, 0.0)).Size();
	}
}

UDAKeepSubsystem* UDAKeepSubsystem::GetServer(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDAKeepSubsystem>() : nullptr;
}

bool UDAKeepSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && World->GetNetMode() != NM_Client;
}

void UDAKeepSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	Structures = UDAStructureSubsystem::GetServer(this);
	Guilds = UDAGuildSubsystem::Get(this);
	if (!Structures.IsValid() || !Guilds.IsValid())
	{
		return;
	}
	ChangedHandle = Structures->OnStructureChanged.AddUObject(this, &UDAKeepSubsystem::HandleStructureChanged);

	TWeakObjectPtr<UDAKeepSubsystem> WeakThis(this);
	FDAKeepHooks Hooks;
	Hooks.CanClaimWith = [WeakThis](FName TerritoryId, const FDAGuildId& Guild)
	{
		const FDAStructureRecord* Keep = WeakThis.IsValid() ? WeakThis->FindKeep(TerritoryId) : nullptr;
		return Keep && IsOwnedBy(Keep->View, Guild) && Keep->View.State == EDAStructureState::Standing && FDAKeepRules::Get().FindTier(Keep->Parts.Num()) != nullptr;
	};
	Hooks.IsStanding = [WeakThis](FName TerritoryId)
	{
		const FDAStructureRecord* Keep = WeakThis.IsValid() ? WeakThis->FindKeep(TerritoryId) : nullptr;
		return Keep && Keep->View.State == EDAStructureState::Standing;
	};
	Guilds->SetKeepHooks(MoveTemp(Hooks));
	InWorld.GetTimerManager().SetTimer(ClockTimer, this, &UDAKeepSubsystem::Tick, 1.f, true);
}

void UDAKeepSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ClockTimer);
	}
	if (Structures.IsValid())
	{
		Structures->OnStructureChanged.Remove(ChangedHandle);
	}
	Super::Deinitialize();
}

bool UDAKeepSubsystem::IsKeep(const FDAStructureView& View)
{
	if (View.Request.OwnerKind != EDAStructureOwnerKind::Guild || View.Request.TerritoryId.IsNone())
	{
		return false;
	}
	const FDAPlotKind* Kind = GetDefault<UDAStructureSettings>()->Players.FindPlot(View.Request.Purpose);
	return Kind && Kind->bGuildKeep;
}

bool UDAKeepSubsystem::IsOwnedBy(const FDAStructureView& View, const FDAGuildId& Guild)
{
	return Guild.IsValid() && View.Request.OwnerKind == EDAStructureOwnerKind::Guild && View.Request.OwnerKey == Guild.ToString();
}

EDAKeepStep UDAKeepSubsystem::GetNextStep(const FDAStructureView& View, const FDAGuildId& LandOwner, int64 Now, const FDAKeepRules& Rules)
{
	const int64 Deadline = View.UpkeepPaidUntil;
	if (View.State == EDAStructureState::Ruined)
	{
		return Deadline == 0 ? EDAKeepStep::StartClock : (Now >= Deadline ? EDAKeepStep::Clear : EDAKeepStep::None);
	}
	if (LandOwner.IsValid())
	{
		if (!IsOwnedBy(View, LandOwner))
		{
			return EDAKeepStep::HandOver;
		}
		return Deadline != 0 ? EDAKeepStep::StopClock : EDAKeepStep::None;
	}
	if (Rules.HoursToClaim <= 0.0)
	{
		return Deadline != 0 ? EDAKeepStep::StopClock : EDAKeepStep::None;
	}
	return Deadline == 0 ? EDAKeepStep::StartClock : (Now >= Deadline ? EDAKeepStep::Fall : EDAKeepStep::None);
}

const FDAStructureRecord* UDAKeepSubsystem::FindKeep(FName TerritoryId) const
{
	if (Structures.IsValid() && !TerritoryId.IsNone())
	{
		for (const FDAStructureId& Id : Keeps)
		{
			const FDAStructureRecord* Record = Structures->GetLedger().Find(Id);
			if (Record && Record->View.Request.TerritoryId == TerritoryId && Record->View.State != EDAStructureState::Ruined)
			{
				return Record;
			}
		}
	}
	return nullptr;
}

bool UDAKeepSubsystem::IsUnderSiege(FName TerritoryId) const
{
	return Guilds.IsValid() && Guilds->GetTerritoryMap().FindActiveSiegeAt(TerritoryId) != nullptr;
}

bool UDAKeepSubsystem::IsTheirs(const ADAPlayerState& Player, const FDAStructureView& View) const
{
	return Guilds.IsValid() && IsKeep(View) && IsOwnedBy(View, Guilds->GetRoster().GetGuildOf(DAKeepSubsystemPrivate::GetKey(Player)));
}

EDABuildResult UDAKeepSubsystem::CheckStake(const ADAPlayerState& Player, const FDAPlotKind& Kind, FDAStructureRequest& InOutRequest) const
{
	if (!FDAKeepRules::Get().bKeepsEnabled || !Guilds.IsValid())
	{
		return EDABuildResult::Disabled;
	}
	if (!bLoaded || Guilds->WasSaveRefused())
	{
		return EDABuildResult::NotReady;
	}
	const FDAPlayerKey Key = DAKeepSubsystemPrivate::GetKey(Player);
	const FDAGuildRoster& Roster = Guilds->GetRoster();
	const FDAGuildId Guild = Roster.GetGuildOf(Key);
	if (!Guild.IsValid())
	{
		return EDABuildResult::NoGuild;
	}
	if (!Roster.HasRank(Key, Guild, Guilds->GetGuildRules().ClaimTerritoryRank))
	{
		return EDABuildResult::RankTooLow;
	}

	const FName TerritoryId = Guilds->GetTerritoryIdAt(InOutRequest.Transform.GetLocation());
	const FDATerritoryState* Territory = Guilds->GetTerritoryMap().FindTerritory(TerritoryId);
	if (!Territory)
	{
		return EDABuildResult::NotGuildLand;
	}
	for (const double SideX : { -1.0, 1.0 })
	{
		for (const double SideY : { -1.0, 1.0 })
		{
			const FVector Corner = InOutRequest.Transform.TransformPosition(FVector(SideX * Kind.HalfExtent.X, SideY * Kind.HalfExtent.Y, 0.0));
			if (Guilds->GetTerritoryIdAt(Corner) != TerritoryId)
			{
				return EDABuildResult::NotGuildLand;
			}
		}
	}
	// The claim would be refused later, after all the work.
	if (Territory->Definition.ZoneTier == EDAZoneRiskTier::Safe && !Guilds->GetTerritoryRules().bAllowSafeZoneClaims)
	{
		return EDABuildResult::WrongZone;
	}
	if (Territory->Owner.IsValid() && Territory->Owner != Guild)
	{
		return EDABuildResult::OthersRegion;
	}
	if (FindKeep(TerritoryId))
	{
		return EDABuildResult::HasKeep;
	}
	if (IsUnderSiege(TerritoryId))
	{
		return EDABuildResult::UnderSiege;
	}
	int32 Held = 0;
	for (const FDAStructureId& Id : Keeps)
	{
		const FDAStructureRecord* Record = Structures->GetLedger().Find(Id);
		Held += Record && Record->View.State != EDAStructureState::Ruined && IsOwnedBy(Record->View, Guild) ? 1 : 0;
	}
	if (Held >= Kind.MaxPerPlayer)
	{
		return EDABuildResult::TooManyPlots;
	}
	InOutRequest.OwnerKind = EDAStructureOwnerKind::Guild;
	InOutRequest.OwnerKey = Guild.ToString();
	InOutRequest.TerritoryId = TerritoryId;
	return EDABuildResult::Ok;
}

EDABuildResult UDAKeepSubsystem::CheckChange(const ADAPlayerState& Player, const FDAStructureRecord& Keep, bool bTakeDown) const
{
	const FDAKeepRules& Rules = FDAKeepRules::Get();
	if (!Rules.bKeepsEnabled || !Guilds.IsValid())
	{
		return EDABuildResult::Disabled;
	}
	const FDAPlayerKey Key = DAKeepSubsystemPrivate::GetKey(Player);
	const FDAGuildRoster& Roster = Guilds->GetRoster();
	if (!Roster.HasRank(Key, Roster.GetGuildOf(Key), Rules.BuildRank))
	{
		return EDABuildResult::RankTooLow;
	}
	const FName TerritoryId = Keep.View.Request.TerritoryId;
	if (Rules.bNoBuildingDuringSiege && IsUnderSiege(TerritoryId))
	{
		return EDABuildResult::UnderSiege;
	}
	// Otherwise a guild could hold land with nothing on it that a siege can break.
	if (bTakeDown && Guilds->GetTerritoryMap().GetOwner(TerritoryId).IsValid() && !Rules.FindTier(Keep.Parts.Num() - 1))
	{
		return EDABuildResult::KeepNeeded;
	}
	return EDABuildResult::Ok;
}

EDABuildResult UDAKeepSubsystem::CheckGiveUp(const ADAPlayerState& Player) const
{
	if (!Guilds.IsValid())
	{
		return EDABuildResult::Disabled;
	}
	const FDAPlayerKey Key = DAKeepSubsystemPrivate::GetKey(Player);
	const FDAGuildRoster& Roster = Guilds->GetRoster();
	return Roster.HasRank(Key, Roster.GetGuildOf(Key), Guilds->GetGuildRules().ClaimTerritoryRank) ? EDABuildResult::Ok : EDABuildResult::RankTooLow;
}

EDABuildResult UDAKeepSubsystem::Repair(ADAPlayerState& Player, FDAStructureId Id)
{
	const FDAKeepRules& Rules = FDAKeepRules::Get();
	const FDAStructureRecord* Record = Structures.IsValid() ? Structures->GetLedger().Find(Id) : nullptr;
	const APawn* Pawn = Player.GetPawn();
	const UWorld* World = GetWorld();
	if (!Rules.bKeepsEnabled || !Record || !Pawn || !World)
	{
		return EDABuildResult::Disabled;
	}
	if (Record->View.State != EDAStructureState::Standing || Record->View.Integrity >= 100.f)
	{
		return EDABuildResult::NothingToRepair;
	}
	if (DAKeepSubsystemPrivate::GetDistance(Record->View.Request, Pawn->GetActorLocation()) > Rules.RepairReach)
	{
		return EDABuildResult::TooFar;
	}
	const float Health = Rules.RepairHealth * (IsUnderSiege(Record->View.Request.TerritoryId) ? Rules.SiegeRepairMultiplier : 1.f);
	if (Health <= 0.f)
	{
		return EDABuildResult::UnderSiege;
	}
	const double Now = World->GetTimeSeconds();
	for (auto It = LastRepairs.CreateIterator(); It; ++It)
	{
		if (Now - It.Value() >= Rules.RepairSeconds)
		{
			It.RemoveCurrent();
		}
	}
	const FString Key = DAKeepSubsystemPrivate::GetKey(Player).ToString();
	if (LastRepairs.Contains(Key))
	{
		return EDABuildResult::RepairTooSoon;
	}

	UDAInventoryComponent* Bags = Player.GetInventoryComponent();
	const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this);
	if (!Bags || !Catalog)
	{
		return EDABuildResult::NotReady;
	}
	// Worked out on a copy, so nothing is taken unless the repair counts.
	FDAInventory Updated = Bags->GetInventory();
	if (Rules.RepairMaterials.Num() > 0 && Updated.Exchange(*Catalog, Rules.RepairMaterials, {}) != EDAInventoryResult::Success)
	{
		return EDABuildResult::NotEnoughMaterials;
	}
	const float Share = 100.f * Health / Rules.GetMaxHealth(Record->Parts.Num());
	if (Structures->ChangeIntegrity(Id, Share, TEXT("KeepRepair")) != EDAStructureResult::Ok)
	{
		return EDABuildResult::Refused;
	}
	if (Rules.RepairMaterials.Num() > 0)
	{
		Bags->CommitServerInventory(Updated);
	}
	LastRepairs.Add(Key, Now);
	return EDABuildResult::Ok;
}

bool UDAKeepSubsystem::TakeHit(FDAStructureId Id, const AActor* Attacker, const FDACombatHit& Hit)
{
	const FDAKeepRules& Rules = FDAKeepRules::Get();
	const APawn* Pawn = Cast<APawn>(Attacker);
	const ADAPlayerState* Player = Pawn ? Pawn->GetPlayerState<ADAPlayerState>() : nullptr;
	const FDAStructureRecord* Record = Structures.IsValid() && Player ? Structures->GetLedger().Find(Id) : nullptr;
	if (!Rules.bKeepsEnabled || !Guilds.IsValid() || !Record || Record->View.State != EDAStructureState::Standing || !IsKeep(Record->View))
	{
		return false;
	}
	const FName TerritoryId = Record->View.Request.TerritoryId;
	const FDASiege* Siege = Guilds->GetTerritoryMap().FindActiveSiegeAt(TerritoryId);
	if (!Siege || Guilds->GetSideInSiege(DAKeepSubsystemPrivate::GetKey(*Player), TerritoryId) != EDASiegeSide::Attacker
		|| Guilds->GetAttackersPresent(TerritoryId) < Rules.MinAttackers)
	{
		return false;
	}
	const float Share = 100.f * Rules.GetDamage(Hit.Damage, Hit.DamageType, Hit.bHeavy) / Rules.GetMaxHealth(Record->Parts.Num());
	if (Share <= 0.f)
	{
		return false;
	}
	if (Record->View.Integrity - Share > 0.f)
	{
		return Structures->ChangeIntegrity(Id, -Share, TEXT("Siege")) == EDAStructureResult::Ok;
	}

	// The last blow. The record never reaches 0, because that would make it a ruin instead of a prize.
	const FDAGuildId Winner = Siege->Attacker;
	const FString Loser = Record->View.Request.OwnerKey;
	const float Mend = FMath::Clamp(Rules.CapturedHealthPercent, 1.f, 100.f) - Record->View.Integrity;
	if (Guilds->BreakKeep(TerritoryId) != EDATerritoryResult::Ok)
	{
		return false;
	}
	if (Mend > 0.f)
	{
		Structures->ChangeIntegrity(Id, Mend, TEXT("KeepCaptured"));
	}
	// Theirs even if they hold too much land to take the region too: it then has the usual time to be claimed.
	Structures->SetOwner(Id, EDAStructureOwnerKind::Guild, Winner.ToString());
	UE_LOG(LogDABuilding, Log, TEXT("Keep %lld of %s fell: %s took it from %s."), Id.Value, *TerritoryId.ToString(), *Winner.ToString(), *Loser);
	Announce(Loser);
	Announce(Winner.ToString());
	ShowHealth();
	return true;
}

void UDAKeepSubsystem::LoadKeeps()
{
	if (bLoaded || !Structures->IsReady())
	{
		return;
	}
	bLoaded = true;
	TArray<const FDAStructureRecord*> Records;
	Structures->GetLedger().GetAll(Records);
	Keeps.Reset();
	for (const FDAStructureRecord* Record : Records)
	{
		if (IsKeep(Record->View))
		{
			Keeps.Add(Record->View.Id);
		}
	}
}

void UDAKeepSubsystem::HandleStructureChanged(const FDAStructureView& View, EDAStructureState OldState)
{
	// Ids only grow, so a new one belongs at the end.
	if (bLoaded && IsKeep(View) && !Keeps.Contains(View.Id))
	{
		Keeps.Add(View.Id);
		Announce(View.Request.OwnerKey);
	}
	else if (View.State != OldState && IsKeep(View))
	{
		Announce(View.Request.OwnerKey);
	}
}

void UDAKeepSubsystem::Announce(const FString& OwnerKey) const
{
	if (UDAPlayerBuildSubsystem* Building = UDAPlayerBuildSubsystem::GetServer(this))
	{
		Building->RefreshGuildPlots(OwnerKey);
	}
}

void UDAKeepSubsystem::Tick()
{
	if (!Structures.IsValid() || !Guilds.IsValid())
	{
		return;
	}
	LoadKeeps();
	if (!bLoaded)
	{
		return;
	}
	// Without the guild save nobody owns anything, and every Keep would fall in.
	if (FDAKeepRules::Get().bKeepsEnabled && !Guilds->WasSaveRefused())
	{
		const int64 Now = Guilds->GetNow();
		// Copied, because settling changes both lists.
		const TArray<FDAStructureId> Ids = Keeps;
		for (const FDAStructureId& Id : Ids)
		{
			FDAStructureView View;
			if (!Structures->Find(Id, View))
			{
				Keeps.Remove(Id);
			}
			// A region that is not on this map says nothing about who owns it.
			else if (const FDATerritoryState* Territory = Guilds->GetTerritoryMap().FindTerritory(View.Request.TerritoryId))
			{
				Settle(View, Territory->Owner, Now);
			}
		}
	}
	ShowHealth();
	WatchMembers();
}

void UDAKeepSubsystem::Settle(const FDAStructureView& View, const FDAGuildId& LandOwner, int64 Now)
{
	using namespace DAKeepSubsystemPrivate;
	const FDAKeepRules& Rules = FDAKeepRules::Get();
	const EDAKeepStep Step = GetNextStep(View, LandOwner, Now, Rules);
	switch (Step)
	{
	case EDAKeepStep::None:
		return;
	case EDAKeepStep::HandOver:
		Structures->SetOwner(View.Id, EDAStructureOwnerKind::Guild, LandOwner.ToString());
		Announce(LandOwner.ToString());
		break;
	case EDAKeepStep::StartClock:
		Structures->SetUpkeepPaidUntil(View.Id, Now + GetSeconds(View.State == EDAStructureState::Ruined ? Rules.RuinHours : Rules.HoursToClaim));
		break;
	case EDAKeepStep::StopClock:
		Structures->SetUpkeepPaidUntil(View.Id, 0);
		break;
	case EDAKeepStep::Fall:
		UE_LOG(LogDABuilding, Log, TEXT("Keep %lld of %s fell in: nobody claimed the region."), View.Id.Value, *View.Request.TerritoryId.ToString());
		if (View.State == EDAStructureState::Staked)
		{
			Structures->ClearStructure(View.Id);
			break;
		}
		// The deadline first: the old one has passed, and would clear the ruin at once.
		Structures->SetUpkeepPaidUntil(View.Id, Now + GetSeconds(Rules.RuinHours));
		if (View.State != EDAStructureState::Derelict)
		{
			Structures->SetState(View.Id, EDAStructureState::Derelict);
		}
		Structures->SetState(View.Id, EDAStructureState::Ruined);
		break;
	case EDAKeepStep::Clear:
		Structures->ClearStructure(View.Id);
		break;
	}
	Announce(View.Request.OwnerKey);
}

void UDAKeepSubsystem::ShowHealth()
{
	const FDAKeepRules& Rules = FDAKeepRules::Get();
	TMap<FName, FIntPoint> Health;
	for (const FDAStructureId& Id : Keeps)
	{
		const FDAStructureRecord* Record = Structures->GetLedger().Find(Id);
		if (Rules.bKeepsEnabled && Record && Record->View.State == EDAStructureState::Standing)
		{
			const float Full = Rules.GetMaxHealth(Record->Parts.Num());
			Health.Add(Record->View.Request.TerritoryId, FIntPoint(FMath::Max(1, FMath::RoundToInt32(Full * Record->View.Integrity / 100.f)), FMath::RoundToInt32(Full)));
		}
	}
	Guilds->ShowKeeps(Health);
}

void UDAKeepSubsystem::WatchMembers()
{
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	UDAPlayerBuildSubsystem* Building = UDAPlayerBuildSubsystem::GetServer(this);
	if (!GameState || !Building)
	{
		return;
	}
	for (auto It = KnownGuilds.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			It.RemoveCurrent();
		}
	}
	for (APlayerState* PlayerState : GameState->PlayerArray)
	{
		ADAPlayerState* Player = Cast<ADAPlayerState>(PlayerState);
		if (!Player)
		{
			continue;
		}
		const FDAGuildId Guild = Guilds->GetRoster().GetGuildOf(DAKeepSubsystemPrivate::GetKey(*Player));
		FDAGuildId& Known = KnownGuilds.FindOrAdd(Player);
		if (Known != Guild)
		{
			Known = Guild;
			Building->RefreshPlots(*Player);
		}
	}
}

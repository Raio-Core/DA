// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Battles/DABattleSubsystem.h"
#include "Performance/DAServerStats.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Battles/DABattleSoldier.h"
#include "Battles/DAWarBanner.h"
#include "DAGameplayTags.h"
#include "DALivelihoodPersistence.h"
#include "DALivelihoodSettings.h"
#include "DALivelihoodTime.h"
#include "DALivelihoods.h"
#include "DANpcArchetypePresets.h"
#include "DANpcSimulationSubsystem.h"
#include "DAPlayerState.h"
#include "Boss/DABossDefinition.h"
#include "Enemies/DAEnemyCharacter.h"
#include "Enemies/DAEnemyDefinition.h"
#include "Enemies/DAEnemyPresets.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"
#include "Hire/DAHireSubsystem.h"
#include "Infamy/DAInfamySubsystem.h"
#include "Persistence/DAPersistenceSubsystem.h"
#include "Renown/DARenownSettings.h"
#include "Renown/DATownGuard.h"
#include "Settlements/DASettlement.h"
#include "TimerManager.h"

DECLARE_CYCLE_STAT(TEXT("Battles: pass"), STAT_DABattlePass, STATGROUP_DAServer);

namespace
{
	const FName SoldierRole(TEXT("Soldier"));

	bool IsLivePawn(const APawn* Pawn)
	{
		const UAbilitySystemComponent* ASC = Pawn ? UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Pawn) : nullptr;
		return ASC && !ASC->HasMatchingGameplayTag(DAGameplayTags::State_Dead);
	}

	/** DA.Battle.Muster Faction_EmberCrown Faction_SteppeHosts — start a battle now (server, for testing). */
	FAutoConsoleCommandWithWorldAndArgs MusterCommand(
		TEXT("DA.Battle.Muster"),
		TEXT("DA.Battle.Muster <AttackerFaction> <DefenderFaction>: field both war parties now (server only)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UDABattleSubsystem* Battles = World ? World->GetSubsystem<UDABattleSubsystem>() : nullptr;
			if (!Battles || Args.Num() < 2)
			{
				UE_LOG(LogDALivelihoods, Warning, TEXT("DA.Battle.Muster needs two faction IDs and a server world"));
				return;
			}
			const int64 Id = Battles->MusterBattle(FName(*Args[0]), FName(*Args[1]));
			UE_LOG(LogDALivelihoods, Log, TEXT("DA.Battle.Muster: %s"), Id ? *FString::Printf(TEXT("battle %lld"), Id) : TEXT("could not field both sides"));
		}));
}

UDABattleSubsystem* UDABattleSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDABattleSubsystem>() : nullptr;
}

bool UDABattleSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && World->GetNetMode() != NM_Client;
}

const FDABattleRules& UDABattleSubsystem::GetRules() const
{
	return BattleRules;
}

void UDABattleSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	const UDALivelihoodSettings* LivelihoodSettings = GetDefault<UDALivelihoodSettings>();
	BattleRules = LivelihoodSettings->Battle;
	BattleRules.Wars = LivelihoodSettings->FactionWars;
	Ledger.StandingCurve = UDARenownSettings::Get()->RenownCurve;
	SeedInfluenceFromSettlements();

	// Standing, influence and the war schedule are saved with the world checkpoint. Battles in progress are not:
	// a restart ends them with no result, and their soldiers are home again, alive.
	if (UDAPersistenceSubsystem* Persistence = UDAPersistenceSubsystem::GetServer(this))
	{
		TWeakObjectPtr<UDABattleSubsystem> WeakThis(this);
		Persistence->RegisterWorldSection(DALivelihoodPersistence::FactionSectionId, DALivelihoodPersistence::FactionSectionVersion,
			[WeakThis](TArray<uint8>& OutData)
			{
				const UDABattleSubsystem* Self = WeakThis.Get();
				if (!Self)
				{
					return false;
				}
				DALivelihoodPersistence::WriteFactions(Self->Ledger, Self->NextBattleWorldHours, OutData);
				return true;
			},
			[WeakThis](uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError)
			{
				UDABattleSubsystem* Self = WeakThis.Get();
				if (!Self || !DALivelihoodPersistence::ReadFactions(SavedVersion, Data, Self->Ledger, Self->NextBattleWorldHours, OutError))
				{
					return false;
				}
				// Settlements placed since the save start with their base influence.
				Self->SeedInfluenceFromSettlements();
				return true;
			});
	}

	// Kills outside battles still earn standing (outlaws, deserters, Rootrot), so listen even with battles off.
	KilledHandle = ADAEnemyCharacter::OnEnemyKilledNative.AddUObject(this, &UDABattleSubsystem::HandleEnemyKilled);
	if (UDAInfamySubsystem* Infamy = UDAInfamySubsystem::Get(this))
	{
		CrimeKnownHandle = Infamy->OnCrimeKnownNative.AddUObject(this, &UDABattleSubsystem::HandleCrimeKnown);
		SentenceEndedHandle = Infamy->OnSentenceEndedNative.AddUObject(this, &UDABattleSubsystem::HandleSentenceEnded);
	}
	const UDALivelihoodSettings* Settings = GetDefault<UDALivelihoodSettings>();
	if (!Settings->bBattlesEnabled)
	{
		return;
	}
	InWorld.GetTimerManager().SetTimer(TickTimer, this, &UDABattleSubsystem::Tick, FMath::Max(0.5f, Settings->BattleCheckSeconds), true);
}

void UDABattleSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(TickTimer);
	}
	ADAEnemyCharacter::OnEnemyKilledNative.Remove(KilledHandle);
	if (UDAInfamySubsystem* Infamy = UDAInfamySubsystem::Get(this))
	{
		Infamy->OnCrimeKnownNative.Remove(CrimeKnownHandle);
		Infamy->OnSentenceEndedNative.Remove(SentenceEndedHandle);
	}
	Super::Deinitialize();
}

void UDABattleSubsystem::SeedInfluenceFromSettlements()
{
	const float Base = GetDefault<UDALivelihoodSettings>()->SettlementBaseInfluence;
	for (TActorIterator<ADASettlement> It(GetWorld()); It; ++It)
	{
		if (Ledger.GetInfluence(It->GetRegion(), It->GetFactionId()) <= 0.f)
		{
			Ledger.AddInfluence(It->GetRegion(), It->GetFactionId(), Base);
		}
	}
}

FString UDABattleSubsystem::FrontKey(FName A, FName B)
{
	return A.LexicalLess(B) ? A.ToString() + TEXT("|") + B.ToString() : B.ToString() + TEXT("|") + A.ToString();
}

UDABattleSubsystem::FActiveBattle* UDABattleSubsystem::FindActive(int64 BattleId)
{
	return Active.FindByPredicate([BattleId](const FActiveBattle& A) { return A.Battle.BattleId == BattleId; });
}

const UDABattleSubsystem::FActiveBattle* UDABattleSubsystem::FindActive(int64 BattleId) const
{
	return Active.FindByPredicate([BattleId](const FActiveBattle& A) { return A.Battle.BattleId == BattleId; });
}

bool UDABattleSubsystem::IsInAnyBattle(FDANpcId Npc) const
{
	for (const FActiveBattle& Entry : Active)
	{
		if (Entry.Battle.Phase != EDABattlePhase::Over)
		{
			for (const FDABattleSide& Side : Entry.Battle.Sides)
			{
				if (Side.Fighters.Contains(Npc))
				{
					return true;
				}
			}
		}
	}
	return false;
}

bool UDABattleSubsystem::IsFrontBusy(FName A, FName B) const
{
	for (const FActiveBattle& Entry : Active)
	{
		const FDABattle& Battle = Entry.Battle;
		if (Battle.Phase != EDABattlePhase::Over && Battle.Sides.Num() == 2
			&& FrontKey(Battle.Sides[0].FactionId, Battle.Sides[1].FactionId) == FrontKey(A, B))
		{
			return true;
		}
	}
	return false;
}

TArray<FDANpcId> UDABattleSubsystem::FieldSoldiers(FName FactionId, int32 Max) const
{
	TArray<FDANpcId> Soldiers;
	const UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	const UDAHireSubsystem* Hire = UDAHireSubsystem::Get(this);
	if (!Sim)
	{
		return Soldiers;
	}
	for (const FDANpcRecord& Npc : Sim->GetSimulation().GetNpcs())
	{
		if (Soldiers.Num() >= Max)
		{
			break;
		}
		// A hired soldier answers to their employer, not the muster.
		if (Npc.IsAlive() && Npc.FactionId == FactionId && DANpcArchetypePresets::GetRole(Npc.ArchetypeId) == SoldierRole
			&& !(Hire && Hire->IsHired(Npc.Id)) && !IsInAnyBattle(Npc.Id))
		{
			Soldiers.Add(Npc.Id);
		}
	}
	return Soldiers;
}

int64 UDABattleSubsystem::MusterBattle(FName AttackerFaction, FName DefenderFaction)
{
	const FDABattleRules& Rules = GetRules();
	UWorld* World = GetWorld();
	const UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	if (!World || !Sim || !Sim->IsSimulationRunning() || !Rules.AreAtWar(AttackerFaction, DefenderFaction) || IsFrontBusy(AttackerFaction, DefenderFaction))
	{
		return 0;
	}

	// The defenders hold a settlement; the attackers come from theirs if it is on this map, otherwise from afar.
	const ADASettlement* Held = nullptr;
	const ADASettlement* From = nullptr;
	for (TActorIterator<ADASettlement> It(World); It; ++It)
	{
		if (!Held && It->GetFactionId() == DefenderFaction)
		{
			Held = *It;
		}
		if (!From && It->GetFactionId() == AttackerFaction)
		{
			From = *It;
		}
	}
	if (!Held)
	{
		return 0;
	}
	TArray<FDANpcId> Attackers = FieldSoldiers(AttackerFaction, Rules.MaxSoldiersPerSide);
	TArray<FDANpcId> Defenders = FieldSoldiers(DefenderFaction, Rules.MaxSoldiersPerSide);
	if (Attackers.Num() < Rules.MinSoldiersPerSide || Defenders.Num() < Rules.MinSoldiersPerSide)
	{
		UE_LOG(LogDALivelihoods, Verbose, TEXT("No battle %s -> %s: %d vs %d soldiers"), *AttackerFaction.ToString(), *DefenderFaction.ToString(), Attackers.Num(), Defenders.Num());
		return 0;
	}

	FActiveBattle& Entry = Active.AddDefaulted_GetRef();
	FDABattle& Battle = Entry.Battle;
	Battle.BattleId = NextBattleId++;
	Battle.Region = Held->GetRegion();
	Battle.Seed = static_cast<int32>(HashCombine(GetTypeHash(Battle.BattleId), GetTypeHash(Battle.Region)));
	Entry.Random.Initialize(Battle.Seed);

	FVector Dir = From ? (From->GetActorLocation() - Held->GetActorLocation()).GetSafeNormal2D() : FVector::ZeroVector;
	if (Dir.IsNearlyZero())
	{
		const float Angle = Entry.Random.FRandRange(0.f, UE_TWO_PI);
		Dir = FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
	}
	// Met at the edge of the fields, not in the market square.
	Battle.Location = Held->GetActorLocation() + Dir * (Held->GetRadius() * 1.3f);

	Battle.Sides.SetNum(2);
	Battle.Sides[0].FactionId = AttackerFaction;
	Battle.Sides[0].Fighters = MoveTemp(Attackers);
	Battle.Sides[1].FactionId = DefenderFaction;
	Battle.Sides[1].Fighters = MoveTemp(Defenders);
	Battle.Phase = EDABattlePhase::Mustering;
	Entry.NextStepRealTime = World->GetTimeSeconds() + Rules.MusterSeconds;

	const UDALivelihoodSettings* Settings = GetDefault<UDALivelihoodSettings>();
	UClass* BannerClass = Settings->BannerClass.IsNull() ? ADAWarBanner::StaticClass() : Settings->BannerClass.LoadSynchronous();
	if (!BannerClass)
	{
		BannerClass = ADAWarBanner::StaticClass();
	}
	for (int32 Side = 0; Side < 2; ++Side)
	{
		// Attackers' banner on their side of the field, defenders' on the settlement side.
		const FVector Where = Battle.Location + Dir * (Side == 0 ? 500.f : -500.f);
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ADAWarBanner* Banner = World->SpawnActor<ADAWarBanner>(BannerClass, FTransform(Dir.Rotation(), Where), Params);
		if (Banner)
		{
			Banner->SetSide(Battle.BattleId, Side, Battle.Sides[Side].FactionId);
		}
		Entry.Banners[Side] = Banner;
	}
	UpdateBanners(Entry);
	UE_LOG(LogDALivelihoods, Log, TEXT("Battle %lld mustering at %s: %s (%d) attack %s (%d)"), Battle.BattleId, *Battle.Region.ToString(),
		*AttackerFaction.ToString(), Battle.Sides[0].Fighters.Num(), *DefenderFaction.ToString(), Battle.Sides[1].Fighters.Num());
	return Battle.BattleId;
}

void UDABattleSubsystem::Tick()
{
	DA_SERVER_SCOPE(STAT_DABattlePass, BattlePass);
	UWorld* World = GetWorld();
	const UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	if (!World || !Sim || !Sim->IsSimulationRunning())
	{
		return;
	}
	const FDABattleRules& Rules = GetRules();
	const double NowHours = DALivelihoodTime::GetWorldHours(this);
	for (const FDAFactionWar& War : Rules.Wars)
	{
		const FString Key = FrontKey(War.A, War.B);
		double* Next = NextBattleWorldHours.Find(Key);
		if (!Next)
		{
			NextBattleWorldHours.Add(Key, NowHours + Rules.FirstBattleWorldHours);
			continue;
		}
		if (NowHours < *Next)
		{
			continue;
		}
		*Next = NowHours + Rules.BattleIntervalWorldHours;
		// Fronts swing: who attacks alternates with the interval, and if one side has no settlement here the other attacks.
		const bool bAFirst = (FMath::FloorToInt64(NowHours / FMath::Max(0.1f, Rules.BattleIntervalWorldHours)) % 2) == 0;
		const FName First = bAFirst ? War.A : War.B;
		const FName Second = bAFirst ? War.B : War.A;
		if (MusterBattle(First, Second) == 0)
		{
			MusterBattle(Second, First);
		}
	}

	const double NowReal = World->GetTimeSeconds();
	for (FActiveBattle& Entry : Active)
	{
		StepBattle(Entry, NowReal);
	}
	Active.RemoveAll([NowReal](const FActiveBattle& Entry) { return Entry.RemoveAtRealTime > 0.0 && NowReal >= Entry.RemoveAtRealTime; });
}

void UDABattleSubsystem::UpdatePresence(FActiveBattle& Entry) const
{
	const AGameStateBase* GameState = GetWorld() ? GetWorld()->GetGameState() : nullptr;
	const float Radius = GetRules().FieldRadiusCm;
	for (FDABattleSide& Side : Entry.Battle.Sides)
	{
		Side.PlayersPresent = 0;
		if (!GameState)
		{
			continue;
		}
		for (const APlayerState* PlayerState : GameState->PlayerArray)
		{
			const APawn* Pawn = PlayerState ? PlayerState->GetPawn() : nullptr;
			if (Pawn && Side.Players.Contains(DALivelihoodKeys::PlayerKey(PlayerState)) && IsLivePawn(Pawn)
				&& FVector::Dist2D(Pawn->GetActorLocation(), Entry.Battle.Location) <= Radius)
			{
				++Side.PlayersPresent;
			}
		}
	}
}

void UDABattleSubsystem::UpdateBanners(FActiveBattle& Entry) const
{
	const FDABattle& Battle = Entry.Battle;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (ADAWarBanner* Banner = Entry.Banners[Side].Get())
		{
			const FDABattleSide& Own = Battle.Sides[Side];
			const FDABattleSide& Other = Battle.Sides[1 - Side];
			Banner->SetStatus(Battle.Phase, Own.Fighters.Num() + Own.Players.Num(), Other.Fighters.Num() + Other.Players.Num(), Battle.Winner);
		}
	}
}

void UDABattleSubsystem::StepBattle(FActiveBattle& Entry, double NowReal)
{
	FDABattle& Battle = Entry.Battle;
	if (Battle.Phase == EDABattlePhase::Over || NowReal < Entry.NextStepRealTime)
	{
		return;
	}
	const FDABattleRules& Rules = GetRules();
	UpdatePresence(Entry);

	if (Battle.Phase == EDABattlePhase::Mustering)
	{
		FDABattleLogic::BeginFighting(Battle, Rules);
		Entry.NextStepRealTime = NowReal + Rules.RoundSeconds;
		UpdateBanners(Entry);
		UE_LOG(LogDALivelihoods, Log, TEXT("Battle %lld: the lines close (%.0f vs %.0f strength)"), Battle.BattleId,
			FDABattleLogic::Strength(Battle.Sides[0], Rules), FDABattleLogic::Strength(Battle.Sides[1], Rules));
		return;
	}

	TSet<FDANpcId> Protected;
	TMap<FDANpcId, int32> SideOf;
	for (const TPair<FDANpcId, TWeakObjectPtr<ADABattleSoldier>>& Pair : Entry.Acted)
	{
		if (Pair.Value.IsValid())
		{
			Protected.Add(Pair.Key);
		}
	}
	for (int32 Side = 0; Side < 2; ++Side)
	{
		for (const FDANpcId Id : Battle.Sides[Side].Fighters)
		{
			SideOf.Add(Id, Side);
		}
	}
	TArray<FDANpcId> Dead;
	FDABattleLogic::ResolveRound(Battle, Rules, Entry.Random, Protected, Dead);
	for (const FDANpcId Id : Dead)
	{
		// Credit a soldier still standing on the other side, so witnesses and kin remember a name.
		const int32* Side = SideOf.Find(Id);
		const TArray<FDANpcId>& Foes = Side ? Battle.Sides[1 - *Side].Fighters : TArray<FDANpcId>();
		const FDAPersonRef Killer = Foes.Num() > 0 ? FDAPersonRef::FromNpc(Foes[Entry.Random.RandHelper(Foes.Num())]) : FDAPersonRef();
		KillFighter(Entry, Id, Killer);
	}

	Battle.Winner = FDABattleLogic::CheckWinner(Battle, Rules);
	if (Battle.Winner >= 0)
	{
		FinishBattle(Entry);
	}
	else
	{
		Entry.NextStepRealTime = NowReal + Rules.RoundSeconds;
	}
	UpdateBanners(Entry);
}

void UDABattleSubsystem::KillFighter(FActiveBattle& Entry, FDANpcId Npc, const FDAPersonRef& Killer)
{
	if (TWeakObjectPtr<ADABattleSoldier>* Body = Entry.Acted.Find(Npc))
	{
		if (ADABattleSoldier* Soldier = Body->Get(); Soldier && !Soldier->IsActorBeingDestroyed())
		{
			Soldier->Destroy(); // Fell somewhere in the press; the dice took them, not a player's blade.
		}
		Entry.Acted.Remove(Npc);
	}
	UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	if (!Sim)
	{
		return;
	}
	if (Killer.IsValid())
	{
		Sim->KillNpcBy(Npc, Killer, Entry.Battle.Location);
	}
	else
	{
		Sim->KillNpc(Npc);
	}
}

void UDABattleSubsystem::FinishBattle(FActiveBattle& Entry)
{
	FDABattle& Battle = Entry.Battle;
	Battle.Phase = EDABattlePhase::Over;
	FDABattleLogic::ApplyOutcome(Battle, GetRules(), Ledger);
	// Survivors with a body march home: the actor goes, the NPC lives on.
	for (const TPair<FDANpcId, TWeakObjectPtr<ADABattleSoldier>>& Pair : Entry.Acted)
	{
		if (ADABattleSoldier* Soldier = Pair.Value.Get())
		{
			Soldier->Destroy();
		}
	}
	Entry.Acted.Reset();
	constexpr float LingerSeconds = 60.f;
	for (TWeakObjectPtr<ADAWarBanner>& Banner : Entry.Banners)
	{
		if (Banner.IsValid())
		{
			Banner->SetLifeSpan(LingerSeconds);
		}
	}
	Entry.RemoveAtRealTime = (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0) + LingerSeconds;
	const FDABattleSide& Won = Battle.Sides[Battle.Winner];
	const FDABattleSide& Lost = Battle.Sides[1 - Battle.Winner];
	UE_LOG(LogDALivelihoods, Log, TEXT("Battle %lld over after %d rounds: %s won (lost %d), %s lost (lost %d); %d player(s) fought"),
		Battle.BattleId, Battle.Round, *Won.FactionId.ToString(), Won.Losses, *Lost.FactionId.ToString(), Lost.Losses, Won.Players.Num() + Lost.Players.Num());
}

void UDABattleSubsystem::SpawnActedSoldiers(FActiveBattle& Entry, int32 Side)
{
	UWorld* World = GetWorld();
	const UDALivelihoodSettings* Settings = GetDefault<UDALivelihoodSettings>();
	const UDAEnemyDefinition* Definition = DAEnemyPresets::FindDefinition(Settings->SoldierDefinitionId);
	if (!World || !Definition || !Entry.Battle.Sides.IsValidIndex(Side))
	{
		UE_LOG(LogDALivelihoods, Warning, TEXT("Battle %lld: cannot give soldiers a body (definition %s)"), Entry.Battle.BattleId, *Settings->SoldierDefinitionId.ToString());
		return;
	}
	UClass* SoldierClass = Settings->SoldierClass.IsNull() ? ADABattleSoldier::StaticClass() : Settings->SoldierClass.LoadSynchronous();
	if (!SoldierClass)
	{
		SoldierClass = ADABattleSoldier::StaticClass();
	}
	const FDABattleSide& Own = Entry.Battle.Sides[Side];
	int32 Bodies = 0;
	for (const FDANpcId Id : Own.Fighters)
	{
		const TWeakObjectPtr<ADABattleSoldier>* Existing = Entry.Acted.Find(Id);
		if (Existing && Existing->IsValid())
		{
			++Bodies;
		}
	}
	const ADAWarBanner* Banner = Entry.Banners[Side].Get();
	const FVector Centre = Banner ? Banner->GetActorLocation() : Entry.Battle.Location;
	for (const FDANpcId Id : Own.Fighters)
	{
		if (Bodies >= GetRules().MaxActedPerSide)
		{
			break;
		}
		const TWeakObjectPtr<ADABattleSoldier>* Existing = Entry.Acted.Find(Id);
		if (Existing && Existing->IsValid())
		{
			continue;
		}
		const float Angle = Bodies * (UE_TWO_PI / FMath::Max(1, GetRules().MaxActedPerSide));
		const FVector Where = Centre + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * 300.f + FVector(0.f, 0.f, 100.f);
		const FTransform Transform(FRotator::ZeroRotator, Where);
		ADABattleSoldier* Soldier = World->SpawnActorDeferred<ADABattleSoldier>(SoldierClass, Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
		if (!Soldier)
		{
			continue;
		}
		Soldier->SetBattle(Entry.Battle.BattleId, Side, Id);
		Soldier->InitFromDefinition(Definition, Entry.Battle.Region, Where, static_cast<uint64>(Entry.Battle.Seed) ^ static_cast<uint64>(Id.Value));
		Soldier->FinishSpawning(Transform);
		Entry.Acted.Add(Id, Soldier);
		++Bodies;
	}
}

EDABattleJoinResult UDABattleSubsystem::JoinBattle(ADAPlayerState& Player, const APawn& Pawn, int64 BattleId, int32 Side)
{
	FActiveBattle* Entry = FindActive(BattleId);
	if (!Entry)
	{
		return EDABattleJoinResult::UnknownBattle;
	}
	FDABattle& Battle = Entry->Battle;
	const FDABattleRules& Rules = GetRules();
	if (FVector::Dist2D(Pawn.GetActorLocation(), Battle.Location) > Rules.FieldRadiusCm)
	{
		return EDABattleJoinResult::OutOfRange;
	}
	const FName PlayerKey = DALivelihoodKeys::PlayerKey(&Player);
	const float Standing = Battle.Sides.IsValidIndex(Side) ? Ledger.GetStanding(PlayerKey, Battle.Sides[Side].FactionId) : 0.f;
	const EDABattleJoinResult Result = FDABattleLogic::CanJoin(Battle, Side, PlayerKey, Standing, Rules);
	if (Result != EDABattleJoinResult::Ok || Battle.Sides[Side].Players.Contains(PlayerKey))
	{
		return Result;
	}

	FDABattleSide& Own = Battle.Sides[Side];
	const FName Enemy = Battle.Sides[1 - Side].FactionId;
	Own.Players.Add(PlayerKey);
	int32 AddedGuards = 0;

	// Hired guards follow their employer into the line, unless it means fighting their own faction.
	if (const UDAHireSubsystem* Hire = UDAHireSubsystem::Get(this))
	{
		const UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
		for (const FDANpcId Guard : Hire->GetActiveGuards(PlayerKey))
		{
			FDANpcRecord Record;
			if (Sim && Sim->GetNpc(Guard, Record) && Record.FactionId != Enemy && !IsInAnyBattle(Guard))
			{
				Own.Fighters.Add(Guard);
				++AddedGuards;
			}
		}
	}
	if (Battle.Phase == EDABattlePhase::Fighting)
	{
		Own.StartFighters += AddedGuards; // Late guards raise the bar they are measured against, so joining never routs a side.
	}
	SpawnActedSoldiers(*Entry, 1 - Side);
	UpdateBanners(*Entry);
	UE_LOG(LogDALivelihoods, Log, TEXT("Battle %lld: player %s fights for %s"), BattleId, *PlayerKey.ToString(), *Own.FactionId.ToString());
	return EDABattleJoinResult::Ok;
}

bool UDABattleSubsystem::IsEnemyOfSide(int64 BattleId, int32 Side, const APawn* Pawn) const
{
	const APlayerState* PlayerState = Pawn ? Pawn->GetPlayerState() : nullptr;
	const FActiveBattle* Entry = FindActive(BattleId);
	if (!PlayerState || !Entry || Entry->Battle.Phase == EDABattlePhase::Over)
	{
		return false;
	}
	return FDABattleLogic::SideOfPlayer(Entry->Battle, DALivelihoodKeys::PlayerKey(PlayerState)) == 1 - Side;
}

void UDABattleSubsystem::ApplyKillStanding(const FDAEnemyKillEvent& Event)
{
	const ADAEnemyCharacter* Enemy = Event.Enemy.Get();
	if (!Enemy || Enemy->GetWorld() != GetWorld() || Cast<ADABattleSoldier>(Enemy) || Cast<ADATownGuard>(Enemy))
	{
		return; // Battle soldiers are scored by the battle itself, town guards by UDARenownSubsystem.
	}
	const UDAEnemyDefinition* Def = DAEnemyPresets::FindDefinition(Event.EnemyId);
	TMap<FName, float> Deltas;
	FDAKillStandingRules::Compute(GetDefault<UDALivelihoodSettings>()->KillStanding, Event.OriginFaction, Event.bRootrotTouched, Event.Level,
		Def && Def->IsA<UDABossDefinition>(), Deltas);
	if (Deltas.IsEmpty())
	{
		return;
	}
	for (const TWeakObjectPtr<ADAPlayerState>& Weak : Event.Participants)
	{
		const FName Key = DALivelihoodKeys::PlayerKey(Weak.Get());
		if (Key.IsNone())
		{
			continue;
		}
		for (const TPair<FName, float>& Pair : Deltas)
		{
			Ledger.AddStanding(Key, Pair.Key, Pair.Value);
		}
	}
	UE_LOG(LogDALivelihoods, Verbose, TEXT("Kill of %s: standing to %d player(s) with %d faction(s)"), *Event.EnemyId.ToString(), Event.Participants.Num(), Deltas.Num());
}

void UDABattleSubsystem::HandleCrimeKnown(const FDAKnownCrime& Crime)
{
	const UDAInfamySubsystem* Infamy = UDAInfamySubsystem::Get(this);
	// Standing is kept by the player's trader key, which needs the player state: a crime reported while the offender
	// is offline costs no standing (the infamy still stands).
	const FName Key = DALivelihoodKeys::PlayerKey(Crime.OffenderState.Get());
	if (!Infamy || Key.IsNone())
	{
		return;
	}
	const float Delta = FDACrimeStandingRules::ForCrime(GetDefault<UDALivelihoodSettings>()->CrimeStanding, Crime.Law.Jurisdiction,
		Infamy->GetRules().Justice.GetSeverity(Crime.Kind), Crime.Law.bInTown);
	if (Delta != 0.f)
	{
		Ledger.AddStanding(Key, Crime.Law.Jurisdiction, Delta);
		UE_LOG(LogDALivelihoods, Log, TEXT("Crime standing: %s %+.1f with %s for %s"), *Key.ToString(), Delta, *Crime.Law.Jurisdiction.ToString(),
			*UEnum::GetValueAsString(Crime.Kind));
	}
}

void UDABattleSubsystem::HandleSentenceEnded(const FDASentenceNews& News, const FDACriminalHistory& History)
{
	const UDAInfamySubsystem* Infamy = UDAInfamySubsystem::Get(this);
	const FName Key = DALivelihoodKeys::PlayerKey(News.Player.Get());
	if (!Infamy || Key.IsNone() || !News.Sentence.IsLockedUp())
	{
		return;
	}
	const float Delta = FDACrimeStandingRules::ForServedSentence(GetDefault<UDALivelihoodSettings>()->CrimeStanding, News.Sentence.Land,
		Infamy->GetRules().Justice.GetSeverity(News.Sentence.Crime));
	if (Delta != 0.f)
	{
		Ledger.AddStanding(Key, News.Sentence.Land, Delta);
	}
}

void UDABattleSubsystem::HandleEnemyKilled(const FDAEnemyKillEvent& Event)
{
	ApplyKillStanding(Event);
	const ADABattleSoldier* Soldier = Cast<ADABattleSoldier>(Event.Enemy.Get());
	if (!Soldier || Soldier->GetWorld() != GetWorld())
	{
		return;
	}
	FActiveBattle* Entry = FindActive(Soldier->GetBattleId());
	if (!Entry || !Entry->Battle.Sides.IsValidIndex(Soldier->GetSide()))
	{
		return;
	}
	FDABattleSide& Side = Entry->Battle.Sides[Soldier->GetSide()];
	if (Side.Fighters.Remove(Soldier->GetNpc()) > 0)
	{
		++Side.Losses;
	}
	Entry->Acted.Remove(Soldier->GetNpc()); // The body stays as a corpse; only the link goes.
	const ADAPlayerState* Killer = Event.Killer.Get();
	UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	if (Sim)
	{
		if (Killer)
		{
			Sim->KillNpcBy(Soldier->GetNpc(), Sim->GetPlayerPerson(Killer), Event.Location);
		}
		else
		{
			Sim->KillNpc(Soldier->GetNpc());
		}
	}
	UpdateBanners(*Entry);
}

float UDABattleSubsystem::GetStanding(const APlayerState* Player, FName FactionId) const
{
	return Player ? Ledger.GetStanding(DALivelihoodKeys::PlayerKey(Player), FactionId) : 0.f;
}

float UDABattleSubsystem::GetPressure(FName Region, FName FactionId) const
{
	return Ledger.GetPressure(Region, FactionId, GetRules());
}

bool UDABattleSubsystem::GetBattle(int64 BattleId, FDABattle& OutBattle) const
{
	if (const FActiveBattle* Entry = FindActive(BattleId))
	{
		OutBattle = Entry->Battle;
		return true;
	}
	return false;
}

TArray<int64> UDABattleSubsystem::GetActiveBattleIds() const
{
	TArray<int64> Ids;
	for (const FActiveBattle& Entry : Active)
	{
		Ids.Add(Entry.Battle.BattleId);
	}
	return Ids;
}

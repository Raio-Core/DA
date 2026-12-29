// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Hire/DAHireSubsystem.h"
#include "DALivelihoodPersistence.h"
#include "DALivelihoodSettings.h"
#include "DALivelihoods.h"
#include "DANpcArchetypePresets.h"
#include "DANpcSimulationSubsystem.h"
#include "DAPlayerState.h"
#include "Economy/DAEconomyJournal.h"
#include "Economy/DAEconomySubsystem.h"
#include "Economy/DAWalletComponent.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Hire/DAHireComponent.h"
#include "Items/DAInventoryComponent.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Performance/DAServerStats.h"
#include "Persistence/DAPersistenceSubsystem.h"
#include "SimulationNpc/DASimulationNpc.h"
#include "SimulationNpc/DASimulationNpcProxySubsystem.h"
#include "TimerManager.h"

DECLARE_CYCLE_STAT(TEXT("Hire: pass"), STAT_DAHirePass, STATGROUP_DAServer);

namespace DAHireSubsystemPerf
{
	/** Same answer as GetNpc() + IsAlive(), without copying the whole record (inventory, memories) to ask. */
	bool IsNpcAlive(const UDANpcSimulationSubsystem& Sim, FDANpcId Id)
	{
		const FDANpcRecord* Record = Sim.IsSimulationRunning() ? Sim.GetSimulation().FindNpc(Id) : nullptr;
		return Record && Record->IsAlive();
	}
}

UDAHireSubsystem* UDAHireSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDAHireSubsystem>() : nullptr;
}

bool UDAHireSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && World->GetNetMode() != NM_Client;
}

void UDAHireSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	// Contracts are saved with the world checkpoint, so a restart keeps everyone's hirelings and their unpaid labour.
	if (UDAPersistenceSubsystem* Persistence = UDAPersistenceSubsystem::GetServer(this))
	{
		TWeakObjectPtr<UDAHireSubsystem> WeakThis(this);
		Persistence->RegisterWorldSection(DALivelihoodPersistence::HireSectionId, DALivelihoodPersistence::HireSectionVersion,
			[WeakThis](TArray<uint8>& OutData)
			{
				const UDAHireSubsystem* Self = WeakThis.Get();
				if (!Self)
				{
					return false;
				}
				DALivelihoodPersistence::WriteHire(Self->Contracts, Self->NextContractId, OutData);
				return true;
			},
			[WeakThis](uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError)
			{
				UDAHireSubsystem* Self = WeakThis.Get();
				return Self && Self->ImportSaved(SavedVersion, Data, OutError);
			});
	}

	const UDALivelihoodSettings* Settings = GetDefault<UDALivelihoodSettings>();
	if (!Settings->bHiringEnabled)
	{
		return;
	}
	PostLoginHandle = FGameModeEvents::OnGameModePostLoginEvent().AddUObject(this, &UDAHireSubsystem::HandlePostLogin);
	InWorld.GetTimerManager().SetTimer(TickTimer, this, &UDAHireSubsystem::Tick, FMath::Max(1.f, Settings->HireCheckSeconds), true);
	if (const AGameStateBase* GameState = InWorld.GetGameState())
	{
		for (APlayerState* PlayerState : GameState->PlayerArray)
		{
			if (PlayerState)
			{
				EnsureComponent(PlayerState->GetPlayerController());
			}
		}
	}
}

void UDAHireSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(TickTimer);
	}
	FGameModeEvents::OnGameModePostLoginEvent().Remove(PostLoginHandle);
	Super::Deinitialize();
}

UDAHireComponent* UDAHireSubsystem::EnsureComponent(APlayerController* Controller)
{
	APlayerState* PlayerState = Controller ? Controller->PlayerState.Get() : nullptr;
	if (!PlayerState)
	{
		return nullptr;
	}
	if (UDAHireComponent* Existing = PlayerState->FindComponentByClass<UDAHireComponent>())
	{
		return Existing;
	}
	UDAHireComponent* Component = NewObject<UDAHireComponent>(PlayerState, TEXT("HireComponent"));
	Component->SetIsReplicated(true);
	Component->RegisterComponent();
	return Component;
}

void UDAHireSubsystem::HandlePostLogin(AGameModeBase* GameMode, APlayerController* Controller)
{
	if (GameMode && GameMode->GetWorld() == GetWorld())
	{
		EnsureComponent(Controller);
		if (const APlayerState* PlayerState = Controller ? Controller->PlayerState.Get() : nullptr)
		{
			RefreshView(DALivelihoodKeys::PlayerKey(PlayerState));
		}
	}
}

bool UDAHireSubsystem::ImportSaved(uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError)
{
	TArray<FDAHireContract> Loaded;
	int64 LoadedNextId = 1;
	if (!DALivelihoodPersistence::ReadHire(SavedVersion, Data, Loaded, LoadedNextId, OutError))
	{
		return false;
	}
	// Contracts struck this session before the save arrived (none in practice) keep their place after the saved ones.
	int64 MaxId = LoadedNextId - 1;
	for (FDAHireContract& Contract : Contracts)
	{
		Contract.ContractId = ++MaxId;
		Loaded.Add(Contract);
	}
	Contracts = MoveTemp(Loaded);
	NextContractId = MaxId + 1;
	UE_LOG(LogDALivelihoods, Log, TEXT("Hire: restored %d contract(s)"), Contracts.Num());
	return true;
}

FDAPersonRef UDAHireSubsystem::EmployerRef(const ADAPlayerState& Employer) const
{
	UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	return Sim ? Sim->GetPlayerPerson(&Employer) : FDAPersonRef();
}

bool UDAHireSubsystem::IsHired(FDANpcId Npc) const
{
	const UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	const double Now = Sim ? Sim->GetSimTimeSeconds() : 0.0;
	return Contracts.ContainsByPredicate([Npc, Now](const FDAHireContract& C) { return C.Npc == Npc && C.IsActive(Now); });
}

EDAHireResult UDAHireSubsystem::Quote(ADAPlayerState& Employer, FDANpcId NpcId, EDAHireTask Task, int64& OutDailyWage) const
{
	OutDailyWage = 0;
	const UDALivelihoodSettings* Settings = GetDefault<UDALivelihoodSettings>();
	UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	if (!Settings->bHiringEnabled || !Sim || !Sim->IsSimulationRunning())
	{
		return EDAHireResult::Disabled;
	}
	FDANpcRecord Npc;
	if (!Sim->GetNpc(NpcId, Npc))
	{
		return EDAHireResult::UnknownNpc;
	}
	const FDAHireRules& Rules = Settings->Hire;
	const FName Role = DANpcArchetypePresets::GetRole(Npc.ArchetypeId);
	const FDAPersonRef Who = EmployerRef(Employer);
	const EDAHireResult Verdict = FDAHireLogic::Judge(Rules, Npc, Role, Task, Who);
	if (Verdict != EDAHireResult::Ok)
	{
		return Verdict;
	}
	OutDailyWage = FDAHireLogic::AskingDailyWage(Rules, *Rules.FindRole(Role), Npc.Coins);
	return IsHired(NpcId) ? EDAHireResult::AlreadyHired : EDAHireResult::Ok;
}

EDAHireResult UDAHireSubsystem::Hire(ADAPlayerState& Employer, FDANpcId NpcId, EDAHireTask Task, int32 Days, int64& OutContractId)
{
	OutContractId = 0;
	const FDAHireRules& Rules = GetDefault<UDALivelihoodSettings>()->Hire;
	if (Days < Rules.MinDays || Days > Rules.MaxDays)
	{
		return EDAHireResult::BadTerms;
	}
	int64 Wage = 0;
	const EDAHireResult Quoted = Quote(Employer, NpcId, Task, Wage);
	if (Quoted != EDAHireResult::Ok)
	{
		return Quoted;
	}
	UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	FDANpcRecord* Npc = Sim ? Sim->GetMutableLivingNpc(NpcId) : nullptr;
	if (!Npc)
	{
		return EDAHireResult::NotAlive;
	}

	const FName EmployerKey = DALivelihoodKeys::PlayerKey(&Employer);
	const double Now = Sim->GetSimTimeSeconds();
	const int32 Active = Contracts.FilterByPredicate([EmployerKey, Now](const FDAHireContract& C) { return C.EmployerKey == EmployerKey && C.IsActive(Now); }).Num();
	if (Active >= Rules.MaxHirelingsPerPlayer)
	{
		return EDAHireResult::TooManyHirelings;
	}

	// Deals are struck face to face: by the NPC's body if one is out (in the fields, on an errand), else at their
	// home, where the body would stand. Same rule as shops.
	FVector Where = Npc->HomeLocation;
	if (const UDASimulationNpcProxySubsystem* Proxies = UDASimulationNpcProxySubsystem::Get(this))
	{
		if (const ADASimulationNpc* Body = Proxies->GetProxyActor(NpcId))
		{
			Where = Body->GetActorLocation();
		}
	}
	const APawn* Pawn = Employer.GetPawn();
	if (!Pawn || FVector::Dist2D(Pawn->GetActorLocation(), Where) > Rules.HireRangeCm)
	{
		return EDAHireResult::OutOfRange;
	}

	UDAWalletComponent* Wallet = Employer.GetWalletComponent();
	const int64 Total = Wage * Days;
	if (!Wallet || !Wallet->CanAfford(Total))
	{
		return EDAHireResult::CannotAfford;
	}
	FDAEconomyReasonScope Why(DAEconomyReasons::HireWage);
	if (!Wallet->RemoveCoins(Total))
	{
		return EDAHireResult::CannotAfford;
	}
	Npc->Coins += Total; // Player coin enters the NPC economy here.
	if (UDAEconomySubsystem* Economy = UDAEconomySubsystem::Get(this))
	{
		Economy->PostCoin(DAEconomyHolders::NpcPurses, Total);
	}

	FDAHireContract& Contract = Contracts.AddDefaulted_GetRef();
	Contract.ContractId = NextContractId++;
	Contract.EmployerKey = EmployerKey;
	Contract.Npc = NpcId;
	Contract.Role = DANpcArchetypePresets::GetRole(Npc->ArchetypeId);
	Contract.Task = Task;
	Contract.DailyWage = Wage;
	Contract.Days = Days;
	Contract.StartSimTime = Now;
	Contract.EndSimTime = Now + Days * FDAHireLogic::SimSecondsPerDay;
	Contract.LabourAccountedSimTime = Now;
	OutContractId = Contract.ContractId;

	UE_LOG(LogDALivelihoods, Log, TEXT("Player %s hired NPC %lld (%s) for %d day(s) at %lld/day"), *EmployerKey.ToString(), NpcId.Value, *Contract.Role.ToString(), Days, Wage);
	RefreshView(EmployerKey);
	return EDAHireResult::Ok;
}

FDAHireContract* UDAHireSubsystem::FindContract(FName EmployerKey, int64 ContractId)
{
	return Contracts.FindByPredicate([EmployerKey, ContractId](const FDAHireContract& C) { return C.ContractId == ContractId && C.EmployerKey == EmployerKey; });
}

EDAHireResult UDAHireSubsystem::Collect(ADAPlayerState& Employer, int64 ContractId)
{
	FDAHireContract* Contract = FindContract(DALivelihoodKeys::PlayerKey(&Employer), ContractId);
	if (!Contract)
	{
		return EDAHireResult::UnknownContract;
	}
	if (Contract->Owed.IsEmpty())
	{
		return EDAHireResult::NothingToCollect;
	}
	UDAInventoryComponent* Bag = Employer.GetInventoryComponent();
	const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this);
	if (!Bag || !Catalog)
	{
		return EDAHireResult::NoRoom;
	}
	// All or nothing.
	FDAInventory Updated = Bag->GetInventory();
	for (const FDAItemAmount& Amount : Contract->Owed)
	{
		if (Updated.AddItem(*Catalog, Amount.Item.PrimaryAssetName, Amount.Count) != EDAInventoryResult::Success)
		{
			return EDAHireResult::NoRoom;
		}
	}
	if (Bag->CommitServerInventory(Updated) != EDAInventoryResult::Success)
	{
		return EDAHireResult::NoRoom;
	}
	Contract->Owed.Reset();
	RefreshView(DALivelihoodKeys::PlayerKey(&Employer));
	return EDAHireResult::Ok;
}

EDAHireResult UDAHireSubsystem::Dismiss(ADAPlayerState& Employer, int64 ContractId)
{
	const FName EmployerKey = DALivelihoodKeys::PlayerKey(&Employer);
	const int32 Removed = Contracts.RemoveAll([EmployerKey, ContractId](const FDAHireContract& C) { return C.ContractId == ContractId && C.EmployerKey == EmployerKey; });
	if (Removed == 0)
	{
		return EDAHireResult::UnknownContract;
	}
	RefreshView(EmployerKey);
	return EDAHireResult::Ok;
}

TArray<FDANpcId> UDAHireSubsystem::GetActiveGuards(FName EmployerKey) const
{
	TArray<FDANpcId> Guards;
	const UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	if (!Sim)
	{
		return Guards;
	}
	const double Now = Sim->GetSimTimeSeconds();
	for (const FDAHireContract& Contract : Contracts)
	{
		if (Contract.EmployerKey == EmployerKey && Contract.Task == EDAHireTask::Guard && Contract.IsActive(Now)
			&& DAHireSubsystemPerf::IsNpcAlive(*Sim, Contract.Npc))
		{
			Guards.Add(Contract.Npc);
		}
	}
	return Guards;
}

void UDAHireSubsystem::Tick()
{
	DA_SERVER_SCOPE(STAT_DAHirePass, HirePass);
	UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	if (!Sim || !Sim->IsSimulationRunning())
	{
		return;
	}
	const FDAHireRules& Rules = GetDefault<UDALivelihoodSettings>()->Hire;
	const double Now = Sim->GetSimTimeSeconds();
	TSet<FName> Changed;
	for (int32 Index = Contracts.Num() - 1; Index >= 0; --Index)
	{
		FDAHireContract& Contract = Contracts[Index];
		const bool bAlive = DAHireSubsystemPerf::IsNpcAlive(*Sim, Contract.Npc);
		if (bAlive)
		{
			if (const FDAHireRoleTerms* Terms = Rules.FindRole(Contract.Role))
			{
				if (FDAHireLogic::AccrueLabour(Contract, *Terms, Now, Rules.MaxStoredLabourDays) > 0)
				{
					Changed.Add(Contract.EmployerKey);
				}
			}
		}
		// A finished contract stays until its labour is collected; a dead hireling's pile is lost with them.
		if (!bAlive || (!Contract.IsActive(Now) && Contract.Owed.IsEmpty()))
		{
			Changed.Add(Contract.EmployerKey);
			Contracts.RemoveAt(Index);
		}
	}
	for (const FName EmployerKey : Changed)
	{
		RefreshView(EmployerKey);
	}
	// Hours left tick down even when nothing else changed.
	if (const AGameStateBase* GameState = GetWorld() ? GetWorld()->GetGameState() : nullptr)
	{
		for (const APlayerState* PlayerState : GameState->PlayerArray)
		{
			const FName Key = PlayerState ? DALivelihoodKeys::PlayerKey(PlayerState) : NAME_None;
			if (!Key.IsNone() && !Changed.Contains(Key))
			{
				RefreshView(Key);
			}
		}
	}
}

void UDAHireSubsystem::RefreshView(FName EmployerKey)
{
	const UWorld* World = GetWorld();
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	if (!GameState || !Sim)
	{
		return;
	}
	for (APlayerState* PlayerState : GameState->PlayerArray)
	{
		if (!PlayerState || DALivelihoodKeys::PlayerKey(PlayerState) != EmployerKey)
		{
			continue;
		}
		UDAHireComponent* Component = PlayerState->FindComponentByClass<UDAHireComponent>();
		if (!Component)
		{
			return;
		}
		const double Now = Sim->GetSimTimeSeconds();
		TArray<FDAHireView> View;
		for (const FDAHireContract& Contract : Contracts)
		{
			if (Contract.EmployerKey != EmployerKey)
			{
				continue;
			}
			FDAHireView& Entry = View.AddDefaulted_GetRef();
			Entry.ContractId = Contract.ContractId;
			Entry.Npc = Contract.Npc;
			Entry.NpcTitle = Sim->GetNpcTitle(Contract.Npc);
			Entry.Task = Contract.Task;
			Entry.DailyWage = Contract.DailyWage;
			Entry.HoursLeft = static_cast<float>(FMath::Max(0.0, Contract.EndSimTime - Now) / 3600.0);
			Entry.OwedItemCount = Contract.CountOwed();
		}
		Component->SetView(MoveTemp(View));
		return;
	}
}

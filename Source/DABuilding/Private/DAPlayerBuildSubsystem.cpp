// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAPlayerBuildSubsystem.h"
#include "AbilitySystemComponent.h"
#include "DABuildLand.h"
#include "DABuilding.h"
#include "DAGameplayTags.h"
#include "DAPartList.h"
#include "DAPlayerBuildComponent.h"
#include "DAPlayerState.h"
#include "DAStructureLedger.h"
#include "DAStructureSettings.h"
#include "DAStructureSubsystem.h"
#include "Economy/DAEconomySubsystem.h"
#include "Economy/DAWalletComponent.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Infamy/DAInfamyTypes.h"
#include "Items/DAInventoryComponent.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Persistence/DAPersistenceSubsystem.h"
#include "TimerManager.h"

namespace DAPlayerBuildPrivate
{
	const FDAPlayerBuildRules& GetRules()
	{
		return GetDefault<UDAStructureSettings>()->Players;
	}

	int64 GetUtcNow()
	{
		return FDateTime::UtcNow().ToUnixTimestamp();
	}

	FString GetKey(const ADAPlayerState& Player)
	{
		return FDAPlayerKey::FromPlayerState(&Player).ToString();
	}

	bool IsOwnedBy(const FDAStructureView& View, const FString& Key)
	{
		// IDs may differ by case alone, and == on strings ignores case.
		return View.Request.OwnerKind == EDAStructureOwnerKind::Player && !Key.IsEmpty() && View.Request.OwnerKey.Equals(Key, ESearchCase::CaseSensitive);
	}

	EDABuildResult FromStructure(EDAStructureResult Result, EDAPartProblem Problem = EDAPartProblem::None)
	{
		switch (Result)
		{
		case EDAStructureResult::Ok: return EDABuildResult::Ok;
		case EDAStructureResult::NotReady: return EDABuildResult::NotReady;
		case EDAStructureResult::NotClear: return EDABuildResult::NotClear;
		case EDAStructureResult::LimitReached: return EDABuildResult::PieceLimit;
		case EDAStructureResult::UnknownStructure: return EDABuildResult::NotYours;
		case EDAStructureResult::BadRequest: return Problem != EDAPartProblem::None ? FDAPlayerBuildRules::FromProblem(Problem) : EDABuildResult::Refused;
		default: return EDABuildResult::Refused;
		}
	}
}

UDAPlayerBuildSubsystem* UDAPlayerBuildSubsystem::GetServer(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDAPlayerBuildSubsystem>() : nullptr;
}

bool UDAPlayerBuildSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && World->GetNetMode() != NM_Client;
}

void UDAPlayerBuildSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	Structures = UDAStructureSubsystem::GetServer(this);
	if (!Structures.IsValid())
	{
		return;
	}
	ChangedHandle = Structures->OnStructureChanged.AddUObject(this, &UDAPlayerBuildSubsystem::HandleStructureChanged);
	PostLoginHandle = FGameModeEvents::OnGameModePostLoginEvent().AddUObject(this, &UDAPlayerBuildSubsystem::HandlePostLogin);
	InWorld.GetTimerManager().SetTimer(UpkeepTimer, this, &UDAPlayerBuildSubsystem::CheckUpkeep,
		FMath::Max(1.f, DAPlayerBuildPrivate::GetRules().Upkeep.CheckSeconds), true, 5.f);
	if (const AGameStateBase* GameState = InWorld.GetGameState())
	{
		for (const APlayerState* PlayerState : GameState->PlayerArray)
		{
			if (PlayerState)
			{
				EnsureComponent(PlayerState->GetPlayerController());
			}
		}
	}
}

void UDAPlayerBuildSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(UpkeepTimer);
	}
	FGameModeEvents::OnGameModePostLoginEvent().Remove(PostLoginHandle);
	if (Structures.IsValid())
	{
		Structures->OnStructureChanged.Remove(ChangedHandle);
	}
	Super::Deinitialize();
}

void UDAPlayerBuildSubsystem::HandlePostLogin(AGameModeBase* GameMode, APlayerController* Controller)
{
	if (GameMode && GameMode->GetWorld() == GetWorld())
	{
		EnsureComponent(Controller);
	}
}

void UDAPlayerBuildSubsystem::EnsureComponent(APlayerController* Controller)
{
	ADAPlayerState* Player = Controller ? Cast<ADAPlayerState>(Controller->PlayerState) : nullptr;
	if (!Player)
	{
		return;
	}
	if (!Player->FindComponentByClass<UDAPlayerBuildComponent>())
	{
		UDAPlayerBuildComponent* Component = NewObject<UDAPlayerBuildComponent>(Player, TEXT("PlayerBuildComponent"));
		Component->SetIsReplicated(true);
		Component->RegisterComponent();
	}
	RefreshPlots(*Player);
}

void UDAPlayerBuildSubsystem::HandleStructureChanged(const FDAStructureView& View, EDAStructureState OldState)
{
	if (View.Request.OwnerKind == EDAStructureOwnerKind::Player)
	{
		RefreshPlots(View.Request.OwnerKey);
	}
}

ADAPlayerState* UDAPlayerBuildSubsystem::FindOnline(const FString& OwnerKey) const
{
	const UWorld* World = GetWorld();
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	if (GameState && !OwnerKey.IsEmpty())
	{
		for (APlayerState* PlayerState : GameState->PlayerArray)
		{
			ADAPlayerState* Player = Cast<ADAPlayerState>(PlayerState);
			if (Player && DAPlayerBuildPrivate::GetKey(*Player).Equals(OwnerKey, ESearchCase::CaseSensitive))
			{
				return Player;
			}
		}
	}
	return nullptr;
}

void UDAPlayerBuildSubsystem::RefreshPlots(const FString& OwnerKey)
{
	if (ADAPlayerState* Player = FindOnline(OwnerKey))
	{
		RefreshPlots(*Player);
	}
}

void UDAPlayerBuildSubsystem::RefreshPlots(ADAPlayerState& Player)
{
	using namespace DAPlayerBuildPrivate;
	UDAPlayerBuildComponent* Component = Player.FindComponentByClass<UDAPlayerBuildComponent>();
	if (!Component || !Structures.IsValid())
	{
		return;
	}
	const FDAUpkeepRules& Upkeep = GetRules().Upkeep;
	const FString Key = GetKey(Player);
	const int64 Now = GetUtcNow();
	TArray<const FDAStructureRecord*> Records;
	Structures->GetLedger().GetAll(Records);
	TArray<FDAPlotView> Plots;
	for (const FDAStructureRecord* Record : Records)
	{
		const FDAStructureView& View = Record->View;
		if (!IsOwnedBy(View, Key))
		{
			continue;
		}
		FDAPlotView& Plot = Plots.AddDefaulted_GetRef();
		Plot.Id = View.Id;
		Plot.Purpose = View.Request.Purpose;
		Plot.State = View.State;
		Plot.Location = View.Request.Transform.GetLocation();
		Plot.Yaw = View.Request.Transform.Rotator().Yaw;
		Plot.HalfExtent = View.Request.PlotHalfExtent;
		Plot.PaidUntil = Upkeep.bUpkeep ? View.UpkeepPaidUntil : 0;
		Plot.WeeksOwed = Upkeep.bUpkeep ? Upkeep.GetWeeksOwed(View.UpkeepPaidUntil, Now) : 0;
	}
	Component->SetPlots(MoveTemp(Plots));
}

EDABuildResult UDAPlayerBuildSubsystem::CheckPlayer(const ADAPlayerState& Player) const
{
	const FDAPlayerBuildRules& Rules = DAPlayerBuildPrivate::GetRules();
	if (!Rules.bEnabled || !Structures.IsValid())
	{
		return EDABuildResult::Disabled;
	}
	const UAbilitySystemComponent* Abilities = Player.GetAbilitySystemComponent();
	if (!IsValid(Player.GetPawn()) || !Abilities || Abilities->HasMatchingGameplayTag(DAGameplayTags::State_Dead)
		|| Abilities->HasMatchingGameplayTag(DAGameplayTags::State_Downed))
	{
		return EDABuildResult::NotAlive;
	}
	if (!Structures->IsReady() || !UDAPersistenceSubsystem::IsPlayerReadyToTrade(&Player))
	{
		return EDABuildResult::NotReady;
	}
	// The world would remember the building while the player's bags, coin and even name are forgotten.
	const UDAPersistenceSubsystem* Persistence = UDAPersistenceSubsystem::GetServer(this);
	if (Rules.bOnlySavedPlayers && Persistence && Persistence->GetState() == EDAPersistenceState::Running && !UDAPersistenceSubsystem::IsPlayerSaved(&Player))
	{
		return EDABuildResult::NotSaved;
	}
	return DAPlayerBuildPrivate::GetKey(Player).IsEmpty() ? EDABuildResult::NotSaved : EDABuildResult::Ok;
}

EDABuildResult UDAPlayerBuildSubsystem::FindOwn(const ADAPlayerState& Player, FDAStructureId Id, const FDAStructureRecord*& OutRecord) const
{
	OutRecord = nullptr;
	if (const EDABuildResult Result = CheckPlayer(Player); Result != EDABuildResult::Ok)
	{
		return Result;
	}
	OutRecord = Structures->GetLedger().Find(Id);
	return OutRecord && DAPlayerBuildPrivate::IsOwnedBy(OutRecord->View, DAPlayerBuildPrivate::GetKey(Player)) ? EDABuildResult::Ok : EDABuildResult::NotYours;
}

EDABuildResult UDAPlayerBuildSubsystem::StakePlot(ADAPlayerState& Player, FName Purpose, const FVector& Location, double Yaw)
{
	using namespace DAPlayerBuildPrivate;
	if (const EDABuildResult Result = CheckPlayer(Player); Result != EDABuildResult::Ok)
	{
		return Result;
	}
	const FDAPlayerBuildRules& Rules = GetRules();
	const FDAPlotKind* Kind = Rules.FindPlot(Purpose);
	if (!Kind)
	{
		return EDABuildResult::Disabled;
	}
	if (Location.ContainsNaN() || !FMath::IsFinite(Yaw) || FVector::Dist(Location, Player.GetPawn()->GetActorLocation()) > Rules.StakeReach)
	{
		return EDABuildResult::TooFar;
	}

	const FString Key = GetKey(Player);
	TArray<const FDAStructureRecord*> Records;
	Structures->GetLedger().GetAll(Records);
	int32 Owned = 0;
	for (const FDAStructureRecord* Record : Records)
	{
		Owned += Record->View.Request.Purpose == Purpose && IsOwnedBy(Record->View, Key) ? 1 : 0;
	}
	if (Owned >= Kind->MaxPerPlayer)
	{
		return EDABuildResult::TooManyPlots;
	}

	const UWorld& World = *GetWorld();
	double GroundZ = 0.0;
	if (!FDABuildLand::FindGround(World, Location, GroundZ))
	{
		return EDABuildResult::NoGround;
	}
	FDAStructureRequest Request;
	Request.CallerKey = *FString::Printf(TEXT("Player_%s"), *FGuid::NewGuid().ToString(EGuidFormats::Digits));
	Request.Purpose = Purpose;
	Request.OwnerKind = EDAStructureOwnerKind::Player;
	Request.OwnerKey = Key;
	Request.Transform = FTransform(FRotator(0.0, Yaw, 0.0), FVector(Location.X, Location.Y, GroundZ));
	Request.PlotHalfExtent = Kind->HalfExtent;
	if (const EDABuildResult Result = FDABuildLand::CheckPlot(World, Request.Transform, *Kind, Rules); Result != EDABuildResult::Ok)
	{
		return Result;
	}

	UDAWalletComponent* Wallet = Player.GetWalletComponent();
	const int64 Price = FMath::Max<int64>(0, Kind->ClaimCoins) + (Rules.HasUpkeep(*Kind) ? Kind->WeeklyUpkeep : 0);
	if (Price > 0 && (!Wallet || !Wallet->CanAfford(Price)))
	{
		return EDABuildResult::CannotAfford;
	}
	FDAStructureId Id;
	const EDAStructureResult Result = Structures->RequestStructure(Request, Id);
	if (Result != EDAStructureResult::Ok)
	{
		return FromStructure(Result);
	}
	if (Price > 0)
	{
		if (!Wallet->RemoveCoins(Price))
		{
			Structures->ClearStructure(Id);
			RefreshPlots(Player);
			return EDABuildResult::CannotAfford;
		}
		if (UDAEconomySubsystem* Economy = UDAEconomySubsystem::Get(this))
		{
			Economy->RecordSink(TEXT("PlotClaim"), Price);
		}
	}
	if (Rules.HasUpkeep(*Kind))
	{
		Structures->SetUpkeepPaidUntil(Id, GetUtcNow() + Rules.Upkeep.GetWeekSeconds());
	}
	UE_LOG(LogDABuilding, Log, TEXT("%s staked %s %lld at %s."), *Player.GetPlayerName(), *Purpose.ToString(), Id.Value, *Request.Transform.GetLocation().ToCompactString());
	return EDABuildResult::Ok;
}

EDABuildResult UDAPlayerBuildSubsystem::PlacePiece(ADAPlayerState& Player, FDAStructureId Id, uint32 PackedPart)
{
	using namespace DAPlayerBuildPrivate;
	const FDAStructureRecord* Record = nullptr;
	if (const EDABuildResult Result = FindOwn(Player, Id, Record); Result != EDABuildResult::Ok)
	{
		return Result;
	}
	const FDAPlayerBuildRules& Rules = GetRules();
	const FDAPartRules& PartRules = Structures->GetLedger().PartRules;
	const FDAStructureView& View = Record->View;
	if (View.State != EDAStructureState::Staked && View.State != EDAStructureState::Standing)
	{
		return EDABuildResult::Abandoned;
	}
	FDAStructurePart Part;
	if (!FDAPartList::Unpack(PackedPart, Part))
	{
		return EDABuildResult::BadPiece;
	}
	if (!Rules.Offers(Part.Kind, Part.Material))
	{
		return EDABuildResult::Disabled;
	}
	// Before the world is asked: bounds what a made-up piece can cost.
	if (const EDAPartProblem Problem = FDAStructureParts::CheckPlace(Part, View.Request.PlotHalfExtent, PartRules); Problem != EDAPartProblem::None)
	{
		return FDAPlayerBuildRules::FromProblem(Problem);
	}
	const FTransform& Place = View.Request.Transform;
	if (FVector::Dist(Player.GetPawn()->GetActorLocation(), FDABuildLand::GetMiddle(Place, Part, PartRules)) > Rules.Reach)
	{
		return EDABuildResult::TooFar;
	}
	if (const EDABuildResult Result = FDABuildLand::CheckPiece(*GetWorld(), Place, Part, Record->Parts, PartRules, Rules); Result != EDABuildResult::Ok)
	{
		return Result;
	}

	UDAInventoryComponent* Bags = Player.GetInventoryComponent();
	const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this);
	if (!Bags || !Catalog)
	{
		return EDABuildResult::NotReady;
	}
	// Worked out on a copy, so nothing is taken unless the piece goes up.
	FDAInventory Updated = Bags->GetInventory();
	if (Rules.bUseMaterials)
	{
		TArray<FDAItemAmount> Cost;
		FDAStructureParts::MakeBill({ Part }, PartRules, Cost);
		if (Updated.Exchange(*Catalog, Cost, {}) != EDAInventoryResult::Success)
		{
			return EDABuildResult::NotEnoughMaterials;
		}
	}
	EDAPartProblem Problem = EDAPartProblem::None;
	const EDAStructureResult Result = Structures->AddPart(Id, Part, &Problem);
	if (Result == EDAStructureResult::Ok && Rules.bUseMaterials)
	{
		Bags->CommitServerInventory(Updated);
	}
	return FromStructure(Result, Problem);
}

EDABuildResult UDAPlayerBuildSubsystem::TakeDownPiece(ADAPlayerState& Player, FDAStructureId Id, uint32 PackedPart)
{
	using namespace DAPlayerBuildPrivate;
	const FDAStructureRecord* Record = nullptr;
	if (const EDABuildResult Result = FindOwn(Player, Id, Record); Result != EDABuildResult::Ok)
	{
		return Result;
	}
	const FDAPlayerBuildRules& Rules = GetRules();
	const FDAPartRules& PartRules = Structures->GetLedger().PartRules;
	if (Record->View.State != EDAStructureState::Staked && Record->View.State != EDAStructureState::Standing)
	{
		return EDABuildResult::Abandoned;
	}
	const FDAStructurePart* Found = Record->Parts.FindByPredicate([PackedPart](const FDAStructurePart& Part) { return FDAPartList::Pack(Part) == PackedPart; });
	if (!Found)
	{
		return EDABuildResult::NoSuchPiece;
	}
	if (FVector::Dist(Player.GetPawn()->GetActorLocation(), FDABuildLand::GetMiddle(Record->View.Request.Transform, *Found, PartRules)) > Rules.Reach)
	{
		return EDABuildResult::TooFar;
	}

	UDAInventoryComponent* Bags = Player.GetInventoryComponent();
	const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this);
	if (!Bags || !Catalog)
	{
		return EDABuildResult::NotReady;
	}
	TArray<FDAItemAmount> Refund;
	Rules.GetRefund(*Found, PartRules, Refund);
	FDAInventory Updated = Bags->GetInventory();
	if (Updated.Exchange(*Catalog, {}, Refund) != EDAInventoryResult::Success)
	{
		return EDABuildResult::NoRoomInBags;
	}
	EDAPartProblem Problem = EDAPartProblem::None;
	const EDAStructureResult Result = Structures->RemovePart(Id, PackedPart, &Problem);
	if (Result == EDAStructureResult::Ok && Refund.Num() > 0)
	{
		Bags->CommitServerInventory(Updated);
	}
	return FromStructure(Result, Problem);
}

EDABuildResult UDAPlayerBuildSubsystem::Pay(ADAPlayerState& Player, const FDAStructureView& View, int32 Weeks)
{
	const FDAPlayerBuildRules& Rules = DAPlayerBuildPrivate::GetRules();
	const FDAPlotKind* Kind = Rules.FindPlot(View.Request.Purpose);
	UDAWalletComponent* Wallet = Player.GetWalletComponent();
	if (!Kind || !Rules.HasUpkeep(*Kind) || Weeks <= 0)
	{
		return EDABuildResult::NothingToPay;
	}
	const int64 Price = Kind->WeeklyUpkeep * Weeks;
	if (!Wallet || !Wallet->RemoveCoins(Price))
	{
		return EDABuildResult::CannotAfford;
	}
	if (UDAEconomySubsystem* Economy = UDAEconomySubsystem::Get(this))
	{
		Economy->RecordSink(TEXT("PlotUpkeep"), Price);
	}
	Structures->SetUpkeepPaidUntil(View.Id, View.UpkeepPaidUntil + Weeks * Rules.Upkeep.GetWeekSeconds());
	if (View.State == EDAStructureState::Derelict)
	{
		Structures->SetState(View.Id, EDAStructureState::Standing);
	}
	return EDABuildResult::Ok;
}

EDABuildResult UDAPlayerBuildSubsystem::PayUpkeep(ADAPlayerState& Player, FDAStructureId Id)
{
	const FDAStructureRecord* Record = nullptr;
	if (const EDABuildResult Result = FindOwn(Player, Id, Record); Result != EDABuildResult::Ok)
	{
		return Result;
	}
	if (Record->View.State == EDAStructureState::Ruined)
	{
		return EDABuildResult::Abandoned;
	}
	// Copied: paying changes the record.
	const FDAStructureView View = Record->View;
	return Pay(Player, View, DAPlayerBuildPrivate::GetRules().Upkeep.GetWeeksToPay(View.UpkeepPaidUntil, DAPlayerBuildPrivate::GetUtcNow()));
}

EDABuildResult UDAPlayerBuildSubsystem::GiveUpPlot(ADAPlayerState& Player, FDAStructureId Id)
{
	const FDAStructureRecord* Record = nullptr;
	if (const EDABuildResult Result = FindOwn(Player, Id, Record); Result != EDABuildResult::Ok)
	{
		return Result;
	}
	if (Record->View.State != EDAStructureState::Staked && Record->View.State != EDAStructureState::Ruined)
	{
		return EDABuildResult::NotEmpty;
	}
	const EDABuildResult Result = DAPlayerBuildPrivate::FromStructure(Structures->ClearStructure(Id));
	RefreshPlots(Player);
	return Result;
}

void UDAPlayerBuildSubsystem::CheckUpkeep()
{
	using namespace DAPlayerBuildPrivate;
	const FDAPlayerBuildRules& Rules = GetRules();
	if (!Structures.IsValid() || !Structures->IsReady())
	{
		return;
	}
	const FDAUpkeepRules& Upkeep = Rules.Upkeep;
	const int64 Now = GetUtcNow();
	const int64 LastCheck = Structures->GetLedger().GetUpkeepClock();
	if (!Rules.bEnabled || !Upkeep.bUpkeep)
	{
		// The clock stands still, so the time without upkeep is given back when it is switched on again.
		return;
	}
	Structures->AdvanceUpkeepClock(Now, FMath::CeilToInt64(FMath::Max(1.f, Upkeep.CheckSeconds)) * 5);
	if (LastCheck > 0 && Now - LastCheck > 3600)
	{
		UE_LOG(LogDABuilding, Log, TEXT("Upkeep did not run for %lld hours; plots were given that time back."), (Now - LastCheck) / 3600);
	}

	// Views are copied, because every change below moves records about.
	TArray<FDAStructureView> Plots;
	{
		TArray<const FDAStructureRecord*> Records;
		Structures->GetLedger().GetAll(Records);
		for (const FDAStructureRecord* Record : Records)
		{
			const FDAStructureRequest& Request = Record->View.Request;
			const FDAPlotKind* Kind = Request.OwnerKind == EDAStructureOwnerKind::Player && !Request.bProtected ? Rules.FindPlot(Request.Purpose) : nullptr;
			if (Kind && Rules.HasUpkeep(*Kind))
			{
				Plots.Add(Record->View);
			}
		}
	}

	for (const FDAStructureView& View : Plots)
	{
		ADAPlayerState* OnlineOwner = FindOnline(View.Request.OwnerKey);
		if (View.UpkeepPaidUntil == 0)
		{
			Structures->SetUpkeepPaidUntil(View.Id, Now + Upkeep.GetWeekSeconds());
			continue;
		}
		const int32 Owed = Upkeep.GetWeeksOwed(View.UpkeepPaidUntil, Now);
		if (Owed == 0)
		{
			continue;
		}
		if (Upkeep.bPayAutomatically && OnlineOwner && View.State != EDAStructureState::Ruined && UDAPersistenceSubsystem::IsPlayerReadyToTrade(OnlineOwner)
			&& Pay(*OnlineOwner, View, Owed) == EDABuildResult::Ok)
		{
			continue;
		}

		const int32 Missed = Upkeep.GetWeeksMissed(View.UpkeepPaidUntil, Now);
		if (Missed < Upkeep.WeeksUntilDerelict)
		{
			continue;
		}
		// One step a check at most, so nothing goes from whole to gone at once.
		if (View.State == EDAStructureState::Staked || (View.State == EDAStructureState::Ruined && Missed >= Upkeep.WeeksUntilCleared))
		{
			UE_LOG(LogDABuilding, Log, TEXT("Plot %lld was taken back: %d weeks of upkeep missed."), View.Id.Value, Missed);
			Structures->ClearStructure(View.Id);
		}
		else if (View.State == EDAStructureState::Standing)
		{
			Structures->SetState(View.Id, EDAStructureState::Derelict);
		}
		else if (View.State == EDAStructureState::Derelict && Missed >= Upkeep.WeeksUntilRuined)
		{
			Structures->SetState(View.Id, EDAStructureState::Ruined);
		}
	}

	// Weeks owed grow without any record changing, and cleared plots are not announced.
	if (const AGameStateBase* GameState = GetWorld()->GetGameState())
	{
		for (APlayerState* PlayerState : GameState->PlayerArray)
		{
			if (ADAPlayerState* Player = Cast<ADAPlayerState>(PlayerState))
			{
				RefreshPlots(*Player);
			}
		}
	}
}

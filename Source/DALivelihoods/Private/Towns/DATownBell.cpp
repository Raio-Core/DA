// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Towns/DATownBell.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DALivelihoods.h"
#include "DANpcSimulationSubsystem.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Guide/DAGuideComponent.h"
#include "HAL/IConsoleManager.h"
#include "Interaction/DAServerInteraction.h"
#include "Misc/PackageName.h"
#include "Net/UnrealNetwork.h"
#include "Settlements/DASettlement.h"
#include "SimulationNpc/DASimulationNpcProxySubsystem.h"
#include "Sound/SoundBase.h"
#include "World/DAWorldEnvironment.h"

FDAOnBellStruckNative ADATownBell::OnStruckNative;

namespace DATownBellPrivate
{
	/** How often a still bell ticks. A swinging one ticks every frame. */
	constexpr float IdleTickInterval = 0.2f;

	/** Strikes older than this when the news of a peal arrives (someone just joined) are not played all at once. */
	constexpr double LateSeconds = 1.0;

	/** Server: calls Visit with the pawn and state of every player within Radius on the ground. */
	template <typename FunctorType>
	void ForEachPlayerNear(const UWorld& World, const FVector& Centre, float Radius, FunctorType&& Visit)
	{
		for (FConstPlayerControllerIterator It = World.GetPlayerControllerIterator(); It; ++It)
		{
			const APlayerController* Controller = It->Get();
			APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
			if (Pawn && Controller->PlayerState && FVector::DistSquared2D(Pawn->GetActorLocation(), Centre) <= FMath::Square(static_cast<double>(Radius)))
			{
				Visit(*Pawn, *Controller->PlayerState);
			}
		}
	}

	bool IsNewPlayer(const APlayerState& Player)
	{
		const UDAGuideComponent* Guide = Player.FindComponentByClass<UDAGuideComponent>();
		return Guide && Guide->IsActive() && Guide->GetCurrentStep() != EDAGuideStep::Count;
	}
}

ADATownBell::ADATownBell()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = DATownBellPrivate::IdleTickInterval;
	bReplicates = true;
	// Heard far beyond the usual replication distance, and it sends next to nothing.
	bAlwaysRelevant = true;
	SetNetUpdateFrequency(1.f);

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Swing = CreateDefaultSubobject<USceneComponent>(TEXT("Swing"));
	Swing->SetupAttachment(RootComponent);
	BellMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BellMesh"));
	BellMesh->SetupAttachment(Swing);
	BellMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BellMesh->SetCanEverAffectNavigation(false);

	// The nearest thing to a bell in the owned packs: a gong, played lower.
	StrikeSounds.Add(TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/Interface_And_Item_Sounds/WAV/Gong_01.Gong_01"))));

	FDABellToll Dawn;
	Dawn.TollId = TEXT("Dawn");
	Dawn.Trigger = EDABellTrigger::SunRises;
	Dawn.Strikes = 7;
	Dawn.GatherSeconds = 150.f;
	Dawn.bCallFromWork = true;
	Dawn.bCallFromHome = true;
	Dawn.IncenseSeconds = 180.f;
	Dawn.Notice = NSLOCTEXT("DarkAge", "BellDawnNotice", "The Ashen Bell rings in the dawn, and the town comes out to pray.");
	Tolls.Add(Dawn);

	FDABellToll Arrival;
	Arrival.TollId = TEXT("Arrival");
	Arrival.Trigger = EDABellTrigger::PlayerArrives;
	Arrival.Strikes = 3;
	Arrival.bCallFromWork = true;
	Arrival.IncenseSeconds = 90.f;
	Arrival.Notice = NSLOCTEXT("DarkAge", "BellArrivalNotice", "The Ashen Bell tolls. All over town, people stop what they are doing and make for the square.");
	Tolls.Add(Arrival);

	FDABellToll Hourly;
	Hourly.TollId = TEXT("Hour");
	Hourly.Trigger = EDABellTrigger::EveryHour;
	Hourly.bStrikeTheHour = true;
	Hourly.GatherSeconds = 60.f;
	Hourly.GatherShare = 0.4f;
	Tolls.Add(Hourly);
}

void ADATownBell::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADATownBell, Peal);
}

void ADATownBell::BeginPlay()
{
	Super::BeginPlay();
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	TArray<FSoftObjectPath> Installed;
	for (const TSoftObjectPtr<USoundBase>& Sound : StrikeSounds)
	{
		if (!Sound.IsNull() && FPackageName::DoesPackageExist(Sound.GetLongPackageName()))
		{
			Installed.Add(Sound.ToSoftObjectPath());
		}
	}
	if (Installed.Num() > 0)
	{
		SoundHandle = UAssetManager::GetStreamableManager().RequestAsyncLoad(Installed);
	}
	// A client can hear of the peal before it begins play, so the incense may already be lit.
	if (!bIncenseBurning)
	{
		SetIncense(false);
	}
}

void ADATownBell::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (HasAuthority())
	{
		SecondsSinceCheck += DeltaSeconds;
		if (SecondsSinceCheck >= CheckInterval)
		{
			SecondsSinceCheck = 0.f;
			CheckTolls();
		}
	}
	if (bPealShowing)
	{
		ShowPeal();
	}
}

// ---------------------------------------------------------------- server

void ADATownBell::CheckTolls()
{
	const UDAWorldEnvironmentSubsystem* Environments = UDAWorldEnvironmentSubsystem::Get(this);
	const ADAWorldEnvironment* Environment = Environments ? Environments->GetEnvironment() : nullptr;
	TOptional<FDABellMoment> Now;
	if (Environment)
	{
		const FDASkyState Sky = Environment->GetSkyState();
		Now.Emplace(FDABellMoment{Sky.DayNumber * 24.0 + Sky.WorldHour, Sky.SunElevationDegrees});
	}
	const TOptional<FDABellMoment> Before = LastLook;
	LastLook = Now;

	if (IsRinging())
	{
		NoteListeners();
		return;
	}
	for (const FDABellToll& Toll : Tolls)
	{
		const bool bArrival = Toll.Trigger == EDABellTrigger::PlayerArrives;
		const bool bDue = bArrival ? HasNewArrival(Toll) : Before && Now && FDABellLogic::IsDue(Toll, *Before, *Now, MaxLateHours);
		if (bDue && HasEnoughTownsfolk(Toll))
		{
			if (bArrival)
			{
				LastArrivalPeal = GetWorld()->GetTimeSeconds();
			}
			Ring(Toll);
			NoteListeners();
			return;
		}
	}
}

bool ADATownBell::HasNewArrival(const FDABellToll& Toll) const
{
	if (!Toll.bEnabled || (LastArrivalPeal && GetWorld()->GetTimeSeconds() - *LastArrivalPeal < Toll.ArrivalCooldownSeconds))
	{
		return false;
	}
	bool bFound = false;
	DATownBellPrivate::ForEachPlayerNear(*GetWorld(), GetActorLocation(), Toll.ArrivalRadius, [this, &Toll, &bFound](APawn&, APlayerState& Player)
	{
		bFound |= !Listeners.Contains(&Player) && (!Toll.bNewPlayersOnly || DATownBellPrivate::IsNewPlayer(Player));
	});
	return bFound;
}

void ADATownBell::NoteListeners()
{
	float Radius = 0.f;
	for (const FDABellToll& Toll : Tolls)
	{
		if (Toll.Trigger == EDABellTrigger::PlayerArrives)
		{
			Radius = FMath::Max(Radius, Toll.ArrivalRadius);
		}
	}
	for (auto It = Listeners.CreateIterator(); It; ++It)
	{
		if (!It->IsValid())
		{
			It.RemoveCurrent();
		}
	}
	DATownBellPrivate::ForEachPlayerNear(*GetWorld(), GetActorLocation(), Radius, [this](APawn&, APlayerState& Player)
	{
		Listeners.Add(&Player);
	});
}

bool ADATownBell::RingToll(FName TollId)
{
	const FDABellToll* Toll = Tolls.FindByPredicate([TollId](const FDABellToll& Each) { return Each.TollId == TollId; });
	if (!Toll || !HasAuthority() || IsRinging())
	{
		return false;
	}
	Ring(*Toll);
	return true;
}

void ADATownBell::Ring(const FDABellToll& Toll)
{
	const UWorld* World = GetWorld();
	const AGameStateBase* GameState = World->GetGameState();
	++Peal.Serial;
	Peal.StartSeconds = GameState ? GameState->GetServerWorldTimeSeconds() : World->GetTimeSeconds();
	Peal.Strikes = FDABellLogic::CountStrikes(Toll, LastLook ? LastLook->Hours : 0.0);
	Peal.StrikeInterval = Toll.StrikeInterval;
	Peal.IncenseSeconds = Toll.IncenseSeconds;
	ForceNetUpdate();
	OnRep_Peal();

	const FName Town = ResolveRegion();
	if (Toll.bGather)
	{
		if (UDASimulationNpcProxySubsystem* Bodies = UDASimulationNpcProxySubsystem::Get(this))
		{
			// The hour striking in the middle of dawn prayers does not send half the crowd home.
			const FDANpcGathering* Current = Bodies->FindGathering(Town);
			if (!Current || Current->Share <= Toll.GatherShare)
			{
				Bodies->CallGathering(Town, MakeGathering(Toll, Peal.Serial));
			}
		}
	}
	if (!Toll.Notice.IsEmpty())
	{
		DATownBellPrivate::ForEachPlayerNear(*World, GetActorLocation(), Toll.NoticeRadius, [&Toll](APawn& Pawn, APlayerState&)
		{
			if (UDAInteractionComponent* Interaction = UDAInteractionComponent::FindFor(&Pawn))
			{
				Interaction->ServerNotify(Toll.Notice);
			}
		});
	}
	UE_LOG(LogDALivelihoods, Log, TEXT("%s tolls %s for %s: %d strike(s)"), *GetName(), *Toll.TollId.ToString(), *Town.ToString(), Peal.Strikes);
}

FDANpcGathering ADATownBell::MakeGathering(const FDABellToll& Toll, int32 Serial) const
{
	FDANpcGathering Call;
	Call.Centre = GetActorTransform().TransformPosition(GatherPoint);
	Call.InnerRadius = GatherInnerRadius;
	Call.OuterRadius = GatherOuterRadius;
	Call.UntilSeconds = GetWorld()->GetTimeSeconds() + Toll.GatherSeconds;
	Call.Share = Toll.GatherShare;
	Call.bFromWork = Toll.bCallFromWork;
	Call.bFromHome = Toll.bCallFromHome;
	Call.Serial = Serial;
	return Call;
}

bool ADATownBell::HasEnoughTownsfolk(const FDABellToll& Toll) const
{
	if (Toll.MinTownsfolk <= 0)
	{
		return true;
	}
	const UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	const FName Town = ResolveRegion();
	if (!Sim || !Sim->IsSimulationRunning() || Town.IsNone())
	{
		return false;
	}
	// The same question every body will ask itself, so the count is of those who really come.
	const FDANpcGathering Call = MakeGathering(Toll, Peal.Serial + 1);
	TArray<FDANpcId> Living;
	Sim->GetSimulation().GatherAliveNpcsNear(GetActorLocation(), HearingDistance, Living);
	int32 Found = 0;
	for (const FDANpcId Id : Living)
	{
		const FDANpcRecord* Npc = Sim->GetSimulation().FindNpc(Id);
		if (!Npc || Npc->HomeRegion != Town)
		{
			continue;
		}
		const EDANpcBodyErrand Usual = FDANpcBodyErrands::Choose(Npc->Action, false);
		if (!Toll.bGather || FDANpcBodyErrands::AnswerCall(Usual, Call, static_cast<uint64>(Id.Value)) == EDANpcBodyErrand::Gather)
		{
			if (++Found >= Toll.MinTownsfolk)
			{
				return true;
			}
		}
	}
	return false;
}

FName ADATownBell::ResolveRegion() const
{
	if (!Region.IsNone())
	{
		return Region;
	}
	const ADASettlement* Settlement = ADASettlement::FindNearest(this, GetActorLocation());
	return Settlement ? Settlement->GetRegion() : NAME_None;
}

// ---------------------------------------------------------------- every machine

double ADATownBell::GetPealElapsed() const
{
	const UWorld* World = GetWorld();
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	return World ? (GameState ? GameState->GetServerWorldTimeSeconds() : World->GetTimeSeconds()) - Peal.StartSeconds : 0.0;
}

bool ADATownBell::IsRinging() const
{
	return Peal.Serial > 0 && GetPealElapsed() < FDABellLogic::RingSeconds(Peal.Strikes, Peal.StrikeInterval);
}

TArray<FName> ADATownBell::GetTollIds() const
{
	TArray<FName> Ids;
	for (const FDABellToll& Toll : Tolls)
	{
		Ids.Add(Toll.TollId);
	}
	return Ids;
}

void ADATownBell::OnRep_Peal()
{
	if (Peal.Serial <= 0 || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	StrikesShown = FDABellLogic::StrikesBy(GetPealElapsed() - DATownBellPrivate::LateSeconds, Peal.Strikes, Peal.StrikeInterval);
	bPealShowing = true;
	SetActorTickInterval(0.f);
}

void ADATownBell::ShowPeal()
{
	const double Elapsed = GetPealElapsed();
	const int32 Due = FDABellLogic::StrikesBy(Elapsed, Peal.Strikes, Peal.StrikeInterval);
	if (Due > StrikesShown)
	{
		// After a hitch several can be due: one sound says enough.
		StrikesShown = Due;
		OnStruckNative.Broadcast(*this);
		OnStruck.Broadcast(Due, Peal.Strikes);
	}
	Swing->SetRelativeRotation(FRotator(FDABellLogic::SwingDegrees(Elapsed, Peal.Strikes, Peal.StrikeInterval, SwingDegrees, SettleSeconds), 0.f, 0.f));

	const bool bBurning = Elapsed < Peal.IncenseSeconds;
	if (bBurning != bIncenseBurning)
	{
		SetIncense(bBurning);
	}
	const bool bSwinging = Elapsed < FDABellLogic::RingSeconds(Peal.Strikes, Peal.StrikeInterval) + SettleSeconds;
	if (!bSwinging)
	{
		SetActorTickInterval(DATownBellPrivate::IdleTickInterval);
		bPealShowing = bBurning;
	}
}

void ADATownBell::SetIncense(bool bBurning)
{
	bIncenseBurning = bBurning;
	for (const TSoftObjectPtr<AActor>& Effect : IncenseEffects)
	{
		if (const AActor* Actor = Effect.Get())
		{
			// Cascade and Niagara both start and stop through these, so neither one's headers are needed.
			Actor->ForEachComponent<USceneComponent>(false, [bBurning](USceneComponent* Component)
			{
				if (bBurning)
				{
					Component->Activate(true);
				}
				else
				{
					Component->Deactivate();
				}
			});
		}
	}
}

USoundBase* ADATownBell::PickStrikeSound() const
{
	TArray<USoundBase*, TInlineAllocator<4>> Loaded;
	for (const TSoftObjectPtr<USoundBase>& Sound : StrikeSounds)
	{
		if (USoundBase* Asset = Sound.Get())
		{
			Loaded.Add(Asset);
		}
	}
	return Loaded.Num() > 0 ? Loaded[FMath::RandHelper(Loaded.Num())] : nullptr;
}

FVector ADATownBell::GetSoundLocation() const
{
	return Swing->GetComponentLocation();
}

// ---------------------------------------------------------------- console

#if !UE_BUILD_SHIPPING
namespace DATownBellPrivate
{
	void RingCommandHandler(const TArray<FString>& Args, UWorld* World)
	{
		if (!World || World->GetNetMode() == NM_Client)
		{
			UE_LOG(LogDALivelihoods, Warning, TEXT("DA.Bell.Ring works on the server only."));
			return;
		}
		for (TActorIterator<ADATownBell> It(World); It; ++It)
		{
			const TArray<FName> Ids = It->GetTollIds();
			const FName TollId = Args.Num() > 0 ? FName(*Args[0]) : (Ids.Num() > 0 ? Ids[0] : NAME_None);
			if (!It->RingToll(TollId))
			{
				UE_LOG(LogDALivelihoods, Warning, TEXT("%s has no toll \"%s\" or is ringing. It has: %s"), *It->GetName(), *TollId.ToString(),
					*FString::JoinBy(Ids, TEXT(", "), [](const FName Id) { return Id.ToString(); }));
			}
		}
	}

	FAutoConsoleCommandWithWorldAndArgs RingCommand(
		TEXT("DA.Bell.Ring"), TEXT("DA.Bell.Ring [Toll]: rings every town bell now (Dawn, Arrival, Hour; the first if none is given). Server only."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&RingCommandHandler), ECVF_Cheat);
}
#endif

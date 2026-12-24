// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Fishing/DAFishingSpot.h"
#include "Components/StaticMeshComponent.h"
#include "Crafting/DAQualityEffects.h"
#include "DALivelihoodTime.h"
#include "DALivelihoods.h"
#include "DAPlayerState.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Gathering/DAGathering.h"
#include "Items/DAEquipmentComponent.h"
#include "Items/DAInventory.h"
#include "Items/DAInventoryComponent.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Items/DAItemTags.h"
#include "Net/UnrealNetwork.h"
#include "Skills/DASkillActivities.h"
#include "Skills/DASkillComponent.h"
#include "Skills/DASkillLogic.h"
#include "Weather/DAWeatherEffectsSettings.h"
#include "World/DAWorldEnvironment.h"

#define LOCTEXT_NAMESPACE "DAFishingSpot"

namespace DAFishingSpotPrivate
{
	const FName Skill(TEXT("Skill_Fishing"));

	void Tell(const ADAPlayerState& Player, const FText& Text, bool bBad = false)
	{
		if (UDAInteractionComponent* Interaction = Player.FindComponentByClass<UDAInteractionComponent>())
		{
			Interaction->ServerNotify(Text, bBad);
		}
	}
}

ADAFishingSpot::ADAFishingSpot()
{
	// Ticks on the server only while a line is out.
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	bReplicates = true;
	SetNetUpdateFrequency(10.f);
	SetMinNetUpdateFrequency(1.f);
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
}

void ADAFishingSpot::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADAFishingSpot, Anglers);
}

void ADAFishingSpot::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority())
	{
		Stock.Fish = MaxFish;
		Stock.AsOfHours = DALivelihoodTime::GetWorldHours(this);
		Rolls.GenerateNewSeed();
	}
}

int32 ADAFishingSpot::FindAngler(const APlayerState* Player) const
{
	return Player ? Anglers.IndexOfByPredicate([Player](const FDAAngler& Angler) { return Angler.Player == Player; }) : INDEX_NONE;
}

FText ADAFishingSpot::GetInteractionPrompt(const APawn* Interactor) const
{
	const int32 Index = FindAngler(Interactor ? Interactor->GetPlayerState() : nullptr);
	if (Index == INDEX_NONE)
	{
		return LOCTEXT("PromptCast", "Cast a line");
	}
	return Anglers[Index].Phase == EDAAnglerPhase::Bite ? LOCTEXT("PromptStrike", "Strike!") : LOCTEXT("PromptWait", "Pull in the line (wait for a bite)");
}

void ADAFishingSpot::OnInteractLocal(APawn* Interactor)
{
	if (UDAInteractionComponent* Interaction = UDAInteractionComponent::FindFor(Interactor))
	{
		Interaction->RequestInteract(this);
	}
}

EDAInteractResult ADAFishingSpot::ServerInteract(ADAPlayerState& Player, APawn& Pawn)
{
	if (!HasAuthority())
	{
		return EDAInteractResult::InvalidTarget;
	}
	const int32 Index = FindAngler(&Player);
	if (Index == INDEX_NONE)
	{
		return Cast(Player);
	}
	const bool bBite = Anglers[Index].Phase == EDAAnglerPhase::Bite;
	PullIn(Index);
	if (bBite && CanHoldLine(&Player))
	{
		return Land(Player);
	}
	DAFishingSpotPrivate::Tell(Player, LOCTEXT("PulledIn", "You pull in an empty line."));
	return EDAInteractResult::Ok;
}

EDAInteractResult ADAFishingSpot::Cast(ADAPlayerState& Player)
{
	if (!CanHoldLine(&Player))
	{
		return EDAInteractResult::MissingRequirement;
	}
	FDAFishingLogic::Restock(Stock, MaxFish, HoursPerFish, DALivelihoodTime::GetWorldHours(this));
	// Every line already out has a claim on a fish.
	if (Stock.Fish - Anglers.Num() < 1.0)
	{
		return EDAInteractResult::NotAvailable;
	}

	const UDAEquipmentComponent* Equipment = Player.GetEquipmentComponent();
	const FDAQualityEffects& Quality = FDAQualityEffects::Get();
	const float ToolSpeed = Quality.Multiplier(Quality.GatherSpeed, Equipment->GetEquipment().GetProvenance(Equipment->GetWieldedWeaponSlot()));

	FDAAngler& Angler = Anglers.AddDefaulted_GetRef();
	Angler.Player = &Player;
	FLine& Line = Lines.AddDefaulted_GetRef();
	Line.BiteAt = GetWorld()->GetTimeSeconds() + FDAFishingLogic::SecondsToBite(GetConditions(), ToolSpeed, Rolls.FRand());
	Line.GoneAt = Line.BiteAt + StrikeSeconds;
	SetActorTickEnabled(true);
	DAFishingSpotPrivate::Tell(Player, LOCTEXT("Cast", "You cast your line. Wait for the bite, then strike."));
	return EDAInteractResult::Ok;
}

EDAInteractResult ADAFishingSpot::Land(ADAPlayerState& Player)
{
	const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this);
	UDAInventoryComponent* Inventory = Player.GetInventoryComponent();
	UDASkillComponent* Skills = Player.GetSkillComponent();
	const float Level = Skills ? Skills->GetEffectiveSkillLevel(DAFishingSpotPrivate::Skill) : 0.f;
	const FDAFishSpecies* Fish = FDAFishingLogic::PickSpecies(Water, GetConditions(), Level, Rolls.FRand());
	if (!Catalog || !Inventory || !Fish || !Catalog->FindItemDefinition(Fish->ItemId))
	{
		return EDAInteractResult::InvalidTarget;
	}

	const FName Activity = DASkillActivities::ForGather(Fish->Activity);
	const float Bonus = Skills ? Skills->GetEffect(EDASkillEffect::GatherYield, MakeArrayView(&Activity, 1)) : 0.f;
	const int32 Count = FDASkillLogic::ScaleYield(Rolls.RandRange(Fish->MinCount, Fish->MaxCount), Bonus, Rolls.FRand());

	FDAInventory Updated = Inventory->GetInventory();
	const TArray<FDAItemAmount> Caught = {FDAItemAmount(Fish->ItemId, Count)};
	if (Updated.Exchange(*Catalog, TArray<FDAItemAmount>(), Caught) != EDAInventoryResult::Success
		|| Inventory->CommitServerInventory(Updated) != EDAInventoryResult::Success)
	{
		return EDAInteractResult::NoRoom;
	}

	Stock.Fish = FMath::Max(0.0, Stock.Fish - 1.0);
	if (Skills)
	{
		// The spot is the source, so moving along the bank teaches more than sitting in one place.
		Skills->ServerRecordUse(MakeArrayView(&Activity, 1), -1.f, 1.f, GetFName());
	}
	DAFishingSpotPrivate::Tell(Player, Fish->Caught);
	UE_LOG(LogDALivelihoods, Verbose, TEXT("%s landed %d x %s (%s) at %s"), *Player.GetPlayerName(), Count, *Fish->ItemId.ToString(), *Fish->SpeciesId.ToString(), *GetName());
	return EDAInteractResult::Ok;
}

void ADAFishingSpot::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!HasAuthority())
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	for (int32 Index = Anglers.Num() - 1; Index >= 0; --Index)
	{
		const ADAPlayerState* Player = ::Cast<ADAPlayerState>(Anglers[Index].Player);
		if (!CanHoldLine(Player))
		{
			// Walked off, put the rod away, died or left.
			PullIn(Index);
		}
		else if (Now >= Lines[Index].GoneAt)
		{
			PullIn(Index);
			DAFishingSpotPrivate::Tell(*Player, LOCTEXT("GotAway", "Too slow. It took the bait and went."), true);
		}
		else if (Now >= Lines[Index].BiteAt && Anglers[Index].Phase == EDAAnglerPhase::Waiting)
		{
			Anglers[Index].Phase = EDAAnglerPhase::Bite;
			ForceNetUpdate();
			DAFishingSpotPrivate::Tell(*Player, LOCTEXT("Bite", "A bite! Strike!"));
		}
	}
}

void ADAFishingSpot::PullIn(int32 Index)
{
	Anglers.RemoveAt(Index);
	Lines.RemoveAt(Index);
	SetActorTickEnabled(!Anglers.IsEmpty());
	ForceNetUpdate();
}

bool ADAFishingSpot::CanHoldLine(const APlayerState* Player) const
{
	const ADAPlayerState* Angler = ::Cast<ADAPlayerState>(Player);
	const APawn* Pawn = Angler ? Angler->GetPawn() : nullptr;
	const UDAEquipmentComponent* Equipment = Angler ? Angler->GetEquipmentComponent() : nullptr;
	const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this);
	if (!Pawn || !Equipment || !Catalog || FVector::Dist(Pawn->GetActorLocation(), GetActorLocation()) > GetServerInteractRange())
	{
		return false;
	}
	return FDAGatherLogic::HasTool(*Catalog, Equipment->GetEquipment().GetItem(Equipment->GetWieldedWeaponSlot()), DAItemTags::Item_Tool_Fishing);
}

FDAFishingConditions ADAFishingSpot::GetConditions() const
{
	FDAFishingConditions Out;
	const UDAWorldEnvironmentSubsystem* Subsystem = UDAWorldEnvironmentSubsystem::Get(this);
	ADAWorldEnvironment* Environment = Subsystem ? Subsystem->GetEnvironment() : nullptr;
	if (!Environment)
	{
		return Out;
	}
	const FDASkyState Sky = Environment->GetSkyState();
	Out.Phase = Sky.Phase;
	Out.Season = Sky.Season;
	// Only a region already there: asking for a new one would start weather in it.
	const TArray<FName> Known = Environment->GetWeatherRegions();
	const FName Wanted = GetDefault<UDAWeatherEffectsSettings>()->WeatherRegion;
	FDAWeatherReport Report;
	if (!Known.IsEmpty() && Environment->GetWeather(Known.Contains(Wanted) ? Wanted : Known[0], Report))
	{
		Out.Rain = Report.Look.Rain;
		Out.Lightning = Report.Look.Lightning;
	}
	return Out;
}

#undef LOCTEXT_NAMESPACE

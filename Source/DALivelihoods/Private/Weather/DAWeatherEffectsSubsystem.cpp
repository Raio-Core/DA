// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Weather/DAWeatherEffectsSubsystem.h"
#include "AbilitySystemComponent.h"
#include "Crafting/DACraftingStation.h"
#include "DAGameplayTags.h"
#include "DAPlayerState.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "Items/DAConsumable.h"
#include "Items/DAEquipmentComponent.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Items/DAItemDefinition.h"
#include "Perishables/DAPerishables.h"
#include "TimerManager.h"
#include "Weather/DAHeatSourceComponent.h"
#include "Weather/DAWeatherEffectsSettings.h"
#include "Weather/DAWeatherEffectsTags.h"
#include "Weather/DAWeatherExposureEffect.h"
#include "Weather/DAWeatherStatusComponent.h"
#include "World/DAWorldEnvironment.h"

UDAWeatherEffectsSubsystem* UDAWeatherEffectsSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDAWeatherEffectsSubsystem>() : nullptr;
}

bool UDAWeatherEffectsSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && Super::ShouldCreateSubsystem(Outer);
}

void UDAWeatherEffectsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	if (UDAEnvironmentSensesSubsystem* SensesSubsystem = Collection.InitializeDependency<UDAEnvironmentSensesSubsystem>())
	{
		TWeakObjectPtr<const UDAWeatherEffectsSubsystem> WeakThis(this);
		SensesSubsystem->RegisterProvider(this, [WeakThis](const FVector& Location)
		{
			const UDAWeatherEffectsSubsystem* Self = WeakThis.Get();
			return Self ? Self->GetSenses(Location) : FDAEnvironmentSenses();
		});
	}
}

void UDAWeatherEffectsSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	const UDAWeatherEffectsSettings* Settings = GetDefault<UDAWeatherEffectsSettings>();
	bHasLands = Settings->LandLevels.Contains(FName(*UWorld::RemovePIEPrefix(InWorld.GetMapName())));
	if (InWorld.GetNetMode() == NM_Client)
	{
		return;
	}
	LastStepTime = InWorld.GetTimeSeconds();
	ConsumedHandle = FDAConsumables::OnConsumedNative.AddUObject(this, &UDAWeatherEffectsSubsystem::HandleConsumed);
	InWorld.GetTimerManager().SetTimer(StepTimer, this, &UDAWeatherEffectsSubsystem::StepPlayers, FMath::Max(0.1f, Settings->CheckSeconds), true);
}

void UDAWeatherEffectsSubsystem::Deinitialize()
{
	FDAConsumables::OnConsumedNative.Remove(ConsumedHandle);
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(StepTimer);
		if (UDAEnvironmentSensesSubsystem* SensesSubsystem = World->GetSubsystem<UDAEnvironmentSensesSubsystem>())
		{
			SensesSubsystem->UnregisterProvider(this);
		}
	}
	Players.Reset();
	HeatSources.Reset();
	Super::Deinitialize();
}

void UDAWeatherEffectsSubsystem::RegisterHeatSource(UDAHeatSourceComponent* Source)
{
	HeatSources.AddUnique(TWeakObjectPtr<UDAHeatSourceComponent>(Source));
}

void UDAWeatherEffectsSubsystem::UnregisterHeatSource(UDAHeatSourceComponent* Source)
{
	HeatSources.Remove(TWeakObjectPtr<UDAHeatSourceComponent>(Source));
}

// ---- Reading the weather ----

const FDAWeatherLand* UDAWeatherEffectsSubsystem::FindLand(const FVector& Location) const
{
	return bHasLands ? GetDefault<UDAWeatherEffectsSettings>()->FindLand(Location) : nullptr;
}

FName UDAWeatherEffectsSubsystem::GetBiome(const FVector& Location) const
{
	const FDAWeatherLand* Land = FindLand(Location);
	return Land ? Land->Biome : GetDefault<UDAWeatherEffectsSettings>()->DefaultBiome;
}

const FDAWeatherEffectRules& UDAWeatherEffectsSubsystem::GetRules(FName Biome) const
{
	const UWorld* World = GetWorld();
	const double Now = World ? World->GetRealTimeSeconds() : 0.0;
	if (RulesTime < 0.0 || Now - RulesTime >= 1.0)
	{
		RulesByBiome.Reset();
		RulesTime = Now;
	}
	if (const FDAWeatherEffectRules* Known = RulesByBiome.Find(Biome))
	{
		return *Known;
	}
	return RulesByBiome.Add(Biome, GetDefault<UDAWeatherEffectsSettings>()->MakeRules(Biome));
}

bool UDAWeatherEffectsSubsystem::GetLook(FDAWeatherLook& OutLook) const
{
	const UDAWeatherEffectsSettings* Settings = GetDefault<UDAWeatherEffectsSettings>();
	const UDAWorldEnvironmentSubsystem* EnvironmentSubsystem = UDAWorldEnvironmentSubsystem::Get(this);
	ADAWorldEnvironment* Environment = EnvironmentSubsystem ? EnvironmentSubsystem->GetEnvironment() : nullptr;
	if (!Settings->bEnabled || !Environment)
	{
		return false;
	}
	// Only a region already there: asking the server for a new one would start weather in it.
	const TArray<FName> Known = Environment->GetWeatherRegions();
	if (Known.IsEmpty())
	{
		return false;
	}
	FDAWeatherReport Report;
	if (!Environment->GetWeather(Known.Contains(Settings->WeatherRegion) ? Settings->WeatherRegion : Known[0], Report))
	{
		return false;
	}
	OutLook = Report.Look;
	return true;
}

bool UDAWeatherEffectsSubsystem::GetPlace(const FVector& Location, FPlace& OutPlace) const
{
	if (!GetLook(OutPlace.Look))
	{
		return false;
	}
	const FDASkyState Sky = UDAWorldEnvironmentSubsystem::Get(this)->GetEnvironment()->GetSkyState();
	const FDAWeatherLand* Land = FindLand(Location);
	OutPlace.Rules = GetRules(GetBiome(Location));
	OutPlace.AirC = FDAWeatherEffects::AirTemperature(OutPlace.Rules.Temperature, Sky.Season, OutPlace.Look, Sky.Daylight, Land ? Land->Id : NAME_None);
	return true;
}

FDAEnvironmentSenses UDAWeatherEffectsSubsystem::GetSenses(const FVector& Location) const
{
	FDAWeatherLook Look;
	return GetLook(Look) ? FDAWeatherEffects::Senses(GetRules(GetBiome(Location)).Senses, Look) : FDAEnvironmentSenses();
}

bool UDAWeatherEffectsSubsystem::GetAirTemperature(const FVector& Location, float& OutAirC) const
{
	FPlace Place;
	if (!GetPlace(Location, Place))
	{
		return false;
	}
	OutAirC = Place.AirC;
	return true;
}

void UDAWeatherEffectsSubsystem::AgeFood(FDAPerishableLedger& Ledger, const FVector& Location, double ElapsedHours, double NowHours) const
{
	FPlace Place;
	if (!GetPlace(Location, Place))
	{
		return;
	}
	const FDAWeatherSpoilRules& Spoilage = Place.Rules.Spoilage;
	const float Rate = FDAWeatherEffects::SpoilRate(Spoilage, Place.AirC);
	const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this);
	FDAWeatherEffects::AgeLedger(Ledger, ElapsedHours, NowHours, [&Spoilage, Rate, Catalog](FName ItemId)
	{
		const UDAItemDefinition* Item = Catalog ? Catalog->FindItemDefinition(ItemId) : nullptr;
		const bool bPreserved = Spoilage.PreservedItems.Contains(ItemId) || (Item && Item->ItemTags.HasTag(DAWeatherEffectsTags::Item_Trait_Preserved));
		return bPreserved ? FDAWeatherEffects::PreservedSpoilRate(Rate) : Rate;
	});
}

// ---- Exposure (server) ----

FDAWeatherExposure UDAWeatherEffectsSubsystem::GetExposure(const APlayerState* Player) const
{
	const FPlayerExposure* Found = Players.Find(Player);
	return Found ? Found->State : FDAWeatherExposure();
}

void UDAWeatherEffectsSubsystem::SetExposure(APlayerState* Player, FDAWeatherExposure Exposure)
{
	const UWorld* World = GetWorld();
	if (!Player || !World || World->GetNetMode() == NM_Client)
	{
		return;
	}
	FDAWeatherExposure& State = Players.FindOrAdd(Player).State;
	State.Chill = FMath::Clamp(Exposure.Chill, 0.f, 1.f);
	State.Wetness = FMath::Clamp(Exposure.Wetness, 0.f, 1.f);
}

void UDAWeatherEffectsSubsystem::StepPlayers()
{
	const UWorld* World = GetWorld();
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	if (!GameState)
	{
		return;
	}
	const double Now = World->GetTimeSeconds();
	const float DeltaSeconds = static_cast<float>(Now - LastStepTime);
	LastStepTime = Now;

	for (APlayerState* PlayerState : GameState->PlayerArray)
	{
		ADAPlayerState* Player = Cast<ADAPlayerState>(PlayerState);
		if (UAbilitySystemComponent* ASC = Player ? Player->GetAbilitySystemComponent() : nullptr)
		{
			StepPlayer(*Player, *ASC, Players.FindOrAdd(Player), DeltaSeconds);
		}
	}
	for (auto It = Players.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			It.RemoveCurrent();
		}
	}
}

void UDAWeatherEffectsSubsystem::StepPlayer(ADAPlayerState& Player, UAbilitySystemComponent& ASC, FPlayerExposure& Exposure, float DeltaSeconds) const
{
	const APawn* Pawn = Player.GetPawn();
	FPlace Place;
	if (!Pawn || ASC.HasMatchingGameplayTag(DAGameplayTags::State_Dead) || !GetPlace(Pawn->GetActorLocation(), Place))
	{
		// Dead, between bodies or no weather: the next life starts warm and dry.
		Exposure.State = FDAWeatherExposure();
		ApplyModifiers(ASC, Exposure, FDAWeatherModifiers());
		UpdateStatus(Player, Exposure.State, false, false);
		return;
	}

	const bool bFalling = Place.Look.Rain > 0.f || Place.Look.Snow > 0.f;
	const bool bRoofed = bFalling && IsUnderRoof(Place.Rules.Exposure, *Pawn);
	if (Place.Rules.bExposureEnabled)
	{
		const FDAExposureInput Input = MakeInput(Player, ASC, *Pawn, Place, bRoofed);
		FDAWeatherEffects::StepExposure(Place.Rules.Exposure, Exposure.State, Input, DeltaSeconds);
		UpdateStatus(Player, Exposure.State, Input.HeatWarmthC > 0.f, Input.bHotFood);
	}
	else
	{
		Exposure.State = FDAWeatherExposure();
		UpdateStatus(Player, Exposure.State, false, false);
	}
	ApplyModifiers(ASC, Exposure, FDAWeatherEffects::Modifiers(Place.Rules, Exposure.State, bRoofed ? 0.f : Place.Look.Snow));
}

FDAExposureInput UDAWeatherEffectsSubsystem::MakeInput(const ADAPlayerState& Player, const UAbilitySystemComponent& ASC, const APawn& Pawn,
	const FPlace& Place, bool bRoofed) const
{
	const FDAExposureRules& Rules = Place.Rules.Exposure;
	FDAExposureInput Input;
	Input.AirC = Place.AirC;
	Input.Precipitation = bRoofed ? 0.f : FDAWeatherEffects::Precipitation(Rules, Place.Look);
	Input.HeatWarmthC = GetHeatAt(Rules, Pawn.GetActorLocation());
	Input.bHotFood = ASC.HasMatchingGameplayTag(DAGameplayTags::Status_Weather_HotFood);

	// Only gear that grants its stats keeps anyone warm, so a cloak in a Tether slot is not a second cloak.
	const UDAEquipmentComponent* Equipment = Player.GetEquipmentComponent();
	const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this);
	if (Equipment && Catalog)
	{
		TArray<bool> Active;
		Equipment->GetEquipment().GetStatActiveSlots(*Catalog, Equipment->GetLayout(), Active);
		TArray<TPair<FName, FGameplayTagContainer>> Worn;
		for (int32 Slot = 0; Slot < Active.Num(); ++Slot)
		{
			const UDAItemDefinition* Item = Active[Slot] ? Catalog->FindItemDefinition(Equipment->GetEquippedItem(Slot)) : nullptr;
			if (Item)
			{
				Worn.Emplace(Equipment->GetEquippedItem(Slot), Item->ItemTags);
			}
		}
		FDAWeatherEffects::ClothingTotals(Rules, Worn, Input.ClothingWarmthC, Input.Waterproofing);
	}
	return Input;
}

float UDAWeatherEffectsSubsystem::GetHeatAt(const FDAExposureRules& Rules, const FVector& Location) const
{
	float Best = 0.f;
	for (const TWeakObjectPtr<UDAHeatSourceComponent>& Weak : HeatSources)
	{
		const UDAHeatSourceComponent* Source = Weak.Get();
		const AActor* SourceOwner = Source ? Source->GetOwner() : nullptr;
		if (SourceOwner && Source->bLit && FVector::DistSquared(SourceOwner->GetActorLocation(), Location) <= FMath::Square(static_cast<double>(Source->Radius)))
		{
			Best = FMath::Max(Best, Source->WarmthC);
		}
	}
	for (TActorIterator<ADACraftingStation> It(GetWorld()); It; ++It)
	{
		const FGameplayTag StationTag = It->GetStationTag();
		const double DistSquared = FVector::DistSquared(It->GetActorLocation(), Location);
		for (const FDAHeatStationRule& Station : Rules.HeatStations)
		{
			if (Station.StationTag.IsValid() && StationTag.MatchesTag(Station.StationTag) && DistSquared <= FMath::Square(static_cast<double>(Station.Radius)))
			{
				Best = FMath::Max(Best, Station.WarmthC);
			}
		}
	}
	return Best;
}

bool UDAWeatherEffectsSubsystem::IsUnderRoof(const FDAExposureRules& Rules, const APawn& Pawn) const
{
	const UWorld* World = GetWorld();
	if (!Rules.bRoofShelters || Rules.RoofHeight <= 0.f || !World)
	{
		return false;
	}
	const FVector Head = Pawn.GetPawnViewLocation();
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(DAWeatherRoof), false, &Pawn);
	return World->LineTraceTestByChannel(Head, Head + FVector(0.0, 0.0, Rules.RoofHeight), ECC_Visibility, Params);
}

void UDAWeatherEffectsSubsystem::HandleConsumed(UAbilitySystemComponent& User, const FDAConsumableStats& Stats)
{
	// Every world in the process hears about it: only this world's players count.
	APlayerState* Player = Cast<APlayerState>(User.GetOwnerActor());
	FPlayerExposure* Exposure = Player && Player->GetWorld() == GetWorld() && Stats.WarmSeconds > 0.f ? Players.Find(Player) : nullptr;
	if (!Exposure)
	{
		return;
	}
	const APawn* Pawn = Player->GetPawn();
	const FDAWeatherEffectRules& Rules = GetRules(Pawn ? GetBiome(Pawn->GetActorLocation()) : NAME_None);
	Exposure->State.Chill = FMath::Max(0.f, Exposure->State.Chill - FMath::Max(0.f, Rules.Exposure.HotFoodChillCure));

	// Felt at once rather than at the next check. Eating does not change the snow underfoot.
	FDAWeatherModifiers Wanted = FDAWeatherEffects::Modifiers(Rules, Exposure->State, 0.f);
	Wanted.MoveSpeed = Exposure->Applied.MoveSpeed;
	ApplyModifiers(User, *Exposure, Wanted);
	const UDAWeatherStatusComponent* Status = Player->FindComponentByClass<UDAWeatherStatusComponent>();
	UpdateStatus(*Player, Exposure->State, Status && Status->IsNearFire(), true);
}

void UDAWeatherEffectsSubsystem::UpdateStatus(APlayerState& Player, const FDAWeatherExposure& State, bool bNearFire, bool bHotFood)
{
	UDAWeatherStatusComponent* Status = Player.FindComponentByClass<UDAWeatherStatusComponent>();
	if (!Status)
	{
		if (State.Chill <= 0.f && State.Wetness <= 0.f && !bNearFire && !bHotFood)
		{
			return;
		}
		Status = NewObject<UDAWeatherStatusComponent>(&Player, TEXT("WeatherStatusComponent"));
		Status->SetIsReplicated(true);
		Status->RegisterComponent();
	}
	Status->ServerSet(State, bNearFire, bHotFood);
}

void UDAWeatherEffectsSubsystem::ApplyModifiers(UAbilitySystemComponent& ASC, FPlayerExposure& Exposure, const FDAWeatherModifiers& Wanted)
{
	using namespace DAWeatherEffectsTags;
	// Something else may have cleared the player's effects since.
	const bool bHasEffect = Exposure.Effect.IsValid() && ASC.GetActiveGameplayEffect(Exposure.Effect) != nullptr;
	if (Wanted.IsNeutral())
	{
		if (bHasEffect)
		{
			ASC.RemoveActiveGameplayEffect(Exposure.Effect);
		}
		Exposure.Effect.Invalidate();
	}
	else if (!bHasEffect)
	{
		const FGameplayEffectSpecHandle Spec = ASC.MakeOutgoingSpec(UDAGE_WeatherExposure::StaticClass(), 1.f, ASC.MakeEffectContext());
		if (!Spec.IsValid())
		{
			return;
		}
		Spec.Data->SetSetByCallerMagnitude(Data_Weather_StaminaRegen, Wanted.StaminaRegen);
		Spec.Data->SetSetByCallerMagnitude(Data_Weather_MaxStamina, Wanted.MaxStamina);
		Spec.Data->SetSetByCallerMagnitude(Data_Weather_MoveSpeed, Wanted.MoveSpeed);
		Exposure.Effect = ASC.ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());
	}
	else if (!(Exposure.Applied == Wanted))
	{
		TMap<FGameplayTag, float> Magnitudes;
		Magnitudes.Add(Data_Weather_StaminaRegen.GetTag(), Wanted.StaminaRegen);
		Magnitudes.Add(Data_Weather_MaxStamina.GetTag(), Wanted.MaxStamina);
		Magnitudes.Add(Data_Weather_MoveSpeed.GetTag(), Wanted.MoveSpeed);
		ASC.UpdateActiveGameplayEffectSetByCallerMagnitudes(Exposure.Effect, Magnitudes);
	}
	Exposure.Applied = Wanted;
}

// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// What weather does to players: exposure, stamina, arrows, snow, food, biomes and the effect that carries it.
// Run: Automation RunTests DA.Livelihoods.WeatherEffects

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DAAbilitySystemComponent.h"
#include "DAAttributeSet.h"
#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Perishables/DAPerishables.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Tests/DALivelihoodTestCatalog.h"
#include "Weather/DAWeatherEffects.h"
#include "Weather/DAWeatherEffectsSettings.h"
#include "Weather/DAWeatherEffectsTags.h"
#include "Weather/DAWeatherExposureEffect.h"
#include "Weather/DAWeatherStatusComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAWeatherExposureTest, "DA.Livelihoods.WeatherEffects.ColdBuildsUpAndWearsOff", DALivelihoodTests::Flags)
bool FDAWeatherExposureTest::RunTest(const FString& Parameters)
{
	const FDAWeatherEffectRules Rules;
	FDAWeatherExposure State;
	FDAExposureInput Mild;
	Mild.AirC = 15.f;
	FDAWeatherEffects::StepExposure(Rules.Exposure, State, Mild, 600.f);
	TestTrue(TEXT("Mild and dry changes nothing"), FDAWeatherEffects::Modifiers(Rules, State, 0.f).IsNeutral());

	FDAExposureInput Freezing;
	Freezing.AirC = -20.f;
	FDAWeatherEffects::StepExposure(Rules.Exposure, State, Freezing, 10.f);
	const float Early = State.Chill;
	TestTrue(TEXT("Cold creeps in"), Early > 0.f && Early < 0.5f);
	FDAWeatherEffects::StepExposure(Rules.Exposure, State, Freezing, 120.f);
	TestEqual(TEXT("and builds to full"), State.Chill, 1.f);
	const FDAWeatherModifiers Cold = FDAWeatherEffects::Modifiers(Rules, State, 0.f);
	TestEqual(TEXT("Half the stamina regen"), Cold.StaminaRegen, 0.5f);
	TestEqual(TEXT("Less max stamina"), Cold.MaxStamina, 0.7f);
	TestEqual(TEXT("Cold alone does not slow"), Cold.MoveSpeed, 1.f);

	FDAExposureInput Dressed = Freezing;
	Dressed.ClothingWarmthC = 14.f;
	TestTrue(TEXT("Clothes help"), FDAWeatherEffects::TargetChill(Rules.Exposure, FDAWeatherEffects::FeelsLike(Rules.Exposure, State, Dressed)) < 1.f);

	FDAWeatherEffects::StepExposure(Rules.Exposure, State, Mild, 60.f);
	TestEqual(TEXT("It wears off in the warm"), State.Chill, 0.f);

	FDAExposureInput Rain = Mild;
	Rain.Precipitation = 1.f;
	FDAWeatherEffects::StepExposure(Rules.Exposure, State, Rain, 200.f);
	TestEqual(TEXT("Rain soaks"), State.Wetness, 1.f);
	Rain.HeatWarmthC = 12.f;
	FDAWeatherEffects::StepExposure(Rules.Exposure, State, Rain, 60.f);
	TestEqual(TEXT("A fire dries"), State.Wetness, 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAWeatherSnowAndArrowsTest, "DA.Livelihoods.WeatherEffects.SnowSlowsAndRainSpoilsAim", DALivelihoodTests::Flags)
bool FDAWeatherSnowAndArrowsTest::RunTest(const FString& Parameters)
{
	const FDAWeatherEffectRules Rules;
	const FDAWeatherExposure Warm;
	TestEqual(TEXT("No snow, no slowing"), FDAWeatherEffects::Modifiers(Rules, Warm, 0.f).MoveSpeed, 1.f);
	TestEqual(TEXT("Heaviest snow"), FDAWeatherEffects::Modifiers(Rules, Warm, 1.f).MoveSpeed, 0.75f);

	const FDAEnvironmentSenses Clear = FDAWeatherEffects::Senses(Rules.Senses, FDAWeatherLook::Default(EDAWeatherState::Clear));
	TestEqual(TEXT("Clear: true aim"), Clear.GetAimSpread(4600.f), 0.f);
	TestEqual(TEXT("Clear: full speed"), Clear.ProjectileSpeed, 1.f);

	const FDAEnvironmentSenses Storm = FDAWeatherEffects::Senses(Rules.Senses, FDAWeatherLook::Default(EDAWeatherState::Storm));
	TestTrue(TEXT("Storm: slower arrows"), Storm.ProjectileSpeed < 1.f);
	TestTrue(TEXT("Storm: aim strays"), Storm.GetAimSpread(4600.f) > 0.f);
	TestTrue(TEXT("Slow missiles stray more"), Storm.GetAimSpread(2300.f) > Storm.GetAimSpread(4600.f));
	TestEqual(TEXT("A weapon without missiles does not"), Storm.GetAimSpread(0.f), 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAWeatherSpoilTest, "DA.Livelihoods.WeatherEffects.HeatSpoilsAndFrostKeeps", DALivelihoodTests::Flags)
bool FDAWeatherSpoilTest::RunTest(const FString& Parameters)
{
	const FDAWeatherSpoilRules Rules;
	TestEqual(TEXT("Normal at the reference"), FDAWeatherEffects::SpoilRate(Rules, Rules.ReferenceC), 1.f);
	TestTrue(TEXT("Faster in heat"), FDAWeatherEffects::SpoilRate(Rules, 22.f) > 1.f);
	TestTrue(TEXT("Slower in frost"), FDAWeatherEffects::SpoilRate(Rules, -5.f) < 1.f);

	const FName Meat(TEXT("Item_RawMeat"));
	FDAPerishableLedger Ledger;
	Ledger.Reconcile(Meat, 1, 0.0);
	FDAWeatherEffects::AgeLedger(Ledger, 10.0, 10.0, [](FName) { return 2.f; });
	TestTrue(TEXT("Ten hours at double speed age it twenty"), FMath::IsNearlyEqual(Ledger.HoursUntilNextSpoil(Meat, 10.0, 24.0), 4.0, 0.001));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAWeatherBiomeTest, "DA.Livelihoods.WeatherEffects.BiomesChangeTheRules", DALivelihoodTests::Flags)
bool FDAWeatherBiomeTest::RunTest(const FString& Parameters)
{
	const FDAWeatherEffectRules Shared;
	const FDAWeatherEffectRules Peaks = FDABiomeWeather(TEXT("mountain"), -7.f, 1.f, 1.f, 2.f).Apply(Shared);
	const FDAWeatherLook Snow = FDAWeatherLook::Default(EDAWeatherState::Snow);
	const float SharedC = FDAWeatherEffects::AirTemperature(Shared.Temperature, EDASeason::Winter, Snow, 1.f, NAME_None);
	const float PeaksC = FDAWeatherEffects::AirTemperature(Peaks.Temperature, EDASeason::Winter, Snow, 1.f, NAME_None);
	TestTrue(TEXT("Colder in the peaks"), FMath::IsNearlyEqual(SharedC - PeaksC, 7.f, 0.001f));
	TestTrue(TEXT("and deeper snow"), FDAWeatherEffects::SnowMoveSpeed(Peaks.Snow, 1.f) < FDAWeatherEffects::SnowMoveSpeed(Shared.Snow, 1.f));

	FDABiomeWeather Own;
	Own.bUseOwnRules = true;
	Own.OwnRules.Snow.bEnabled = false;
	TestEqual(TEXT("A biome's own rules replace the shared ones"), FDAWeatherEffects::SnowMoveSpeed(Own.Apply(Shared).Snow, 1.f), 1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAWeatherLandsTest, "DA.Livelihoods.WeatherEffects.LandsMatchTheMap", DALivelihoodTests::Flags)
bool FDAWeatherLandsTest::RunTest(const FString& Parameters)
{
	const UDAWeatherEffectsSettings* Settings = GetDefault<UDAWeatherEffectsSettings>();
	FString Text;
	TSharedPtr<FJsonObject> Root;
	const TArray<TSharedPtr<FJsonValue>>* Rows = nullptr;
	if (!TestTrue(TEXT("The map's lands load"), FFileHelper::LoadFileToString(Text, *(FPaths::ProjectDir() / TEXT("Data/World/sundered_reach_lands.json"))))
		|| !TestTrue(TEXT("and parse"), FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) && Root.IsValid()
			&& Root->TryGetArrayField(TEXT("lands"), Rows)))
	{
		return false;
	}
	if (!TestEqual(TEXT("Same number of lands"), Settings->Lands.Num(), Rows->Num()))
	{
		return false;
	}
	for (int32 Index = 0; Index < Rows->Num(); ++Index)
	{
		const TSharedPtr<FJsonObject> Row = (*Rows)[Index]->AsObject();
		const FDAWeatherLand& Land = Settings->Lands[Index];
		const FString Id = Row->GetStringField(TEXT("id"));
		TestEqual(TEXT("Same land in the same place in the list"), Land.Id.ToString(), Id);
		TestEqual(Id + TEXT(" biome"), Land.Biome.ToString(), Row->GetStringField(TEXT("biome")));
		TestTrue(Id + TEXT(" centre"), Land.Center.Equals(FVector2D(Row->GetNumberField(TEXT("x")), Row->GetNumberField(TEXT("y"))), 1.0));
		TestTrue(Id + TEXT(" size"), Land.Radii.Equals(FVector2D(Row->GetNumberField(TEXT("rx")), Row->GetNumberField(TEXT("ry"))), 1.0));
		TestTrue(Id + TEXT(" has rules for its biome"), Settings->Biomes.ContainsByPredicate([&Land](const FDABiomeWeather& Entry) { return Entry.Biome == Land.Biome; }));
	}
	const FDAWeatherLand* Heart = Settings->FindLand(FVector(-133000.0, -119000.0, 0.0));
	TestTrue(TEXT("The small land inside a big one wins"), Heart && Heart->Id == FName(TEXT("Region_RootwoodHeart")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAWeatherStatusTest, "DA.Livelihoods.WeatherEffects.StatusForTheHud", DALivelihoodTests::Flags)
bool FDAWeatherStatusTest::RunTest(const FString& Parameters)
{
	UDAWeatherStatusComponent* Status = NewObject<UDAWeatherStatusComponent>();
	TestTrue(TEXT("Starts warm and dry"), Status->GetChill() == 0.f && Status->GetWetness() == 0.f && !Status->IsNearFire() && !Status->HasHotFood());

	FDAWeatherExposure Exposure;
	Exposure.Chill = 0.504f;
	Exposure.Wetness = 3.f;
	Status->ServerSet(Exposure, true, false);
	TestEqual(TEXT("Chill to the nearest hundredth"), Status->GetChill(), 0.5f, 0.001f);
	TestEqual(TEXT("Wetness clamps"), Status->GetWetness(), 1.f);
	TestTrue(TEXT("By a fire"), Status->IsNearFire());
	TestFalse(TEXT("No hot meal"), Status->HasHotFood());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAWeatherEffectAppliesTest, "DA.Livelihoods.WeatherEffects.EffectChangesAttributes", DALivelihoodTests::Flags)
bool FDAWeatherEffectAppliesTest::RunTest(const FString& Parameters)
{
	using namespace DAWeatherEffectsTags;
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	AActor* Actor = World->SpawnActor<AActor>();
	UDAAbilitySystemComponent* ASC = NewObject<UDAAbilitySystemComponent>(Actor);
	ASC->RegisterComponent();
	ASC->InitAbilityActorInfo(Actor, Actor);
	ASC->AddAttributeSetSubobject(NewObject<UDAAttributeSet>(Actor));
	const float Regen = ASC->GetNumericAttribute(UDAAttributeSet::GetStaminaRegenRateAttribute());

	const FGameplayEffectSpecHandle Spec = ASC->MakeOutgoingSpec(UDAGE_WeatherExposure::StaticClass(), 1.f, ASC->MakeEffectContext());
	Spec.Data->SetSetByCallerMagnitude(Data_Weather_StaminaRegen, 0.5f);
	Spec.Data->SetSetByCallerMagnitude(Data_Weather_MaxStamina, 0.7f);
	Spec.Data->SetSetByCallerMagnitude(Data_Weather_MoveSpeed, 0.8f);
	const FActiveGameplayEffectHandle Handle = ASC->ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());
	TestEqual(TEXT("Regen halved"), ASC->GetNumericAttribute(UDAAttributeSet::GetStaminaRegenRateAttribute()), Regen * 0.5f, 0.01f);
	TestEqual(TEXT("Max stamina down"), ASC->GetNumericAttribute(UDAAttributeSet::GetMaxStaminaAttribute()), 70.f, 0.01f);
	TestEqual(TEXT("Stamina pulled down with it"), ASC->GetNumericAttribute(UDAAttributeSet::GetStaminaAttribute()), 70.f, 0.01f);
	TestEqual(TEXT("Slower"), ASC->GetNumericAttribute(UDAAttributeSet::GetMoveSpeedScaleAttribute()), 0.8f, 0.001f);

	TMap<FGameplayTag, float> Warmer;
	Warmer.Add(Data_Weather_StaminaRegen.GetTag(), 1.f);
	Warmer.Add(Data_Weather_MaxStamina.GetTag(), 0.9f);
	Warmer.Add(Data_Weather_MoveSpeed.GetTag(), 1.f);
	ASC->UpdateActiveGameplayEffectSetByCallerMagnitudes(Handle, Warmer);
	TestEqual(TEXT("Updates in place"), ASC->GetNumericAttribute(UDAAttributeSet::GetMaxStaminaAttribute()), 90.f, 0.01f);
	ASC->RemoveActiveGameplayEffect(Handle);
	TestEqual(TEXT("Gone when warm"), ASC->GetNumericAttribute(UDAAttributeSet::GetMaxStaminaAttribute()), 100.f, 0.01f);

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS

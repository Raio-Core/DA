// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "ActiveGameplayEffectHandle.h"
#include "Subsystems/WorldSubsystem.h"
#include "Weather/DAWeatherEffects.h"
#include "DAWeatherEffectsSubsystem.generated.h"

class ADAPlayerState;
class APawn;
class APlayerState;
class UAbilitySystemComponent;
class UDAHeatSourceComponent;
struct FDAConsumableStats;
struct FDAWeatherLand;

/**
 * Makes weather matter. On the server it keeps each player's exposure (chill and wetness that build up over time) and
 * puts the result on their ability system as UDAGE_WeatherExposure: less stamina regen and max stamina when cold,
 * slower walking in snow. Everywhere it answers UDAEnvironmentSensesSubsystem, which bows, enemies, nameplates and
 * NPC glances ask. The rules are FDAWeatherEffects; the numbers are Project Settings > DarkAge Weather, by biome.
 */
UCLASS()
class DALIVELIHOODS_API UDAWeatherEffectsSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDAWeatherEffectsSubsystem* Get(const UObject* WorldContextObject);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	/** How cold and wet Player is. Server only: warm and dry on a client. */
	UFUNCTION(BlueprintPure, Category = "DA|Weather")
	FDAWeatherExposure GetExposure(const APlayerState* Player) const;

	/** Server: sets how cold and wet Player is (scripts, tests, admin tools). */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "DA|Weather")
	void SetExposure(APlayerState* Player, FDAWeatherExposure Exposure);

	/** The biome at Location, from Project Settings > DarkAge Weather. */
	UFUNCTION(BlueprintPure, Category = "DA|Weather")
	FName GetBiome(const FVector& Location) const;

	/** Air temperature at Location, degrees C. False (and OutAirC untouched) while there is no weather or this is switched off. */
	UFUNCTION(BlueprintCallable, Category = "DA|Weather")
	bool GetAirTemperature(const FVector& Location, float& OutAirC) const;

	/** Server: makes ElapsedHours of ageing up to NowHours count faster in warm air and slower in cold. */
	void AgeFood(FDAPerishableLedger& Ledger, const FVector& Location, double ElapsedHours, double NowHours) const;

	void RegisterHeatSource(UDAHeatSourceComponent* Source);
	void UnregisterHeatSource(UDAHeatSourceComponent* Source);

private:
	/** The weather at a place and the rules for it. */
	struct FPlace
	{
		FDAWeatherEffectRules Rules;
		FDAWeatherLook Look;
		float AirC = 0.f;
	};

	struct FPlayerExposure
	{
		FDAWeatherExposure State;
		/** What Effect holds now. */
		FDAWeatherModifiers Applied;
		FActiveGameplayEffectHandle Effect;
	};

	/** The blended weather everyone sees. False if there is none yet or weather effects are off. */
	bool GetLook(FDAWeatherLook& OutLook) const;
	bool GetPlace(const FVector& Location, FPlace& OutPlace) const;
	FDAEnvironmentSenses GetSenses(const FVector& Location) const;

	/** The land at Location in a level that has lands, else null. */
	const FDAWeatherLand* FindLand(const FVector& Location) const;

	/** The rules for Biome, worked out at most once a second so edits in the editor show while playing. */
	const FDAWeatherEffectRules& GetRules(FName Biome) const;

	void StepPlayers();
	void StepPlayer(ADAPlayerState& Player, UAbilitySystemComponent& ASC, FPlayerExposure& Exposure, float DeltaSeconds) const;
	FDAExposureInput MakeInput(const ADAPlayerState& Player, const UAbilitySystemComponent& ASC, const APawn& Pawn, const FPlace& Place, bool bRoofed) const;
	float GetHeatAt(const FDAExposureRules& Rules, const FVector& Location) const;
	bool IsUnderRoof(const FDAExposureRules& Rules, const APawn& Pawn) const;
	void HandleConsumed(UAbilitySystemComponent& User, const FDAConsumableStats& Stats);

	/** Tells the player's own screen how cold and wet they are (UDAWeatherStatusComponent). */
	static void UpdateStatus(APlayerState& Player, const FDAWeatherExposure& State, bool bNearFire, bool bHotFood);

	static void ApplyModifiers(UAbilitySystemComponent& ASC, FPlayerExposure& Exposure, const FDAWeatherModifiers& Wanted);

	TMap<TWeakObjectPtr<const APlayerState>, FPlayerExposure> Players;
	TArray<TWeakObjectPtr<UDAHeatSourceComponent>> HeatSources;
	bool bHasLands = false;

	mutable TMap<FName, FDAWeatherEffectRules> RulesByBiome;
	mutable double RulesTime = -1.0;

	double LastStepTime = 0.0;
	FTimerHandle StepTimer;
	FDelegateHandle ConsumedHandle;
};

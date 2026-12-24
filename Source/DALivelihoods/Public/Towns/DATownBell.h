// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Towns/DABellLogic.h"
#include "DATownBell.generated.h"

class ADATownBell;
class APawn;
class APlayerState;
class USoundBase;
class UStaticMeshComponent;
struct FDANpcGathering;
struct FStreamableHandle;

/** One peal, as the server tells it. Every machine works out the strikes, the swing and the incense from it. */
USTRUCT()
struct FDABellPeal
{
	GENERATED_BODY()

	/** Goes up with every peal. 0 = none yet. */
	UPROPERTY()
	int32 Serial = 0;

	/** Server world time of the start. */
	UPROPERTY()
	double StartSeconds = 0.0;

	UPROPERTY()
	int32 Strikes = 0;

	UPROPERTY()
	float StrikeInterval = 4.f;

	UPROPERTY()
	float IncenseSeconds = 0.f;
};

/** Every machine with a screen: a bell was struck. DAAudio plays the sound at the player's own volume. */
DECLARE_MULTICAST_DELEGATE_OneParam(FDAOnBellStruckNative, const ADATownBell& /*Bell*/);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDAOnBellStruck, int32, Strike, int32, OfStrikes);

/**
 * A bell a town gathers around. Tolls say when it rings (an hour, every hour, sunrise, sunset, a player arriving) and what
 * the town does: who leaves what they were doing to come, how long they stay, whether incense burns, what nearby players
 * are told. Place it anywhere in a town; the starting town's comes from build_start_town.py.
 *
 * The server decides when it rings and calls the townsfolk (UDASimulationNpcProxySubsystem::CallGathering). Clients get
 * the start of the peal and work out the rest. Only bodies move: the simulated NPCs carry on, so nothing is lost by it.
 */
UCLASS(Blueprintable, meta = (DisplayName = "DA Town Bell"))
class DALIVELIHOODS_API ADATownBell : public AActor
{
	GENERATED_BODY()

public:
	ADATownBell();

	/** One hook for every world: filter by the bell's world. */
	static FDAOnBellStruckNative OnStruckNative;

	/** Every machine with a screen, on each strike. For dust, birds taking off, a rope being pulled. */
	UPROPERTY(BlueprintAssignable, Category = "Bell")
	FDAOnBellStruck OnStruck;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void Tick(float DeltaSeconds) override;

	/** Server: rings the toll with this name now, whatever its trigger. False if there is none or it is already ringing. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Bell")
	bool RingToll(FName TollId);

	/** True from the start of a peal until its last strike. */
	UFUNCTION(BlueprintPure, Category = "Bell")
	bool IsRinging() const;

	/** The names of all tolls, for menus and commands. */
	UFUNCTION(BlueprintPure, Category = "Bell")
	TArray<FName> GetTollIds() const;

	/** The sound for the next strike, or null while loading or when its pack is not installed. */
	USoundBase* PickStrikeSound() const;
	FVector GetSoundLocation() const;
	float GetStrikeVolume() const { return StrikeVolume; }
	float GetStrikePitch() const { return StrikePitch; }
	float GetFullVolumeRadius() const { return FullVolumeRadius; }
	float GetHearingDistance() const { return HearingDistance; }

protected:
	virtual void BeginPlay() override;

	/** The bell hangs from here and swings around this component's side-to-side axis. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bell")
	TObjectPtr<USceneComponent> Swing;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bell")
	TObjectPtr<UStaticMeshComponent> BellMesh;

	/** When it rings. If two are due at once the first in the list rings; none starts while another is ringing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bell", meta = (TitleProperty = "TollId"))
	TArray<FDABellToll> Tolls;

	/** Whose people it calls. None = the nearest settlement's. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bell")
	FName Region;

	/** The middle of the crowd, from the bell. Drag the diamond in the viewport. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bell|Gathering", meta = (MakeEditWidget = "true"))
	FVector GatherPoint = FVector::ZeroVector;

	/** Kept free around the middle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bell|Gathering", meta = (ClampMin = "0.0", Units = "cm"))
	float GatherInnerRadius = 300.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bell|Gathering", meta = (ClampMin = "0.0", Units = "cm"))
	float GatherOuterRadius = 900.f;

	/** Smoke or other effects in the level, lit while a toll's incense burns. Turn off Auto Activate on them. */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Bell|Incense")
	TArray<TSoftObjectPtr<AActor>> IncenseEffects;

	/** One is picked for each strike. Sounds not installed on this machine are skipped. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bell|Sound")
	TArray<TSoftObjectPtr<USoundBase>> StrikeSounds;

	/** Before the player's own effects volume. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bell|Sound", meta = (ClampMin = "0.0", UIMax = "2.0"))
	float StrikeVolume = 1.f;

	/** Below 1 = a deeper, longer note. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bell|Sound", meta = (ClampMin = "0.1", UIMax = "2.0"))
	float StrikePitch = 0.8f;

	/** As loud as it gets within this distance. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bell|Sound", meta = (ClampMin = "0.0", Units = "cm"))
	float FullVolumeRadius = 1500.f;

	/** Fades to silence at this distance. The starting town's overlook is about 320 m from its square. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bell|Sound", meta = (ClampMin = "100.0", Units = "cm"))
	float HearingDistance = 70000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bell|Swing", meta = (ClampMin = "0.0", ClampMax = "90.0", Units = "deg"))
	float SwingDegrees = 22.f;

	/** Seconds the bell takes to hang still after the last strike. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bell|Swing", meta = (ClampMin = "0.0", Units = "s"))
	float SettleSeconds = 10.f;

	/** Real seconds between the server's looks at the clock and at who has arrived. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bell", AdvancedDisplay, meta = (ClampMin = "0.1", Units = "s"))
	float CheckInterval = 1.f;

	/** When the world clock jumps, a toll missed by more than this many world hours stays silent. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bell", AdvancedDisplay, meta = (ClampMin = "0.0", Units = "Hours"))
	float MaxLateHours = 0.25f;

private:
	UFUNCTION()
	void OnRep_Peal();

	/** Server: looks at the clock and the players, and rings what is due. */
	void CheckTolls();

	/** Server: a player close enough who has not heard this bell yet, if Toll is ready for one. */
	bool HasNewArrival(const FDABellToll& Toll) const;

	/** Server: everyone within reach of an arrival toll has now heard the bell. */
	void NoteListeners();

	void Ring(const FDABellToll& Toll);
	FDANpcGathering MakeGathering(const FDABellToll& Toll, int32 Serial) const;
	bool HasEnoughTownsfolk(const FDABellToll& Toll) const;
	FName ResolveRegion() const;

	/** Machines with a screen: strikes, swing and incense for this moment. */
	void ShowPeal();
	void SetIncense(bool bBurning);
	double GetPealElapsed() const;

	UPROPERTY(ReplicatedUsing = OnRep_Peal)
	FDABellPeal Peal;

	// Server only.
	TOptional<FDABellMoment> LastLook;
	float SecondsSinceCheck = 0.f;
	/** World time of the last peal an arrival rang. */
	TOptional<double> LastArrivalPeal;
	TSet<TWeakObjectPtr<const APlayerState>> Listeners;

	// Machines with a screen only.
	int32 StrikesShown = 0;
	bool bPealShowing = false;
	bool bIncenseBurning = false;
	TSharedPtr<FStreamableHandle> SoundHandle;
};

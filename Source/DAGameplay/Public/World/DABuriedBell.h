// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/DAInteractable.h"
#include "Interaction/DAServerInteraction.h"
#include "DABuriedBell.generated.h"

class APlayerState;
class UStaticMeshComponent;

/** Pure deterministic excavation check for ADABuriedBell. */
struct DAGAMEPLAY_API FDABuriedBellLogic
{
	static bool EvaluateExcavation(int32 ExcavationDC, int32 Modifier, FRandomStream& Stream);
};

/**
 * A Buried Parish Bell hidden in the Sundered Reach during the Sundering.
 *
 * Server: checks excavation state and per-player cooldown, rolls a d20 against ExcavationDC,
 * awards finder's coin to the player's wallet, and marks the bell excavated.
 */
UCLASS(Blueprintable)
class DAGAMEPLAY_API ADABuriedBell : public AActor, public IDAInteractable, public IDAServerInteractable
{
	GENERATED_BODY()

public:
	ADABuriedBell();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintPure, Category = "World|Bell")
	bool IsExcavated() const { return bExcavated; }

	UFUNCTION(BlueprintPure, Category = "World|Bell")
	const FText& GetBellName() const { return BellName; }

	UFUNCTION(BlueprintPure, Category = "World|Bell")
	const FText& GetInscriptionText() const { return InscriptionText; }

	// IDAInteractable
	virtual FText GetInteractionPrompt(const APawn* Interactor) const override;
	virtual void OnInteractLocal(APawn* Interactor) override;

	// IDAServerInteractable
	virtual EDAInteractResult ServerInteract(ADAPlayerState& Player, APawn& Pawn) override;

protected:
	/** Cosmetic: bell excavation state changed (play bell chime, raise mound mesh). */
	UFUNCTION(BlueprintImplementableEvent, Category = "World|Bell")
	void OnBellStateChanged(bool bIsExcavated);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "World|Bell")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World|Bell")
	FText BellName = NSLOCTEXT("DarkAge", "DefaultBellName", "Old Parish Bell");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World|Bell")
	FText InscriptionText = NSLOCTEXT("DarkAge", "DefaultBellInscription", "Cast in peace, buried before the Sundering.");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World|Bell", meta = (ClampMin = "1", ClampMax = "30"))
	int32 ExcavationDC = 11;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World|Bell", meta = (ClampMin = "0"))
	int32 CoinReward = 35;

	/** Seconds before the bell site resets (<= 0 means once per world run). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World|Bell", meta = (ClampMin = "0.0"))
	float RespawnSeconds = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World|Bell", meta = (ClampMin = "0.5"))
	float PerPlayerCooldownSeconds = 4.f;

private:
	UFUNCTION()
	void OnRep_Excavated();

	void ResetBell();

	UPROPERTY(ReplicatedUsing = OnRep_Excavated)
	bool bExcavated = false;

	uint32 AttemptCounter = 0;
	TMap<TWeakObjectPtr<const APlayerState>, double> LastAttemptByPlayer;
	FTimerHandle RespawnTimer;
};

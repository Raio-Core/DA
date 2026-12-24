// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Fishing/DAFishing.h"
#include "GameFramework/Actor.h"
#include "Interaction/DAInteractable.h"
#include "Interaction/DAServerInteraction.h"
#include "DAFishingSpot.generated.h"

class ADAPlayerState;
class APlayerState;
class UStaticMeshComponent;

/** One player's line in the water, as everyone sees it. */
USTRUCT()
struct FDAAngler
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<APlayerState> Player;

	UPROPERTY()
	EDAAnglerPhase Phase = EDAAnglerPhase::Waiting;
};

/**
 * A place on a bank or a jetty where fish can be caught. Use it with a fishing rod in hand to cast, wait for the bite,
 * then use it again to strike. Striking early loses the bait; striking late loses the fish.
 *
 * Server: checks the rod, rolls the wait, the bite and the fish from the hour, season and weather, and keeps the stock,
 * which comes back on the world clock. The client only ever says "use". Clients see the phase, for the prompt.
 */
UCLASS(Blueprintable)
class DALIVELIHOODS_API ADAFishingSpot : public AActor, public IDAInteractable, public IDAServerInteractable
{
	GENERATED_BODY()

public:
	ADAFishingSpot();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// IDAInteractable
	virtual FText GetInteractionPrompt(const APawn* Interactor) const override;
	virtual float GetInteractionRange() const override { return 300.f; }
	virtual void OnInteractLocal(APawn* Interactor) override;

	// IDAServerInteractable
	virtual EDAInteractResult ServerInteract(ADAPlayerState& Player, APawn& Pawn) override;
	virtual float GetServerInteractRange() const override { return 400.f; }

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** What marks the spot (a stool, a basket, a post). It is also what the prompt finds, so it must block visibility. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fishing")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fishing")
	EDAFishingWater Water = EDAFishingWater::River;

	/** Fish here when nobody has fished it for a while. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fishing", meta = (ClampMin = "1", UIMax = "50"))
	int32 MaxFish = 12;

	/** World hours for one fish to come back. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fishing", meta = (ClampMin = "0.1", UIMax = "24.0"))
	float HoursPerFish = 1.5f;

	/** Seconds a fish holds the bait. Long enough to answer over a slow connection. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fishing", meta = (ClampMin = "0.5", UIMax = "5.0", Units = "s"))
	float StrikeSeconds = 2.f;

private:
	/** Server: one line in the water. Runs beside Anglers, index for index. */
	struct FLine
	{
		double BiteAt = 0.0;
		double GoneAt = 0.0;
	};

	int32 FindAngler(const APlayerState* Player) const;
	void PullIn(int32 Index);
	bool CanHoldLine(const APlayerState* Player) const;
	FDAFishingConditions GetConditions() const;
	EDAInteractResult Cast(ADAPlayerState& Player);
	EDAInteractResult Land(ADAPlayerState& Player);

	UPROPERTY(Replicated)
	TArray<FDAAngler> Anglers;

	TArray<FLine> Lines;
	FDAFishStock Stock;
	FRandomStream Rolls;
};

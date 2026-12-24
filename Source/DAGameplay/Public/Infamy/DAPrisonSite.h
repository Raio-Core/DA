// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Infamy/DAJusticeOptions.h"
#include "DAPrisonSite.generated.h"

class USphereComponent;

/**
 * A jail or prison a designer drops into a level. Sentences of its land are held here (chosen by distance, crowding and
 * how well its security fits the crime; see FDAPrisonSiteRules), time counts only inside its radius, it can offer
 * its own activities and its own gear policy, and its security adds to the walls an escape must beat. With no site
 * placed for a land, the fallbacks in the justice options decide (capital, shared site, or a town of the land).
 * Server registers it with the infamy subsystem; clients see only the actor.
 */
UCLASS(Blueprintable, ClassGroup = (DarkAge))
class DAGAMEPLAY_API ADAPrisonSite : public AActor
{
	GENERATED_BODY()

public:
	ADAPrisonSite();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** This site as plain data for the rules. Id is the actor's name unless SiteId is set. */
	FDAPrisonSiteInfo MakeInfo() const;

	/** Stable id saved on sentences; leave None to use the actor's name (rename-safe ids are better). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prison")
	FName SiteId;

	/** Whose land (faction jurisdiction). None = a shared or regional prison any land may use. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prison")
	FName Land;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prison")
	FName Region;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prison")
	bool bHoldsJail = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prison")
	bool bHoldsPrison = false;

	/** The land's main site (used by the CapitalOfLand fallback). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prison")
	bool bCapital = false;

	/** Prisoners it holds comfortably. Crowding lowers its score; it never refuses. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prison", meta = (ClampMin = "1"))
	int32 Capacity = 20;

	/** Escape points against, on top of the kind's walls. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prison")
	float Security = 0.f;

	/** Inside = within this distance. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prison", meta = (ClampMin = "100.0", Units = "cm"))
	float Radius = 3000.f;

	/** Activities offered here (ids from the justice rules). Empty = everything the kind offers. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prison")
	TArray<FName> Activities;

	/** Gear policy here (a name from the justice options). None = the land's. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prison")
	FName GearPolicy;

private:
	/** Shows the radius in the editor; no collision. */
	UPROPERTY(VisibleAnywhere, Category = "Prison")
	TObjectPtr<USphereComponent> Bounds;
};

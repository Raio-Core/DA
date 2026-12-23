// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DAHeatSourceComponent.generated.h"

/** Put this on a campfire, brazier or anything else that should warm and dry players near it. Hearths and forges warm without it. */
UCLASS(ClassGroup = (DA), meta = (BlueprintSpawnableComponent, DisplayName = "DA Heat Source"))
class DALIVELIHOODS_API UDAHeatSourceComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	/** Server: whether it is burning. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Heat")
	bool bLit = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Heat", meta = (ClampMin = "0.0", Units = "cm"))
	float Radius = 500.f;

	/** Degrees C warmer it feels inside Radius. The strongest fire in reach counts, they do not add up. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Heat", meta = (ClampMin = "0.0"))
	float WarmthC = 12.f;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
};

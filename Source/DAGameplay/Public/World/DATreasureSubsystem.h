// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "World/DATreasureTypes.h"
#include "DATreasureSubsystem.generated.h"

class ADATreasureSite;

/** Remembers, on the server, which chests and buried finds are empty. Saved as the "DATreasures" world section. */
UCLASS()
class DAGAMEPLAY_API UDATreasureSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDATreasureSubsystem* Get(const UObject* WorldContextObject);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	/** Tells Site whether it was already emptied, now and again whenever a save loads. */
	void RegisterSite(ADATreasureSite& Site);
	void UnregisterSite(ADATreasureSite& Site);

	/** Site was just emptied. RefillSeconds <= 0 = for good. */
	void NoteEmptied(const ADATreasureSite& Site, float RefillSeconds);

private:
	void ApplyTo(ADATreasureSite& Site) const;

	FDATreasureLedger Ledger;
	TArray<TWeakObjectPtr<ADATreasureSite>> Sites;
};

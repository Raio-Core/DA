// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Combat/DADamageTypes.h"
#include "Subsystems/EngineSubsystem.h"
#include "DADamageTableSubsystem.generated.h"

class UDataTable;

/**
 * Keeps the damage tables loaded and their numbers ready, so a hit never touches the disk. Reads them on first use and
 * again when a table or the project settings are edited. Everything else calls FDADamageTypeSettings::Get().
 */
UCLASS()
class UDADamageTableSubsystem : public UEngineSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	const FDADamageTypeSettings& GetSettings();

private:
	void Reload();
	const UDataTable* LoadTable(const TSoftObjectPtr<UDataTable>& Path);
	void StopWatching();
	void MarkStale() { bStale = true; }

	UPROPERTY(Transient)
	TArray<TObjectPtr<UDataTable>> LoadedTables;

	FDADamageTypeSettings Current;
	bool bStale = true;
	FDelegateHandle SettingsHandle;
};

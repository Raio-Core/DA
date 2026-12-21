// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "World/DADuelsRansomAndRelics.h"
#include "DADuelAndRelicSubsystem.generated.h"

/**
 * Server-authoritative world subsystem managing champion duels, prisoner ransoms, and contested relic sites.
 */
UCLASS()
class DAGAMEPLAY_API UDADuelAndRelicSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDADuelAndRelicSubsystem* Get(const UObject* WorldContextObject);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "DA|Duels")
	int64 ServerIssueDuel(const FString& ChallengerName, const FString& DefenderName, int64 StakeCoin);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "DA|Duels")
	bool ServerAcceptDuel(int64 DuelId, const FString& AccepterName);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "DA|Duels")
	bool ServerResolveDuel(int64 DuelId, const FString& WinnerName, int64& OutPotCoin);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "DA|Ransom")
	int64 ServerCapturePrisoner(const FString& CaptorName, const FString& PrisonerName, int64 RansomCoin,
		double NowSimHours, double MaxDurationHours = 2.0);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "DA|Ransom")
	bool ServerPayRansom(int64 CaptiveId, int64 PayerCoin);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "DA|Ransom")
	int32 ServerTickCaptives(double NowSimHours);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "DA|Relics")
	void ServerStepRelicSite(FName SiteId, FName AttackerFactionId, float DeltaProgress);

	UFUNCTION(BlueprintPure, Category = "DA|Relics")
	FDAContestedRelicSite GetRelicSite(FName SiteId) const;

private:
	bool HasServerAuthority() const;

	int64 NextDuelId = 1;
	int64 NextCaptiveId = 1;
	TArray<FDAChampionDuel> Duels;
	TArray<FDACaptiveRecord> Captives;
	TMap<FName, FDAContestedRelicSite> RelicSites;
};

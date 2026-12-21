// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "World/DAHousingAndAlliances.h"
#include "DAHousingAndAllianceSubsystem.generated.h"

/**
 * Server-authoritative world subsystem managing player housing plots, guild heraldry, and guild alliances.
 */
UCLASS()
class DAGAMEPLAY_API UDAHousingAndAllianceSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDAHousingAndAllianceSubsystem* Get(const UObject* WorldContextObject);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "DA|Housing")
	void ServerRegisterPlot(const FDAHousingPlot& Plot);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "DA|Housing")
	bool ServerClaimPlot(FName PlotId, const FString& PlayerName);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "DA|Housing")
	bool ServerPlaceFurniture(FName PlotId, int32 Count = 1);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "DA|Alliances")
	bool ServerJoinAlliance(FName AllianceId, FName GuildId, int32 GuildMemberCount);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "DA|Alliances")
	void ServerSetGuildHeraldry(FName GuildId, const FDAGuildHeraldry& Heraldry);

	UFUNCTION(BlueprintPure, Category = "DA|Alliances")
	FDAGuildHeraldry GetGuildHeraldry(FName GuildId) const;

private:
	bool HasServerAuthority() const;

	TMap<FName, FDAHousingPlot> Plots;
	TMap<FName, FDAGuildAlliance> Alliances;
	TMap<FName, FDAGuildHeraldry> GuildHeraldries;
};

// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "World/DAInformationAsymmetry.h"
#include "DAInformationAsymmetrySubsystem.generated.h"

class APlayerState;

/**
 * Server-authoritative subsystem managing faction tabards/disguises, forged writs,
 * planted tavern rumours, and gate smuggling checks.
 */
UCLASS()
class DAGAMEPLAY_API UDAInformationAsymmetrySubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDAInformationAsymmetrySubsystem* Get(const UObject* WorldContextObject);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "DA|InformationAsymmetry")
	void ServerSetDisguise(const APlayerState* Player, FName ApparentFactionId);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "DA|InformationAsymmetry")
	void ServerClearDisguise(const APlayerState* Player);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "DA|InformationAsymmetry")
	bool ServerAddSuspicion(const APlayerState* Player, float Delta);

	UFUNCTION(BlueprintPure, Category = "DA|InformationAsymmetry")
	FName GetPerceivedFaction(const APlayerState* Player, FName TrueFactionId) const;

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "DA|InformationAsymmetry")
	bool ServerInspectWrit(UPARAM(ref) FDAForgedWrit& Writ, int32 InspectorDC);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "DA|InformationAsymmetry")
	void ServerPlantRumour(const FDAPlantedRumour& Rumour);

	UFUNCTION(BlueprintPure, Category = "DA|InformationAsymmetry")
	TArray<FDAPlantedRumour> GetActiveRumours(FName RegionId, double NowSimHours) const;

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "DA|InformationAsymmetry")
	FDASmuggleAttemptResult ServerAttemptGateSmuggle(int32 ConcealmentMod, int32 GuardPerceptionDC,
		int64 ContrabandValue, int64 BaseTollCoin);

private:
	bool HasServerAuthority() const;

	TMap<TWeakObjectPtr<const APlayerState>, FDADisguiseState> DisguisesByPlayer;
	TArray<FDAPlantedRumour> ActiveRumours;
	uint32 RollCounter = 0;
};

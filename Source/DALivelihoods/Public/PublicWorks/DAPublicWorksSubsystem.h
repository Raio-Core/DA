// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "PublicWorks/DAPublicWorks.h"
#include "Subsystems/WorldSubsystem.h"
#include "DAPublicWorksSubsystem.generated.h"

class ADAPlayerState;
class ADAPublicWorkSite;
class AGameModeBase;
class APlayerController;
class APlayerState;
class UDAPublicWorksComponent;
struct FDATerritoryEvent;

DECLARE_MULTICAST_DELEGATE_OneParam(FDAOnPublicWorkEventNative, const FDAPublicWorkEvent& /*Event*/);

/**
 * Bridges, fords, mills, wells and salt trenches for one world, on the server only.
 *
 * Holds an FDAPublicWorks (plain data, pure rules) and drives it: placed ADAPublicWorkSite actors register themselves,
 * players give through UDAPublicWorksComponent, a timer runs wear, floods, village funding and effects on world time,
 * and every change is written to the site actors for clients. When a siege takes a territory, every work in it is
 * damaged.
 *
 * Coin and items: a contribution asks the ledger how much is still needed, takes exactly that much from the player
 * (bag or purse), then gives it to the work; if the work refuses it after all, it goes back. While saving is on, only a
 * player whose own save is loaded and kept may give, and nothing moves before the saved world is loaded.
 *
 * Saved as the "DAPublicWorks" world section. Settings: Project Settings > Game > DarkAge Public Works.
 */
UCLASS()
class DALIVELIHOODS_API UDAPublicWorksSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDAPublicWorksSubsystem* Get(const UObject* WorldContextObject);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	// ---- Sites ----

	void RegisterSite(ADAPublicWorkSite* Site);
	void UnregisterSite(ADAPublicWorkSite* Site);

	// ---- Player requests (UDAPublicWorksComponent calls these) ----

	EDAPublicWorksResult ContributeItems(ADAPlayerState& Player, ADAPublicWorkSite* Site, FName ItemId, int32 Count, int32& OutAccepted);
	EDAPublicWorksResult ContributeCoins(ADAPlayerState& Player, ADAPublicWorkSite* Site, int64 Coins, int64& OutAccepted);

	// ---- Server C++ ----

	/** A raid or anything else hitting one work. False for an unknown work. */
	bool ApplyDamage(FName WorkId, float Percent, EDAPublicWorkDamageCause Cause);

	/** Sabotage: carries off pledged goods or coin (ItemId None). See FDAPublicWorks::TakeFromRound. */
	EDAPublicWorksResult TakeFromRound(FName WorkId, FName ItemId, int64 MaxCount, int64& OutTaken);

	/** Sabotage: puts back what TakeFromRound took when the thief could not carry it. */
	void UndoTake(FName WorkId, FName ItemId, int64 Count);

	/** Sabotage: what sabotage does to a work now. Refreshes the site when it changed. */
	void SetOverlay(FName WorkId, const FDAPublicWorkOverlay& Overlay);

	/** The placed site of a work, or null. */
	ADAPublicWorkSite* FindSite(FName WorkId) const;

	/** Coin and items may move now (saving off, or running with the world loaded). */
	bool IsSavingReady() const;

	double GetNowWorldHours() const { return NowWorldHours(); }

	/** Admin: set a work's integrity (0-100). */
	bool AdminSetIntegrity(FName WorkId, float Integrity);

	/** Runs a pass now (admin, tests with a world). */
	void RunPass();

	// ---- Effects, for other systems ----

	UFUNCTION(BlueprintCallable, Category = "DA|Public Works")
	float GetPriceMultiplier(FName Region, FName ItemId) const;

	UFUNCTION(BlueprintCallable, Category = "DA|Public Works")
	bool IsCrossingOpen(FName WorkId) const;

	UFUNCTION(BlueprintCallable, Category = "DA|Public Works")
	bool IsWaterFouled(FName Region) const;

	UFUNCTION(BlueprintCallable, Category = "DA|Public Works")
	bool IsRootrotHeldBack(FName Region) const;

	const FDAPublicWorks& GetWorks() const { return Works; }
	const FDAPublicWorksRules& GetRules() const { return Rules; }

	/** Everything that happened to a work, after it happened (village tells, rumours, logs). */
	FDAOnPublicWorkEventNative OnPublicWorkEventNative;

private:
	EDAPublicWorksResult CheckPlayer(ADAPlayerState& Player, const ADAPublicWorkSite* Site) const;
	FDAPublicWorkDonor MakeDonor(const ADAPlayerState& Player) const;
	double NowWorldHours() const;
	EDASeason GetSeason() const;

	void HandleEvents(const TArray<FDAPublicWorkEvent>& Events);
	void RefreshSite(FName WorkId);
	void RefreshAllSites();
	void HandleTerritoryEvent(const FDATerritoryEvent& Event);
	void HandlePostLogin(AGameModeBase* GameMode, APlayerController* Controller);
	UDAPublicWorksComponent* EnsureComponent(APlayerState* PlayerState);

	FDAPublicWorks Works;
	FDAPublicWorksRules Rules;
	TMap<FName, TWeakObjectPtr<ADAPublicWorkSite>> Sites;
	FTimerHandle PassTimer;
	FDelegateHandle PostLoginHandle;
	FDelegateHandle TerritoryHandle;
};

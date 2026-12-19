// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Merchant/DAMerchantTypes.h"
#include "DALoopSubsystem.generated.h"

class ADAMerchant;
class AGameModeBase;
class APlayerController;
class APlayerState;
class UDAEquipmentComponent;
class UDAInventoryComponent;
struct FDAItemAmount;

/**
 * Server glue for the first playable loop:
 *  - Merchants: keeps the list of live merchants and saves their shelves and purses in the world checkpoint
 *    (section DAMerchants), in the same atomic save as the players they trade with.
 *  - Starter kit: gives a new character the kit from UDALoopSettings once, after their save has loaded, and
 *    remembers that in their own save (player section DALoopStarter) so it is never given twice.
 *
 * Server only.
 */
UCLASS()
class DALIVELIHOODS_API UDALoopSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDALoopSubsystem* Get(const UObject* WorldContextObject);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	/** A merchant began play: apply its saved state if there is one, and save it from now on. */
	void RegisterMerchant(ADAMerchant* Merchant);

	/** A merchant is going away: keep its last state so the next save still holds it. */
	void UnregisterMerchant(ADAMerchant* Merchant);

	/** Server: true if this player has had the starter kit (this session or in their save). */
	bool HasHadStarterKit(const APlayerState* Player) const;

	/** Server: gives the kit now if the player should have it. For the login path and tests. */
	bool TryGiveStarterKit(APlayerState* Player);

private:
	void HandlePostLogin(AGameModeBase* GameMode, APlayerController* NewPlayer);

	/** Wears the first of Items found in the bag in the first empty regular gear slot that accepts it. */
	static void WearFirstStarterGear(UDAInventoryComponent& Inventory, UDAEquipmentComponent& Equipment, TConstArrayView<FDAItemAmount> Items);

	TArray<TWeakObjectPtr<ADAMerchant>> Merchants;

	/** Saved merchants that have not begun play (or have left), written back unchanged. */
	TMap<FString, FDAMerchantState> PendingMerchants;

	TSet<TWeakObjectPtr<const APlayerState>> KitGiven;

	FDelegateHandle PostLoginHandle;
};

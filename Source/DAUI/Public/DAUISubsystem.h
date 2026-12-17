// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DAUISubsystem.generated.h"

class APlayerController;
class UDAUIRoot;

/**
 * Owns the on-screen window for the local player: creates it once the player state exists, opens it with
 * the I (character), M (market) and J (bounties) keys and closes it with Escape. Runs only where there is
 * a local player, never on a dedicated server.
 */
UCLASS(Config = Game)
class DAUI_API UDAUISubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	/** Opens tab Index, or closes the window if that tab is already showing. */
	void ToggleTab(int32 Index);
	void CloseWindow();
	bool IsWindowOpen() const { return bOpen; }

	/** Tab order of the default window. */
	static constexpr int32 CharacterTab = 0;
	static constexpr int32 MarketTab = 1;
	static constexpr int32 BountyTab = 2;

protected:
	/** The window class; set a Blueprint subclass here to change the screens. */
	UPROPERTY(Config)
	TSoftClassPtr<UDAUIRoot> RootClass;

private:
	void TryCreate();
	void BindKeys(APlayerController* PC);
	void OpenTab(int32 Index);
	void ToggleCharacter() { ToggleTab(CharacterTab); }
	void ToggleMarket() { ToggleTab(MarketTab); }
	void ToggleBounties() { ToggleTab(BountyTab); }

	UPROPERTY(Transient)
	TObjectPtr<UDAUIRoot> Root;

	TWeakObjectPtr<APlayerController> BoundController;
	bool bOpen = false;
	bool bKeysBound = false;
};

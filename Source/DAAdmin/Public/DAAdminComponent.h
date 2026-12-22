// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DAAdminTypes.h"
#include "DAAdminComponent.generated.h"

class ACharacter;
class APawn;
class UAbilitySystemComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDAOnAdminCommandResult, bool, bOk, const FString&, Message);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDAOnAdminRoleChanged, EDAAdminRole, NewRole);

/**
 * Sits on every player controller (added by UDAAdminSubsystem on the server at login). It is the one pipe from
 * the client to the server for admin commands: the console ("da ..."), and later the admin panel, call RunCommand,
 * the server checks the role and runs the command, and the result comes back on OnCommandResult.
 *
 * It also holds the caller's own admin state (god mode, fly/ghost, speed) and re-applies it to each new pawn.
 */
UCLASS(ClassGroup = (DarkAge), meta = (BlueprintSpawnableComponent))
class DAADMIN_API UDAAdminComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDAAdminComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Finds the admin component on a controller (or on the controller of a pawn). */
	UFUNCTION(BlueprintPure, Category = "DA|Admin")
	static UDAAdminComponent* FindFor(const AActor* ControllerOrPawn);

	/** Sends a command line ("tp 0 0 500") to the server. Safe to call from any client; the server decides. */
	UFUNCTION(BlueprintCallable, Category = "DA|Admin")
	void RunCommand(const FString& Line);

	UFUNCTION(BlueprintPure, Category = "DA|Admin")
	EDAAdminRole GetRole() const { return Role; }

	UFUNCTION(BlueprintPure, Category = "DA|Admin")
	bool IsStaff() const { return Role >= EDAAdminRole::Moderator; }

	UFUNCTION(BlueprintPure, Category = "DA|Admin")
	bool IsGodMode() const { return bGodMode; }

	UFUNCTION(BlueprintPure, Category = "DA|Admin")
	EDAAdminMoveMode GetMoveMode() const { return MoveMode; }

	UFUNCTION(BlueprintPure, Category = "DA|Admin")
	float GetSpeedMultiplier() const { return SpeedMultiplier; }

	/** Fires on the owning client when a command result arrives (and on the server for local players). */
	UPROPERTY(BlueprintAssignable, Category = "DA|Admin")
	FDAOnAdminCommandResult OnCommandResult;

	/** Fires on the owning client when the role replicates. */
	UPROPERTY(BlueprintAssignable, Category = "DA|Admin")
	FDAOnAdminRoleChanged OnRoleChanged;

	// ---- Server only ----

	void SetRole(EDAAdminRole NewRole);
	void SetGodMode(bool bEnabled);
	void SetMoveMode(EDAAdminMoveMode NewMode);
	void SetSpeedMultiplier(float NewMultiplier);

	/** Sends a result to the owning client (and logs it). */
	void SendResult(bool bOk, const FString& Message);

	/** Which overlay layers this staff member wants (EDAAdminOverlay bits). Server sets, owner reads. */
	uint8 GetOverlayFlags() const { return OverlayFlags; }
	void SetOverlayFlags(uint8 NewFlags);

	/** Server: hands the owner a fresh set of overlay labels and HUD lines. */
	UFUNCTION(Client, Unreliable)
	void ClientOverlayData(const TArray<FDAAdminOverlayEntry>& Entries, const TArray<FString>& HudLines);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION(Server, Reliable)
	void ServerRunCommand(const FString& Line);

	UFUNCTION(Client, Reliable)
	void ClientCommandResult(bool bOk, const FString& Message);

	UFUNCTION()
	void OnRep_Role();

	UFUNCTION()
	void OnRep_Movement();

	UFUNCTION()
	void OnRep_Overlays();

	/** Draws the overlay on the owner's screen (registered with UDebugDrawService). */
	void DrawOverlay(class UCanvas* Canvas, APlayerController* PC);

	/** Applies god mode to the current pawn's ability system (server). */
	void ApplyGodMode();

	/** Applies MoveMode and SpeedMultiplier to the current pawn. Runs on the server and the owning client. */
	void ApplyMovement();

	/** Token bucket: false when the caller is sending too fast. */
	bool ConsumeCommandToken();

	void ShowResultLocally(bool bOk, const FString& Message);

	UPROPERTY(ReplicatedUsing = OnRep_Role, VisibleInstanceOnly, Category = "DA|Admin")
	EDAAdminRole Role = EDAAdminRole::None;

	UPROPERTY(Replicated, VisibleInstanceOnly, Category = "DA|Admin")
	bool bGodMode = false;

	UPROPERTY(ReplicatedUsing = OnRep_Movement, VisibleInstanceOnly, Category = "DA|Admin")
	EDAAdminMoveMode MoveMode = EDAAdminMoveMode::Walk;

	UPROPERTY(ReplicatedUsing = OnRep_Movement, VisibleInstanceOnly, Category = "DA|Admin")
	float SpeedMultiplier = 1.f;

	UPROPERTY(ReplicatedUsing = OnRep_Overlays, VisibleInstanceOnly, Category = "DA|Admin")
	uint8 OverlayFlags = 0;

private:
	/** The ability system god mode is applied to, so the tag is added once and removed cleanly on pawn change. */
	TWeakObjectPtr<UAbilitySystemComponent> GodAbilitySystem;

	/** Pawn the admin state was last applied to; a new pawn (respawn, possession) gets it re-applied. */
	TWeakObjectPtr<APawn> LastPawn;

	/** Movement values of the pawn before any admin change, so "walk" and "speed 1" restore them exactly. */
	TWeakObjectPtr<ACharacter> BaseValuesPawn;
	float BaseMaxWalkSpeed = 0.f;
	float BaseMaxFlySpeed = 0.f;

	// Owner-side overlay state.
	TArray<FDAAdminOverlayEntry> OverlayEntries;
	TArray<FString> OverlayHudLines;
	FDelegateHandle DrawHandle;
	bool bNavShown = false;

	double CommandTokens = 0.0;
	double LastTokenTime = 0.0;
};

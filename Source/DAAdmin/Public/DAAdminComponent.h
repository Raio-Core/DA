// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DAAdminCore.h"
#include "DAAdminTypes.h"
#include "DAAdminComponent.generated.h"

class ADAAdminBlock;
class APawn;

DECLARE_MULTICAST_DELEGATE_ThreeParams(FDAAdminReplyNative, bool /*bSucceeded*/, const FString& /*Command*/, const TArray<FString>& /*Lines*/);
DECLARE_MULTICAST_DELEGATE_TwoParams(FDAAdminWatchNative, const FString& /*Command*/, const TArray<FString>& /*Lines*/);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FDAAdminReplyDynamic, bool, bSucceeded, const FString&, Command, const TArray<FString>&, Lines);

/**
 * One player's admin channel. UDAAdminSubsystem adds it to every player controller on the server (never in
 * Shipping); it replicates to the owning client only, because the controller does.
 *
 * The client sends one thing: a command line, as text, through ServerRunCommand. The server re-reads that line
 * from scratch, works out the caller's role itself and runs the command only if the role allows it. Nothing the
 * client sends is trusted to describe an item, an amount it may have or a role: those come from the server's own
 * catalog, settings and checks, and every command that changes the game is written to the audit log.
 */
UCLASS(ClassGroup = (DA), NotBlueprintable)
class DAADMIN_API UDAAdminComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDAAdminComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// ---- Client side ----

	/** Sends a command line to the server (runs directly when this machine is the server). */
	UFUNCTION(BlueprintCallable, Category = "DA|Admin")
	void RequestCommand(const FString& CommandLine);

	/** The server's copy of this player's role, for showing or hiding admin UI. The server never reads this copy. */
	UFUNCTION(BlueprintPure, Category = "DA|Admin")
	EDAAdminRole GetRole() const { return Role; }

	UFUNCTION(BlueprintPure, Category = "DA|Admin")
	EDAAdminMovement GetMovement() const { return Movement; }

	UFUNCTION(BlueprintPure, Category = "DA|Admin")
	bool IsGodMode() const { return bGodMode; }

	/** Fires on the owning client for every reply to a command it sent. */
	FDAAdminReplyNative OnReplyNative;

	/** Fires on the owning client each time a watched view refreshes. */
	FDAAdminWatchNative OnWatchNative;

	UPROPERTY(BlueprintAssignable, Category = "DA|Admin")
	FDAAdminReplyDynamic OnReply;

	/** The admin component on Controller, or null (always null in Shipping). */
	static UDAAdminComponent* FindFor(const AActor* Controller);

	// ---- Server side (called by UDAAdminSubsystem and the command handlers) ----

	void ServerSetRole(EDAAdminRole NewRole);
	EDAAdminRole GetSessionGrant() const { return SessionGrant; }
	void SetSessionGrant(EDAAdminRole NewGrant) { SessionGrant = NewGrant; }
	FDAAdminRateLimiter& GetRateLimiter() { return RateLimiter; }

	/** Server: sends a reply to the owning client (or straight to listeners when local). */
	void SendReply(const FDAAdminReply& Reply, bool bFromWatch);

	/** Server: sets fly, noclip or normal movement and a speed scale on the current pawn, and mirrors it on the owner. */
	void ServerApplyMovement(EDAAdminMovement NewMovement, float NewSpeedScale);
	float GetSpeedScale() const { return SpeedScale; }

	void ServerSetGodMode(bool bEnable);

	/** Server: repeats a read-only command every WatchIntervalSeconds until StopWatch. */
	void StartWatch(const FString& CommandLine);
	void StopWatch();
	const FString& GetWatchLine() const { return WatchLine; }

	// Building helpers: per-admin grid and an undo list of what this admin placed (one entry per block or prefab).
	float GridSize = 50.f;
	float YawStep = 15.f;
	void RememberPlacement(const TArray<AActor*>& Actors);
	/** Destroys this admin's most recent placement that still exists. Returns how many actors went. */
	int32 UndoPlacement();

	static constexpr float WatchIntervalSeconds = 1.f;

	/** Client: set by the admin panel while it is open, so watched views go to it instead of the screen. */
	bool bLocalPanelOpen = false;
	TWeakObjectPtr<class UDAAdminPanel> LocalPanel;

private:
	UFUNCTION(Server, Reliable)
	void ServerRunCommand(const FString& CommandLine);

	UFUNCTION(Client, Reliable)
	void ClientReceiveReply(bool bSucceeded, const FString& Command, const TArray<FString>& Lines);

	/** Watched views are frequent and only the newest matters, so they may be dropped. */
	UFUNCTION(Client, Unreliable)
	void ClientReceiveWatch(const FString& Command, const TArray<FString>& Lines);

	UFUNCTION(Client, Reliable)
	void ClientApplyMovement(EDAAdminMovement NewMovement, float NewSpeedScale);

	/** Runs on both sides: sets the pawn's movement mode, collision and speeds. */
	void ApplyMovementLocally(EDAAdminMovement NewMovement, float NewSpeedScale);

	void RunOnServer(const FString& CommandLine);
	void BroadcastReply(bool bSucceeded, const FString& Command, const TArray<FString>& Lines);
	void TickWatch();

	UFUNCTION()
	void HandlePossessedPawnChanged(APawn* OldPawn, APawn* NewPawn);

	UPROPERTY(Replicated)
	EDAAdminRole Role = EDAAdminRole::None;

	UPROPERTY(Replicated)
	EDAAdminMovement Movement = EDAAdminMovement::Normal;

	UPROPERTY(Replicated)
	bool bGodMode = false;

	UPROPERTY(Replicated)
	float SpeedScale = 1.f;

	// Server state
	EDAAdminRole SessionGrant = EDAAdminRole::None;
	FDAAdminRateLimiter RateLimiter;
	FString WatchLine;
	FTimerHandle WatchTimer;
	TArray<TArray<TWeakObjectPtr<AActor>>> PlacedGroups;

	// Speeds before the first scale, so walk restores them exactly (both sides).
	bool bHaveBaseSpeeds = false;
	float BaseWalkSpeed = 0.f;
	float BaseFlySpeed = 0.f;
	TWeakObjectPtr<APawn> BaseSpeedsPawn;
};

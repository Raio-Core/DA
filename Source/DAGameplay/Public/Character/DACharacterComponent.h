// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Character/DACharacterTypes.h"
#include "DACharacterComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FDAOnCharacterChanged);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDAOnCharacterCreateResult, EDACharacterCreateResult, Result);

/**
 * Who a player is: name, homeland and look. Lives on ADAPlayerState, so it outlasts death and respawn, and is
 * replicated to everyone, because everyone sees the body (UDACharacterBodyComponent on the pawn draws it).
 *
 * The client only asks. The server checks the name, homeland and every look option (UDACharacterSubsystem) and
 * accepts one creation per player. A player without a character plays exactly as before.
 */
UCLASS(ClassGroup = (DarkAge), meta = (BlueprintSpawnableComponent))
class DAGAMEPLAY_API UDACharacterComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDACharacterComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION(BlueprintPure, Category = "Character")
	bool HasCharacter() const { return Profile.IsCreated(); }

	UFUNCTION(BlueprintPure, Category = "Character")
	const FDACharacterProfile& GetProfile() const { return Profile; }

	/** Asks the server to create this player's character. The answer arrives on OnCreateResult. */
	UFUNCTION(BlueprintCallable, Category = "Character|Requests")
	void RequestCreateCharacter(const FDACharacterRequest& Request);

	/** Server only, C++ only: a created or loaded character. */
	void ServerSetProfile(const FDACharacterProfile& InProfile);

	/** Fires on every machine when the character is created, loaded or first seen. */
	UPROPERTY(BlueprintAssignable, Category = "Character")
	FDAOnCharacterChanged OnCharacterChanged;

	/** Fires on the machine that asked. */
	UPROPERTY(BlueprintAssignable, Category = "Character")
	FDAOnCharacterCreateResult OnCreateResult;

private:
	UFUNCTION(Server, Reliable)
	void ServerCreateCharacter(const FDACharacterRequest& Request);

	UFUNCTION(Client, Reliable)
	void ClientCreateResult(EDACharacterCreateResult Result);

	UFUNCTION()
	void OnRep_Profile();

	UPROPERTY(ReplicatedUsing = OnRep_Profile)
	FDACharacterProfile Profile;

	/** Creation requests this minute, for rate limiting. */
	int32 RequestsThisWindow = 0;
	double RequestWindowStart = 0.0;
};

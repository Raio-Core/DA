// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Renown/DARenownTypes.h"
#include "DARenownComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FDAOnRenownChanged);

/** What a player may know about their own renown, plus the title everyone sees. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDARenownOwnView
{
	GENERATED_BODY()

	/** Powers with an opinion, best first. */
	UPROPERTY(BlueprintReadOnly, Category = "Renown")
	TArray<FDARenownEntry> Entries;

	/** Below 0 cruel, above 0 kind. No limit either way. */
	UPROPERTY(BlueprintReadOnly, Category = "Renown")
	int32 Morality = 0;

	/** The power that would take a fine where the player stands. None when nobody would. */
	UPROPERTY(BlueprintReadOnly, Category = "Renown")
	FName AmnestyFaction;

	/** What it asks. */
	UPROPERTY(BlueprintReadOnly, Category = "Renown")
	int64 AmnestyCoins = 0;

	bool operator==(const FDARenownOwnView& Other) const
	{
		return Entries == Other.Entries && Morality == Other.Morality && AmnestyFaction == Other.AmnestyFaction && AmnestyCoins == Other.AmnestyCoins;
	}
};

/**
 * A player's renown as clients see it. Created on each player state by UDARenownSubsystem, the only writer. The numbers go
 * to the owner alone; the title goes to everyone. Hidden crimes never leave the server, not even to the one who did them.
 */
UCLASS(ClassGroup = (DA), meta = (BlueprintSpawnableComponent))
class DALIVELIHOODS_API UDARenownComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDARenownComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Owner only; empty for other players' components. */
	UFUNCTION(BlueprintPure, Category = "Renown")
	const FDARenownOwnView& GetOwnView() const { return OwnView; }

	/** The best (or worst) name this player has earned. Empty when nobody has given them one. */
	UFUNCTION(BlueprintPure, Category = "Renown")
	FText GetTitle() const { return Title; }

	/**
	 * Pays the fine shown in GetOwnView, to the power whose land the player stands on. MaxCoins is the most the player
	 * agreed to: the server refuses if the price has gone up. The answer arrives as a notice.
	 */
	UFUNCTION(BlueprintCallable, Category = "Renown|Requests")
	void RequestAmnesty(int64 MaxCoins);

	/** Fires on every machine when what it can see changed. */
	UPROPERTY(BlueprintAssignable, Category = "Renown")
	FDAOnRenownChanged OnRenownChanged;

	/** Server only. Replicates only what changed. True when the title is a new one. */
	bool SetServerState(const FDARenownOwnView& NewView, const FText& NewTitle);

private:
	UFUNCTION(Server, Reliable)
	void Server_Amnesty(int64 MaxCoins);

	UFUNCTION()
	void OnRep_State();

	UPROPERTY(ReplicatedUsing = OnRep_State)
	FDARenownOwnView OwnView;

	UPROPERTY(ReplicatedUsing = OnRep_State)
	FText Title;

	double LastRequestTime = -1000.0;
};

// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "Parties/DAPartyRoster.h"
#include "Subsystems/WorldSubsystem.h"
#include "DAPartySubsystem.generated.h"

class ADAPlayerState;
class APlayerState;

DECLARE_MULTICAST_DELEGATE_OneParam(FDAOnPartyEventNative, const FDAPartyEvent& /*Event*/);

/**
 * Parties for one world, on the server only.
 *
 * Holds the party roster (plain data with pure rules, see FDAPartyRoster) and drives it: player requests arrive
 * through UDAPartyComponent, a clock runs once a second (invite expiry, offline members, leader handover), and the
 * results are written to each player's replicated party component.
 *
 * What parties change elsewhere, all server side:
 *  - Damage: UDAExecCalc_Damage asks IsDamageBlocked, so partymates do no damage to each other unless the rules
 *    allow friendly fire everywhere or in the zone tier the target stands in.
 *  - Infamy: partymates (and players grouped within the association grace) are associated, so killing one gives no
 *    infamy and claims no bounty on them, the same way guildmates work.
 *  - Credit: creatures share kill credit with partymates of the players who fought them (AddSharedKillCredit), and a
 *    player killer's partymates share the killer's exclusive loot window (SharesLootWindow).
 *  - Chat: sets UDAChatSubsystem's party resolver at begin play, so /p reaches the speaker's party. GetChatRecipients,
 *    MakeChannelName and OnPartyEventNative are there for anything else that wants the party channel.
 *
 * Not saved: parties live in memory and end when the server restarts.
 *
 * Config (DefaultGame.ini), all optional:
 *   [/Script/DAGameplay.DAPartySubsystem]
 *   RulesAsset=/Game/DarkAge/Parties/DA_PartyRules.DA_PartyRules
 */
UCLASS(Config = Game)
class DAGAMEPLAY_API UDAPartySubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDAPartySubsystem* Get(const UObject* WorldContextObject);

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	// ---- Reads (server) ----

	const FDAPartyRoster& GetRoster() const { return Roster; }
	const FDAPartyRules& GetRules() const { return Rules; }

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Party")
	bool AreInSameParty(const APlayerState* A, const APlayerState* B) const;

	/**
	 * True when a hit from SourceActor on TargetActor must do no damage: both resolve to players in the same party,
	 * and friendly fire is not allowed in the zone tier where the target stands. Anything that is not a player
	 * (creatures, traps with no instigator) is never blocked here.
	 */
	bool IsDamageBlocked(AActor* SourceActor, AActor* TargetActor) const;

	/** True when Looter may share Killer's exclusive window on a player's remains. */
	bool SharesLootWindow(const APlayerState* Killer, const APlayerState* Looter) const;

	/**
	 * Adds to Participants every partymate of a participant who is online, alive and within the rules' credit range of
	 * Location. Creatures call this before paying out loot and announcing the kill.
	 */
	void AddSharedKillCredit(TArray<TWeakObjectPtr<ADAPlayerState>>& Participants, const FVector& Location) const;

	// ---- Chat hook (server) ----

	/** The channel name a party chat uses, for example "Party.12". None for no party. */
	static FName MakeChannelName(const FDAPartyId& Party);

	/** Player's party id as a plain number, 0 for none. What the chat subsystem's party resolver returns. */
	int64 GetPartyIdValue(const FDAPlayerKey& Player) const;

	/** Sender's party, or an invalid id. */
	FDAPartyId GetPartyIdOf(const APlayerState* Player) const;

	/** Online members of Sender's party, Sender included. Empty when Sender is in no party: chat should refuse the line. */
	TArray<ADAPlayerState*> GetChatRecipients(const APlayerState* Sender) const;

	/** Everything that happened to parties, after it happened (joins, leaves, kicks, leader changes, invites). */
	FDAOnPartyEventNative OnPartyEventNative;

	// ---- Requests (server; UDAPartyComponent calls these after its own checks) ----

	EDAPartyResult Invite(ADAPlayerState* Actor, ADAPlayerState* Target);
	EDAPartyResult RespondToInvite(ADAPlayerState* Actor, const FDAPlayerKey& Inviter, bool bAccept);
	EDAPartyResult Leave(ADAPlayerState* Actor);
	EDAPartyResult Kick(ADAPlayerState* Actor, const FDAPlayerKey& Target);
	EDAPartyResult TransferLeadership(ADAPlayerState* Actor, const FDAPlayerKey& Target);
	EDAPartyResult Disband(ADAPlayerState* Actor);

#if !UE_BUILD_SHIPPING
	void DevDump() const;
#endif

protected:
	/** Tuning. Unset uses the built-in defaults. */
	UPROPERTY(Config)
	TSoftObjectPtr<UDAPartyRulesAsset> RulesAsset;

	/** Seconds between clock passes (invite expiry, offline members, leader handover). */
	UPROPERTY(Config)
	float TickIntervalSeconds = 1.f;

	/** Partymates count as associated for infamy (no infamy and no bounty claims between them). */
	UPROPERTY(Config)
	bool bInstallInfamyHooks = true;

private:
	bool IsServerWorld() const;
	double GetNow() const;
	void TickParties();
	/** Hands queued roster events to listeners and refreshes every online player's view. */
	void Publish();
	void RefreshViews(const TMap<FDAPlayerKey, ADAPlayerState*>& Online);
	TMap<FDAPlayerKey, ADAPlayerState*> GatherOnlinePlayers() const;
	static FDAPlayerKey KeyOf(const APlayerState* PlayerState);
	static bool IsAlive(const ADAPlayerState* PlayerState);

	FDAPartyRules Rules;
	FDAPartyRoster Roster;

	/** Last name each player was seen with this session, for member lists. Not saved. */
	mutable TMap<FDAPlayerKey, FString> LastKnownNames;

	FTimerHandle TickHandle;
};

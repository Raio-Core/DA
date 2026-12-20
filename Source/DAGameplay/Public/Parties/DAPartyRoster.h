// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Parties/DAPartyTypes.h"

/**
 * Every party on a server, as plain data with pure rules: invites, joining, leaving, kicks, leadership, offline
 * clean-up, and the questions the rest of the game asks (same party? may they hurt each other? who shares a kill?).
 * No world, actor or network is touched here. UDAPartySubsystem feeds it validated requests (the acting player is
 * always the server's own key for the connection, never something a client named) and the server world time.
 *
 * A player is in at most one party. A party always has at least two members: when it would drop to one it ends.
 * Everything that happened is queued as events; the subsystem takes them to refresh views and tell chat.
 */
struct DAGAMEPLAY_API FDAPartyRoster
{
	TMap<FDAPartyId, FDAParty> Parties;
	/** Which party each player is in. Kept in step with Parties. */
	TMap<FDAPlayerKey, FDAPartyId> MemberOf;
	TArray<FDAPartyInvite> Invites;
	/** Pairs that were in a party together recently, and until when they still count as associated. */
	TMap<FString, double> RecentlyGroupedUntil;
	int64 NextPartyId = 1;

	// ---- Queries ----

	const FDAParty* FindParty(const FDAPartyId& Id) const { return Parties.Find(Id); }
	FDAPartyId GetPartyOf(const FDAPlayerKey& Player) const;
	const FDAParty* FindPartyOf(const FDAPlayerKey& Player) const;
	bool IsLeader(const FDAPlayerKey& Player) const;

	/** True when both are valid, different players in the same party right now. */
	bool AreInSameParty(const FDAPlayerKey& A, const FDAPlayerKey& B) const;

	/** Same party now, or were within the association grace. Feeds infamy (no infamy, no bounty claims between them). */
	bool AreAssociated(const FDAPlayerKey& A, const FDAPlayerKey& B, double Now) const;

	/** True when a hit from Attacker on Defender in a zone of Tier must do no damage (party members, friendly fire off there). */
	bool ShouldBlockDamage(const FDAPlayerKey& Attacker, const FDAPlayerKey& Defender, EDAZoneRiskTier Tier, const FDAPartyRules& Rules) const;

	/** True when Looter may share Killer's exclusive window on a player's remains. */
	bool SharesLootWindow(const FDAPlayerKey& Killer, const FDAPlayerKey& Looter, const FDAPartyRules& Rules) const;

	/**
	 * Party members of anyone in Participants who are not participants themselves and pass IsEligible (online, alive,
	 * close enough: the subsystem decides). In the order found, no duplicates. Empty when shared credit is off.
	 */
	TArray<FDAPlayerKey> GetSharedCredit(const TArray<FDAPlayerKey>& Participants, TFunctionRef<bool(const FDAPlayerKey&)> IsEligible,
		const FDAPartyRules& Rules) const;

	/** Open, unexpired invites to Invitee. */
	TArray<FDAPartyInvite> GetInvitesFor(const FDAPlayerKey& Invitee, double Now) const;

	// ---- Changes ----

	/**
	 * Inviter asks Invitee to group. A solo inviter can always invite; in a party only the leader can, unless the
	 * rules let members. Re-inviting the same player refreshes the expiry.
	 */
	EDAPartyResult Invite(const FDAPlayerKey& Inviter, const FDAPlayerKey& Invitee, double Now, const FDAPartyRules& Rules);

	/** Invitee takes Inviter's invite: joins Inviter's party, or forms one with Inviter as leader. Drops the invitee's other invites. */
	EDAPartyResult AcceptInvite(const FDAPlayerKey& Invitee, const FDAPlayerKey& Inviter, double Now, const FDAPartyRules& Rules,
		FDAPartyId* OutParty = nullptr);

	EDAPartyResult DeclineInvite(const FDAPlayerKey& Invitee, const FDAPlayerKey& Inviter);

	/** Player leaves. A leaving leader hands over to the longest-serving online member. Two become one: the party ends. */
	EDAPartyResult Leave(const FDAPlayerKey& Player, double Now, const FDAPartyRules& Rules);

	/** The leader removes Target. */
	EDAPartyResult Kick(const FDAPlayerKey& Leader, const FDAPlayerKey& Target, double Now, const FDAPartyRules& Rules);

	/** The leader hands leadership to another member. */
	EDAPartyResult TransferLeadership(const FDAPlayerKey& Leader, const FDAPlayerKey& NewLeader);

	/** The leader ends the party for everyone. */
	EDAPartyResult Disband(const FDAPlayerKey& Leader, double Now, const FDAPartyRules& Rules);

	/**
	 * Marks members online or offline from the set of connected players, removes members offline longer than the
	 * rules allow, and hands leadership on from a leader offline too long.
	 */
	void UpdatePresence(const TSet<FDAPlayerKey>& Online, double Now, const FDAPartyRules& Rules);

	/** Drops expired invites and association memories. */
	void Expire(double Now);

	/** Everything that happened since the last call, oldest first. */
	TArray<FDAPartyEvent> TakeEvents();

	/** Order-independent key for a pair of players. */
	static FString PairKey(const FDAPlayerKey& A, const FDAPlayerKey& B);

private:
	TArray<FDAPartyEvent> PendingEvents;

	void AddEvent(EDAPartyEventType Type, const FDAPartyId& Party, const FDAPlayerKey& Player, const FDAPlayerKey& Other = FDAPlayerKey());
	bool CanInviteFrom(const FDAPlayerKey& Inviter, const FDAPartyRules& Rules) const;
	/** Removes Player from Party; hands over or ends the party as needed. EventType says why (Left, Kicked, RemovedOffline). */
	void RemoveMember(const FDAPartyId& PartyId, const FDAPlayerKey& Player, EDAPartyEventType EventType, const FDAPlayerKey& By,
		double Now, const FDAPartyRules& Rules);
	void EndParty(const FDAPartyId& PartyId, double Now, const FDAPartyRules& Rules);
	void RememberGrouped(const FDAPlayerKey& A, const FDAPlayerKey& B, double Now, const FDAPartyRules& Rules);
	/** Longest-serving online member other than Except, else longest-serving at all; empty if none. */
	static FDAPlayerKey PickSuccessor(const FDAParty& Party, const FDAPlayerKey& Except);
	void DropInvitesTo(const FDAPlayerKey& Invitee);
};

// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Parties/DAPartyRoster.h"

// ---- Rules ----

bool FDAPartyRules::Validate(FString& OutError) const
{
	if (MaxMembers < 2 || MaxMembers > 40)
	{
		OutError = TEXT("MaxMembers must be between 2 and 40");
		return false;
	}
	if (!(InviteLifetimeSeconds >= 5.f))
	{
		OutError = TEXT("InviteLifetimeSeconds must be at least 5");
		return false;
	}
	if (MaxOpenInvitesPerPlayer < 1 || MaxOpenInvitesPerPlayer > 50)
	{
		OutError = TEXT("MaxOpenInvitesPerPlayer must be between 1 and 50");
		return false;
	}
	// NaN fails every comparison, so each check is written to refuse it.
	if (!(KillCreditRange >= 0.f) || !(AssociationGraceSeconds >= 0.f) || !(OfflineRemovalSeconds >= 0.f) || !(LeaderHandoverSeconds >= 0.f))
	{
		OutError = TEXT("ranges and durations can't be negative");
		return false;
	}
	return true;
}

// ---- Queries ----

FDAPartyId FDAPartyRoster::GetPartyOf(const FDAPlayerKey& Player) const
{
	const FDAPartyId* Found = MemberOf.Find(Player);
	return Found ? *Found : FDAPartyId();
}

const FDAParty* FDAPartyRoster::FindPartyOf(const FDAPlayerKey& Player) const
{
	const FDAPartyId* Found = MemberOf.Find(Player);
	return Found ? Parties.Find(*Found) : nullptr;
}

bool FDAPartyRoster::IsLeader(const FDAPlayerKey& Player) const
{
	const FDAParty* Party = FindPartyOf(Player);
	return Party && Party->Leader == Player;
}

bool FDAPartyRoster::AreInSameParty(const FDAPlayerKey& A, const FDAPlayerKey& B) const
{
	if (!A.IsValid() || !B.IsValid() || A == B)
	{
		return false;
	}
	const FDAPartyId PartyA = GetPartyOf(A);
	return PartyA.IsValid() && PartyA == GetPartyOf(B);
}

bool FDAPartyRoster::AreAssociated(const FDAPlayerKey& A, const FDAPlayerKey& B, double Now) const
{
	if (AreInSameParty(A, B))
	{
		return true;
	}
	if (!A.IsValid() || !B.IsValid() || A == B)
	{
		return false;
	}
	const double* Until = RecentlyGroupedUntil.Find(PairKey(A, B));
	return Until && Now < *Until;
}

bool FDAPartyRoster::ShouldBlockDamage(const FDAPlayerKey& Attacker, const FDAPlayerKey& Defender, EDAZoneRiskTier Tier, const FDAPartyRules& Rules) const
{
	return AreInSameParty(Attacker, Defender) && !Rules.AllowsFriendlyFireIn(Tier);
}

bool FDAPartyRoster::SharesLootWindow(const FDAPlayerKey& Killer, const FDAPlayerKey& Looter, const FDAPartyRules& Rules) const
{
	return Rules.bShareKillerLootWindow && AreInSameParty(Killer, Looter);
}

TArray<FDAPlayerKey> FDAPartyRoster::GetSharedCredit(const TArray<FDAPlayerKey>& Participants, TFunctionRef<bool(const FDAPlayerKey&)> IsEligible,
	const FDAPartyRules& Rules) const
{
	TArray<FDAPlayerKey> Extra;
	if (!(Rules.KillCreditRange > 0.f))
	{
		return Extra;
	}
	TArray<FDAPartyId> Seen;
	for (const FDAPlayerKey& Participant : Participants)
	{
		const FDAParty* Party = FindPartyOf(Participant);
		if (!Party || Seen.Contains(Party->Id))
		{
			continue;
		}
		Seen.Add(Party->Id);
		for (const FDAPartyMember& Member : Party->Members)
		{
			if (!Participants.Contains(Member.Player) && !Extra.Contains(Member.Player) && IsEligible(Member.Player))
			{
				Extra.Add(Member.Player);
			}
		}
	}
	return Extra;
}

TArray<FDAPartyInvite> FDAPartyRoster::GetInvitesFor(const FDAPlayerKey& Invitee, double Now) const
{
	TArray<FDAPartyInvite> Out;
	for (const FDAPartyInvite& Invite : Invites)
	{
		if (Invite.Invitee == Invitee && Now < Invite.ExpiresAt)
		{
			Out.Add(Invite);
		}
	}
	return Out;
}

FString FDAPartyRoster::PairKey(const FDAPlayerKey& A, const FDAPlayerKey& B)
{
	// A separator no player id contains, in a fixed order, so (A, B) and (B, A) are one entry.
	const bool bAFirst = A.Id.Compare(B.Id, ESearchCase::CaseSensitive) <= 0;
	const FString& First = bAFirst ? A.Id : B.Id;
	const FString& Second = bAFirst ? B.Id : A.Id;
	return First + TEXT("\n") + Second;
}

// ---- Changes ----

bool FDAPartyRoster::CanInviteFrom(const FDAPlayerKey& Inviter, const FDAPartyRules& Rules) const
{
	const FDAParty* Party = FindPartyOf(Inviter);
	return !Party || Party->Leader == Inviter || Rules.bMembersCanInvite;
}

EDAPartyResult FDAPartyRoster::Invite(const FDAPlayerKey& Inviter, const FDAPlayerKey& Invitee, double Now, const FDAPartyRules& Rules)
{
	if (!Inviter.IsValid() || !Invitee.IsValid())
	{
		return EDAPartyResult::InvalidPlayer;
	}
	if (Inviter == Invitee)
	{
		return EDAPartyResult::CannotTargetSelf;
	}
	if (MemberOf.Contains(Invitee))
	{
		return EDAPartyResult::TargetInParty;
	}
	if (!CanInviteFrom(Inviter, Rules))
	{
		return EDAPartyResult::NotLeader;
	}
	const FDAParty* Party = FindPartyOf(Inviter);
	if (Party && Party->Members.Num() >= Rules.MaxMembers)
	{
		return EDAPartyResult::PartyFull;
	}

	const double ExpiresAt = Now + FMath::Max(5.0, static_cast<double>(Rules.InviteLifetimeSeconds));
	if (FDAPartyInvite* Existing = Invites.FindByPredicate([&](const FDAPartyInvite& I) { return I.Inviter == Inviter && I.Invitee == Invitee; }))
	{
		Existing->ExpiresAt = ExpiresAt;
		AddEvent(EDAPartyEventType::InviteSent, GetPartyOf(Inviter), Invitee, Inviter);
		return EDAPartyResult::Ok;
	}
	if (GetInvitesFor(Invitee, Now).Num() >= Rules.MaxOpenInvitesPerPlayer)
	{
		return EDAPartyResult::TooManyInvites;
	}

	FDAPartyInvite& New = Invites.AddDefaulted_GetRef();
	New.Inviter = Inviter;
	New.Invitee = Invitee;
	New.ExpiresAt = ExpiresAt;
	AddEvent(EDAPartyEventType::InviteSent, GetPartyOf(Inviter), Invitee, Inviter);
	return EDAPartyResult::Ok;
}

EDAPartyResult FDAPartyRoster::AcceptInvite(const FDAPlayerKey& Invitee, const FDAPlayerKey& Inviter, double Now, const FDAPartyRules& Rules,
	FDAPartyId* OutParty)
{
	if (!Invitee.IsValid() || !Inviter.IsValid())
	{
		return EDAPartyResult::InvalidPlayer;
	}
	const int32 InviteIndex = Invites.IndexOfByPredicate([&](const FDAPartyInvite& I)
	{
		return I.Inviter == Inviter && I.Invitee == Invitee && Now < I.ExpiresAt;
	});
	if (InviteIndex == INDEX_NONE)
	{
		return EDAPartyResult::NoInvite;
	}
	if (MemberOf.Contains(Invitee))
	{
		return EDAPartyResult::AlreadyInParty;
	}
	// The inviter may have joined someone else's party since, or lost the lead: the invite no longer stands.
	if (!CanInviteFrom(Inviter, Rules))
	{
		Invites.RemoveAt(InviteIndex);
		return EDAPartyResult::NoInvite;
	}

	FDAPartyId PartyId = GetPartyOf(Inviter);
	if (PartyId.IsValid())
	{
		FDAParty& Party = Parties[PartyId];
		if (Party.Members.Num() >= Rules.MaxMembers)
		{
			return EDAPartyResult::PartyFull;
		}
	}
	else
	{
		PartyId = FDAPartyId(NextPartyId++);
		FDAParty& Party = Parties.Add(PartyId, FDAParty());
		Party.Id = PartyId;
		Party.Leader = Inviter;
		FDAPartyMember& Leader = Party.Members.AddDefaulted_GetRef();
		Leader.Player = Inviter;
		Leader.JoinedAt = Now;
		MemberOf.Add(Inviter, PartyId);
		AddEvent(EDAPartyEventType::Formed, PartyId, Inviter);
		// Anyone else the solo inviter asked now joins this party when they accept; nothing to change.
	}

	FDAParty& Party = Parties[PartyId];
	FDAPartyMember& Member = Party.Members.AddDefaulted_GetRef();
	Member.Player = Invitee;
	Member.JoinedAt = Now;
	MemberOf.Add(Invitee, PartyId);
	DropInvitesTo(Invitee);
	AddEvent(EDAPartyEventType::Joined, PartyId, Invitee, Inviter);
	if (OutParty)
	{
		*OutParty = PartyId;
	}
	return EDAPartyResult::Ok;
}

EDAPartyResult FDAPartyRoster::DeclineInvite(const FDAPlayerKey& Invitee, const FDAPlayerKey& Inviter)
{
	const int32 Removed = Invites.RemoveAll([&](const FDAPartyInvite& I) { return I.Inviter == Inviter && I.Invitee == Invitee; });
	if (Removed == 0)
	{
		return EDAPartyResult::NoInvite;
	}
	AddEvent(EDAPartyEventType::InviteDeclined, GetPartyOf(Inviter), Invitee, Inviter);
	return EDAPartyResult::Ok;
}

EDAPartyResult FDAPartyRoster::Leave(const FDAPlayerKey& Player, double Now, const FDAPartyRules& Rules)
{
	const FDAPartyId PartyId = GetPartyOf(Player);
	if (!PartyId.IsValid())
	{
		return EDAPartyResult::NotInParty;
	}
	RemoveMember(PartyId, Player, EDAPartyEventType::Left, FDAPlayerKey(), Now, Rules);
	return EDAPartyResult::Ok;
}

EDAPartyResult FDAPartyRoster::Kick(const FDAPlayerKey& Leader, const FDAPlayerKey& Target, double Now, const FDAPartyRules& Rules)
{
	if (!Target.IsValid())
	{
		return EDAPartyResult::InvalidPlayer;
	}
	const FDAParty* Party = FindPartyOf(Leader);
	if (!Party)
	{
		return EDAPartyResult::NotInParty;
	}
	if (Party->Leader != Leader)
	{
		return EDAPartyResult::NotLeader;
	}
	if (Target == Leader)
	{
		return EDAPartyResult::CannotTargetSelf;
	}
	if (!Party->FindMember(Target))
	{
		return EDAPartyResult::NotAMember;
	}
	RemoveMember(Party->Id, Target, EDAPartyEventType::Kicked, Leader, Now, Rules);
	return EDAPartyResult::Ok;
}

EDAPartyResult FDAPartyRoster::TransferLeadership(const FDAPlayerKey& Leader, const FDAPlayerKey& NewLeader)
{
	if (!NewLeader.IsValid())
	{
		return EDAPartyResult::InvalidPlayer;
	}
	const FDAPartyId PartyId = GetPartyOf(Leader);
	if (!PartyId.IsValid())
	{
		return EDAPartyResult::NotInParty;
	}
	FDAParty& Party = Parties[PartyId];
	if (Party.Leader != Leader)
	{
		return EDAPartyResult::NotLeader;
	}
	if (NewLeader == Leader)
	{
		return EDAPartyResult::CannotTargetSelf;
	}
	if (!Party.FindMember(NewLeader))
	{
		return EDAPartyResult::NotAMember;
	}
	Party.Leader = NewLeader;
	AddEvent(EDAPartyEventType::LeaderChanged, PartyId, NewLeader, Leader);
	return EDAPartyResult::Ok;
}

EDAPartyResult FDAPartyRoster::Disband(const FDAPlayerKey& Leader, double Now, const FDAPartyRules& Rules)
{
	const FDAParty* Party = FindPartyOf(Leader);
	if (!Party)
	{
		return EDAPartyResult::NotInParty;
	}
	if (Party->Leader != Leader)
	{
		return EDAPartyResult::NotLeader;
	}
	EndParty(Party->Id, Now, Rules);
	return EDAPartyResult::Ok;
}

void FDAPartyRoster::UpdatePresence(const TSet<FDAPlayerKey>& Online, double Now, const FDAPartyRules& Rules)
{
	TArray<FDAPartyId> Ids;
	Parties.GetKeys(Ids);
	for (const FDAPartyId& Id : Ids)
	{
		FDAParty* Party = Parties.Find(Id);
		if (!Party)
		{
			continue;
		}
		TArray<FDAPlayerKey> ToRemove;
		for (FDAPartyMember& Member : Party->Members)
		{
			const bool bOnline = Online.Contains(Member.Player);
			if (bOnline)
			{
				Member.OfflineSince = -1.0;
				continue;
			}
			if (Member.OfflineSince < 0.0)
			{
				Member.OfflineSince = Now;
			}
			if (Rules.OfflineRemovalSeconds > 0.f && Now - Member.OfflineSince >= Rules.OfflineRemovalSeconds)
			{
				ToRemove.Add(Member.Player);
			}
		}
		for (const FDAPlayerKey& Player : ToRemove)
		{
			// The party may have ended on an earlier removal in this loop.
			if (GetPartyOf(Player) == Id)
			{
				RemoveMember(Id, Player, EDAPartyEventType::RemovedOffline, FDAPlayerKey(), Now, Rules);
			}
		}

		Party = Parties.Find(Id);
		if (!Party || !(Rules.LeaderHandoverSeconds > 0.f))
		{
			continue;
		}
		const FDAPartyMember* Leader = Party->FindMember(Party->Leader);
		if (Leader && !Leader->IsOnline() && Now - Leader->OfflineSince >= Rules.LeaderHandoverSeconds)
		{
			const FDAPlayerKey Successor = PickSuccessor(*Party, Party->Leader);
			const FDAPartyMember* Next = Successor.IsValid() ? Party->FindMember(Successor) : nullptr;
			// Only an online member takes over; if everyone is away the party just waits.
			if (Next && Next->IsOnline())
			{
				const FDAPlayerKey OldLeader = Party->Leader;
				Party->Leader = Successor;
				AddEvent(EDAPartyEventType::LeaderChanged, Id, Successor, OldLeader);
			}
		}
	}
}

void FDAPartyRoster::Expire(double Now)
{
	TArray<FDAPartyInvite> Expired;
	Invites.RemoveAll([&](const FDAPartyInvite& I)
	{
		if (Now < I.ExpiresAt)
		{
			return false;
		}
		Expired.Add(I);
		return true;
	});
	for (const FDAPartyInvite& Invite : Expired)
	{
		AddEvent(EDAPartyEventType::InviteExpired, GetPartyOf(Invite.Inviter), Invite.Invitee, Invite.Inviter);
	}

	TArray<FString> Stale;
	for (const auto& Pair : RecentlyGroupedUntil)
	{
		if (Now >= Pair.Value)
		{
			Stale.Add(Pair.Key);
		}
	}
	for (const FString& Key : Stale)
	{
		RecentlyGroupedUntil.Remove(Key);
	}
}

TArray<FDAPartyEvent> FDAPartyRoster::TakeEvents()
{
	TArray<FDAPartyEvent> Out = MoveTemp(PendingEvents);
	PendingEvents.Reset();
	return Out;
}

// ---- Private ----

void FDAPartyRoster::AddEvent(EDAPartyEventType Type, const FDAPartyId& Party, const FDAPlayerKey& Player, const FDAPlayerKey& Other)
{
	FDAPartyEvent& Event = PendingEvents.AddDefaulted_GetRef();
	Event.Type = Type;
	Event.Party = Party;
	Event.Player = Player;
	Event.Other = Other;
}

void FDAPartyRoster::RemoveMember(const FDAPartyId& PartyId, const FDAPlayerKey& Player, EDAPartyEventType EventType, const FDAPlayerKey& By,
	double Now, const FDAPartyRules& Rules)
{
	FDAParty* Party = Parties.Find(PartyId);
	if (!Party || !Party->FindMember(Player))
	{
		return;
	}
	if (Party->Members.Num() <= 2)
	{
		// Leaving a party of two ends it; the event for the leaver comes first so chat reads in order.
		for (const FDAPartyMember& Other : Party->Members)
		{
			RememberGrouped(Player, Other.Player, Now, Rules);
		}
		const FDAPlayerKey Leaving = Player; // Player may refer into the member list we are about to change.
		Party->Members.RemoveAll([&Leaving](const FDAPartyMember& Member) { return Member.Player == Leaving; });
		MemberOf.Remove(Leaving);
		Invites.RemoveAll([&Leaving](const FDAPartyInvite& I) { return I.Inviter == Leaving; });
		AddEvent(EventType, PartyId, Leaving, By);
		EndParty(PartyId, Now, Rules);
		return;
	}

	const FDAPlayerKey Leaving = Player;
	for (const FDAPartyMember& Other : Party->Members)
	{
		RememberGrouped(Leaving, Other.Player, Now, Rules);
	}
	const bool bWasLeader = Party->Leader == Leaving;
	const FDAPlayerKey Successor = bWasLeader ? PickSuccessor(*Party, Leaving) : FDAPlayerKey();
	Party->Members.RemoveAll([&Leaving](const FDAPartyMember& Member) { return Member.Player == Leaving; });
	MemberOf.Remove(Leaving);
	AddEvent(EventType, PartyId, Leaving, By);
	if (bWasLeader)
	{
		Party->Leader = Successor;
		AddEvent(EDAPartyEventType::LeaderChanged, PartyId, Successor, Leaving);
	}
	// Invites someone sent stand only while they are in the party and allowed to send them.
	Invites.RemoveAll([&Leaving](const FDAPartyInvite& I) { return I.Inviter == Leaving; });
}

void FDAPartyRoster::EndParty(const FDAPartyId& PartyId, double Now, const FDAPartyRules& Rules)
{
	FDAParty* Party = Parties.Find(PartyId);
	if (!Party)
	{
		return;
	}
	for (const FDAPartyMember& A : Party->Members)
	{
		for (const FDAPartyMember& B : Party->Members)
		{
			RememberGrouped(A.Player, B.Player, Now, Rules);
		}
	}
	FDAPlayerKey Last;
	for (const FDAPartyMember& Member : Party->Members)
	{
		MemberOf.Remove(Member.Player);
		Invites.RemoveAll([&Member](const FDAPartyInvite& I) { return I.Inviter == Member.Player; });
		Last = Member.Player;
	}
	// A party ended by its leader has everyone still in it; one ended by its second-to-last member leaving has one.
	const FDAPlayerKey Remaining = Party->Members.Num() == 1 ? Last : FDAPlayerKey();
	Parties.Remove(PartyId);
	AddEvent(EDAPartyEventType::Disbanded, PartyId, Remaining);
}

void FDAPartyRoster::RememberGrouped(const FDAPlayerKey& A, const FDAPlayerKey& B, double Now, const FDAPartyRules& Rules)
{
	if (A == B || !A.IsValid() || !B.IsValid() || !(Rules.AssociationGraceSeconds > 0.f))
	{
		return;
	}
	double& Until = RecentlyGroupedUntil.FindOrAdd(PairKey(A, B));
	Until = FMath::Max(Until, Now + static_cast<double>(Rules.AssociationGraceSeconds));
}

FDAPlayerKey FDAPartyRoster::PickSuccessor(const FDAParty& Party, const FDAPlayerKey& Except)
{
	const FDAPartyMember* Best = nullptr;
	for (const FDAPartyMember& Member : Party.Members)
	{
		if (Member.Player == Except)
		{
			continue;
		}
		// Online beats offline; then the longest-serving (members are in join order, so the first wins a tie).
		if (!Best || (Member.IsOnline() && !Best->IsOnline()) || (Member.IsOnline() == Best->IsOnline() && Member.JoinedAt < Best->JoinedAt))
		{
			Best = &Member;
		}
	}
	return Best ? Best->Player : FDAPlayerKey();
}

void FDAPartyRoster::DropInvitesTo(const FDAPlayerKey& Invitee)
{
	Invites.RemoveAll([&Invitee](const FDAPartyInvite& I) { return I.Invitee == Invitee; });
}

// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Guilds/DAGuildRoster.h"

namespace DAGuildRosterPrivate
{
	bool IsAsciiLetterOrDigit(TCHAR C)
	{
		return (C >= TEXT('a') && C <= TEXT('z')) || (C >= TEXT('A') && C <= TEXT('Z')) || (C >= TEXT('0') && C <= TEXT('9'));
	}

	FString ToUpperAscii(const FString& In)
	{
		FString Out = In;
		for (int32 I = 0; I < Out.Len(); ++I)
		{
			const TCHAR C = Out[I];
			if (C >= TEXT('a') && C <= TEXT('z'))
			{
				Out[I] = TCHAR(C - TEXT('a') + TEXT('A'));
			}
		}
		return Out;
	}
}

// ---- Rules ----

bool FDAGuildRules::Validate(FString& OutError) const
{
	if (MinNameLength < 1 || MaxNameLength < MinNameLength)
	{
		OutError = TEXT("Name lengths are out of order");
		return false;
	}
	if (MinTagLength < 1 || MaxTagLength < MinTagLength)
	{
		OutError = TEXT("Tag lengths are out of order");
		return false;
	}
	if (MaxMembers < 1 || MaxOpenInvitesPerGuild < 1 || InviteLifetimeSeconds < 1 || JoinCooldownSeconds < 0)
	{
		OutError = TEXT("Membership limits must be positive");
		return false;
	}
	if (SetSiegeWindowRank == EDAGuildRank::Recruit || ReleaseTerritoryRank == EDAGuildRank::Recruit
		|| WithdrawRank == EDAGuildRank::Recruit || DeclareSiegeRank == EDAGuildRank::Recruit)
	{
		OutError = TEXT("Recruits may not move coin, release land, set windows or declare sieges");
		return false;
	}
	return true;
}

// ---- Guild ----

const FDAGuildMember* FDAGuild::FindMember(const FDAPlayerKey& Player) const
{
	return Members.FindByPredicate([&Player](const FDAGuildMember& M) { return M.Player == Player; });
}

FDAGuildMember* FDAGuild::FindMember(const FDAPlayerKey& Player)
{
	return Members.FindByPredicate([&Player](const FDAGuildMember& M) { return M.Player == Player; });
}

const FDAGuildMember* FDAGuild::GetLeader() const
{
	return Members.FindByPredicate([](const FDAGuildMember& M) { return M.Rank == EDAGuildRank::Leader; });
}

// ---- Queries ----

FDAGuildId FDAGuildRoster::GetGuildOf(const FDAPlayerKey& Player) const
{
	const FDAGuildId* Id = MemberOf.Find(Player);
	return Id ? *Id : FDAGuildId();
}

const FDAGuild* FDAGuildRoster::FindGuildOf(const FDAPlayerKey& Player) const
{
	const FDAGuildId Id = GetGuildOf(Player);
	return Id.IsValid() ? Guilds.Find(Id) : nullptr;
}

const FDAGuild* FDAGuildRoster::FindGuildByTag(const FString& Tag) const
{
	const FString Upper = DAGuildRosterPrivate::ToUpperAscii(Tag);
	for (const auto& Pair : Guilds)
	{
		if (Pair.Value.Tag == Upper)
		{
			return &Pair.Value;
		}
	}
	return nullptr;
}

bool FDAGuildRoster::GetRank(const FDAPlayerKey& Player, EDAGuildRank& OutRank) const
{
	const FDAGuild* Guild = FindGuildOf(Player);
	const FDAGuildMember* Member = Guild ? Guild->FindMember(Player) : nullptr;
	if (!Member)
	{
		return false;
	}
	OutRank = Member->Rank;
	return true;
}

bool FDAGuildRoster::AreGuildmates(const FDAPlayerKey& A, const FDAPlayerKey& B) const
{
	if (!A.IsValid() || !B.IsValid() || A == B)
	{
		return false;
	}
	const FDAGuildId GuildA = GetGuildOf(A);
	return GuildA.IsValid() && GuildA == GetGuildOf(B);
}

bool FDAGuildRoster::HasRank(const FDAPlayerKey& Player, const FDAGuildId& Guild, EDAGuildRank Rank) const
{
	EDAGuildRank Actual;
	return Guild.IsValid() && GetGuildOf(Player) == Guild && GetRank(Player, Actual) && Actual >= Rank;
}

const FDAGuildInvite* FDAGuildRoster::FindInvite(const FDAGuildId& Guild, const FDAPlayerKey& Invitee) const
{
	return Invites.FindByPredicate([&](const FDAGuildInvite& I) { return I.Guild == Guild && I.Invitee == Invitee; });
}

bool FDAGuildRoster::IsValidName(const FString& Name, const FDAGuildRules& Rules)
{
	const int32 Len = Name.Len();
	if (Len < Rules.MinNameLength || Len > Rules.MaxNameLength)
	{
		return false;
	}
	if (Name[0] == TEXT(' ') || Name[Len - 1] == TEXT(' '))
	{
		return false;
	}
	bool bHasLetter = false;
	for (int32 I = 0; I < Len; ++I)
	{
		const TCHAR C = Name[I];
		const bool bAllowedPunctuation = C == TEXT(' ') || C == TEXT('\'') || C == TEXT('-');
		if (!DAGuildRosterPrivate::IsAsciiLetterOrDigit(C) && !bAllowedPunctuation)
		{
			return false;
		}
		if (C == TEXT(' ') && I > 0 && Name[I - 1] == TEXT(' '))
		{
			return false;
		}
		bHasLetter |= (C >= TEXT('a') && C <= TEXT('z')) || (C >= TEXT('A') && C <= TEXT('Z'));
	}
	return bHasLetter;
}

bool FDAGuildRoster::IsValidTag(const FString& Tag, const FDAGuildRules& Rules)
{
	const int32 Len = Tag.Len();
	if (Len < Rules.MinTagLength || Len > Rules.MaxTagLength)
	{
		return false;
	}
	for (int32 I = 0; I < Len; ++I)
	{
		if (!DAGuildRosterPrivate::IsAsciiLetterOrDigit(Tag[I]))
		{
			return false;
		}
	}
	return true;
}

bool FDAGuildRoster::IsOnJoinCooldown(const FDAPlayerKey& Player, int64 Now) const
{
	const int64* Until = JoinCooldownUntil.Find(Player);
	return Until && Now < *Until;
}

// ---- Changes ----

EDAGuildResult FDAGuildRoster::CreateGuild(const FDAPlayerKey& Founder, const FString& Name, const FString& Tag, int64 Now,
	const FDAGuildRules& Rules, FDAGuildId* OutId)
{
	if (!Founder.IsValid())
	{
		return EDAGuildResult::InvalidPlayer;
	}
	if (GetGuildOf(Founder).IsValid())
	{
		return EDAGuildResult::AlreadyInGuild;
	}
	if (IsOnJoinCooldown(Founder, Now))
	{
		return EDAGuildResult::JoinCooldown;
	}
	if (!IsValidName(Name, Rules))
	{
		return EDAGuildResult::NameInvalid;
	}
	if (!IsValidTag(Tag, Rules))
	{
		return EDAGuildResult::TagInvalid;
	}
	const FString UpperName = DAGuildRosterPrivate::ToUpperAscii(Name);
	for (const auto& Pair : Guilds)
	{
		if (DAGuildRosterPrivate::ToUpperAscii(Pair.Value.Name) == UpperName)
		{
			return EDAGuildResult::NameTaken;
		}
	}
	if (FindGuildByTag(Tag))
	{
		return EDAGuildResult::TagTaken;
	}

	FDAGuild Guild;
	Guild.Id = FDAGuildId(NextGuildId++);
	Guild.Name = Name;
	Guild.Tag = DAGuildRosterPrivate::ToUpperAscii(Tag);
	Guild.CreatedAt = Now;
	FDAGuildMember& Leader = Guild.Members.AddDefaulted_GetRef();
	Leader.Player = Founder;
	Leader.Rank = EDAGuildRank::Leader;
	Leader.JoinedAt = Now;

	MemberOf.Add(Founder, Guild.Id);
	Invites.RemoveAll([&Founder](const FDAGuildInvite& I) { return I.Invitee == Founder; });
	if (OutId)
	{
		*OutId = Guild.Id;
	}
	Guilds.Add(Guild.Id, Guild);
	return EDAGuildResult::Ok;
}

EDAGuildResult FDAGuildRoster::Invite(const FDAPlayerKey& Inviter, const FDAPlayerKey& Invitee, int64 Now, const FDAGuildRules& Rules)
{
	if (!Inviter.IsValid() || !Invitee.IsValid() || Inviter == Invitee)
	{
		return EDAGuildResult::InvalidPlayer;
	}
	const FDAGuildId GuildId = GetGuildOf(Inviter);
	const FDAGuild* Guild = GuildId.IsValid() ? Guilds.Find(GuildId) : nullptr;
	if (!Guild)
	{
		return EDAGuildResult::NotInGuild;
	}
	if (!HasRank(Inviter, GuildId, Rules.InviteRank))
	{
		return EDAGuildResult::RankTooLow;
	}
	if (GetGuildOf(Invitee).IsValid())
	{
		return EDAGuildResult::AlreadyInGuild;
	}
	if (Guild->NumMembers() >= Rules.MaxMembers)
	{
		return EDAGuildResult::GuildFull;
	}

	for (FDAGuildInvite& Existing : Invites)
	{
		if (Existing.Guild == GuildId && Existing.Invitee == Invitee)
		{
			Existing.InvitedBy = Inviter;
			Existing.ExpiresAt = Now + Rules.InviteLifetimeSeconds;
			return EDAGuildResult::Ok;
		}
	}

	int32 OpenForGuild = 0;
	for (const FDAGuildInvite& Existing : Invites)
	{
		OpenForGuild += (Existing.Guild == GuildId && Existing.ExpiresAt > Now) ? 1 : 0;
	}
	if (OpenForGuild >= Rules.MaxOpenInvitesPerGuild)
	{
		return EDAGuildResult::TooManyInvites;
	}

	FDAGuildInvite& New = Invites.AddDefaulted_GetRef();
	New.Guild = GuildId;
	New.Invitee = Invitee;
	New.InvitedBy = Inviter;
	New.ExpiresAt = Now + Rules.InviteLifetimeSeconds;
	return EDAGuildResult::Ok;
}

EDAGuildResult FDAGuildRoster::AcceptInvite(const FDAPlayerKey& Invitee, const FDAGuildId& GuildId, int64 Now, const FDAGuildRules& Rules)
{
	if (!Invitee.IsValid())
	{
		return EDAGuildResult::InvalidPlayer;
	}
	const int32 Index = Invites.IndexOfByPredicate([&](const FDAGuildInvite& I) { return I.Guild == GuildId && I.Invitee == Invitee; });
	if (Index == INDEX_NONE)
	{
		return EDAGuildResult::NoInvite;
	}
	if (Invites[Index].ExpiresAt <= Now)
	{
		Invites.RemoveAt(Index);
		return EDAGuildResult::InviteExpired;
	}
	FDAGuild* Guild = Guilds.Find(GuildId);
	if (!Guild)
	{
		Invites.RemoveAt(Index);
		return EDAGuildResult::NoSuchGuild;
	}
	if (GetGuildOf(Invitee).IsValid())
	{
		return EDAGuildResult::AlreadyInGuild;
	}
	if (IsOnJoinCooldown(Invitee, Now))
	{
		return EDAGuildResult::JoinCooldown;
	}
	if (Guild->NumMembers() >= Rules.MaxMembers)
	{
		return EDAGuildResult::GuildFull;
	}

	FDAGuildMember& Member = Guild->Members.AddDefaulted_GetRef();
	Member.Player = Invitee;
	Member.Rank = EDAGuildRank::Recruit;
	Member.JoinedAt = Now;
	MemberOf.Add(Invitee, GuildId);
	Invites.RemoveAll([&Invitee](const FDAGuildInvite& I) { return I.Invitee == Invitee; });
	return EDAGuildResult::Ok;
}

EDAGuildResult FDAGuildRoster::DeclineInvite(const FDAPlayerKey& Invitee, const FDAGuildId& GuildId)
{
	const int32 Removed = Invites.RemoveAll([&](const FDAGuildInvite& I) { return I.Guild == GuildId && I.Invitee == Invitee; });
	return Removed > 0 ? EDAGuildResult::Ok : EDAGuildResult::NoInvite;
}

EDAGuildResult FDAGuildRoster::Leave(const FDAPlayerKey& Player, int64 Now, const FDAGuildRules& Rules, FDAGuildId* OutDisbanded)
{
	const FDAGuildId GuildId = GetGuildOf(Player);
	FDAGuild* Guild = GuildId.IsValid() ? Guilds.Find(GuildId) : nullptr;
	const FDAGuildMember* Member = Guild ? Guild->FindMember(Player) : nullptr;
	if (!Member)
	{
		return EDAGuildResult::NotInGuild;
	}
	if (Member->Rank == EDAGuildRank::Leader)
	{
		if (Guild->NumMembers() > 1)
		{
			return EDAGuildResult::LeaderMustTransfer;
		}
		// Last member out: the guild goes with them, unless a siege still needs it or it still holds coin.
		if (IsSiegeLocked && IsSiegeLocked(GuildId))
		{
			return EDAGuildResult::SiegeLocked;
		}
		if (Guild->Treasury > 0)
		{
			return EDAGuildResult::TreasuryNotEmpty;
		}
		RemoveGuild(GuildId, Now, Rules);
		if (OutDisbanded)
		{
			*OutDisbanded = GuildId;
		}
		return EDAGuildResult::Ok;
	}
	RemoveMember(*Guild, Player, Now, Rules);
	return EDAGuildResult::Ok;
}

EDAGuildResult FDAGuildRoster::Kick(const FDAPlayerKey& Actor, const FDAPlayerKey& Target, int64 Now, const FDAGuildRules& Rules)
{
	if (!Actor.IsValid() || !Target.IsValid() || Actor == Target)
	{
		return EDAGuildResult::InvalidPlayer;
	}
	const FDAGuildId GuildId = GetGuildOf(Actor);
	FDAGuild* Guild = GuildId.IsValid() ? Guilds.Find(GuildId) : nullptr;
	const FDAGuildMember* ActorMember = Guild ? Guild->FindMember(Actor) : nullptr;
	if (!ActorMember)
	{
		return EDAGuildResult::NotInGuild;
	}
	if (ActorMember->Rank < Rules.KickRank)
	{
		return EDAGuildResult::RankTooLow;
	}
	const FDAGuildMember* TargetMember = Guild->FindMember(Target);
	if (!TargetMember)
	{
		return EDAGuildResult::TargetNotInGuild;
	}
	if (TargetMember->Rank >= ActorMember->Rank)
	{
		return EDAGuildResult::TargetOutranks;
	}
	RemoveMember(*Guild, Target, Now, Rules);
	return EDAGuildResult::Ok;
}

EDAGuildResult FDAGuildRoster::SetRank(const FDAPlayerKey& Actor, const FDAPlayerKey& Target, EDAGuildRank NewRank, const FDAGuildRules& Rules)
{
	if (!Actor.IsValid() || !Target.IsValid() || Actor == Target)
	{
		return EDAGuildResult::InvalidPlayer;
	}
	if (NewRank > EDAGuildRank::Leader)
	{
		return EDAGuildResult::InvalidRank;
	}
	const FDAGuildId GuildId = GetGuildOf(Actor);
	FDAGuild* Guild = GuildId.IsValid() ? Guilds.Find(GuildId) : nullptr;
	const FDAGuildMember* ActorMember = Guild ? Guild->FindMember(Actor) : nullptr;
	if (!ActorMember)
	{
		return EDAGuildResult::NotInGuild;
	}
	if (ActorMember->Rank < Rules.SetRankRank)
	{
		return EDAGuildResult::RankTooLow;
	}
	FDAGuildMember* TargetMember = Guild->FindMember(Target);
	if (!TargetMember)
	{
		return EDAGuildResult::TargetNotInGuild;
	}
	if (TargetMember->Rank >= ActorMember->Rank)
	{
		return EDAGuildResult::TargetOutranks;
	}
	if (NewRank == EDAGuildRank::Leader || NewRank >= ActorMember->Rank)
	{
		return EDAGuildResult::InvalidRank;
	}
	TargetMember->Rank = NewRank;
	return EDAGuildResult::Ok;
}

EDAGuildResult FDAGuildRoster::TransferLeadership(const FDAPlayerKey& Leader, const FDAPlayerKey& NewLeader)
{
	if (!Leader.IsValid() || !NewLeader.IsValid() || Leader == NewLeader)
	{
		return EDAGuildResult::InvalidPlayer;
	}
	const FDAGuildId GuildId = GetGuildOf(Leader);
	FDAGuild* Guild = GuildId.IsValid() ? Guilds.Find(GuildId) : nullptr;
	FDAGuildMember* LeaderMember = Guild ? Guild->FindMember(Leader) : nullptr;
	if (!LeaderMember)
	{
		return EDAGuildResult::NotInGuild;
	}
	if (LeaderMember->Rank != EDAGuildRank::Leader)
	{
		return EDAGuildResult::RankTooLow;
	}
	FDAGuildMember* NewMember = Guild->FindMember(NewLeader);
	if (!NewMember)
	{
		return EDAGuildResult::TargetNotInGuild;
	}
	// Both point into the same member array; nothing is added or removed here, so both stay valid.
	NewMember->Rank = EDAGuildRank::Leader;
	LeaderMember->Rank = EDAGuildRank::Officer;
	return EDAGuildResult::Ok;
}

EDAGuildResult FDAGuildRoster::Disband(const FDAPlayerKey& Leader, int64 Now, const FDAGuildRules& Rules, FDAGuildId* OutDisbanded)
{
	const FDAGuildId GuildId = GetGuildOf(Leader);
	const FDAGuild* Guild = GuildId.IsValid() ? Guilds.Find(GuildId) : nullptr;
	const FDAGuildMember* Member = Guild ? Guild->FindMember(Leader) : nullptr;
	if (!Member)
	{
		return EDAGuildResult::NotInGuild;
	}
	if (Member->Rank != EDAGuildRank::Leader)
	{
		return EDAGuildResult::RankTooLow;
	}
	if (IsSiegeLocked && IsSiegeLocked(GuildId))
	{
		return EDAGuildResult::SiegeLocked;
	}
	// Coin is the economy's most important balance: it leaves a treasury only through a withdrawal into a wallet,
	// never by disappearing with the guild.
	if (Guild->Treasury > 0)
	{
		return EDAGuildResult::TreasuryNotEmpty;
	}
	RemoveGuild(GuildId, Now, Rules);
	if (OutDisbanded)
	{
		*OutDisbanded = GuildId;
	}
	return EDAGuildResult::Ok;
}

EDAGuildResult FDAGuildRoster::AddToTreasury(const FDAGuildId& GuildId, int64 Amount)
{
	FDAGuild* Guild = Guilds.Find(GuildId);
	if (!Guild)
	{
		return EDAGuildResult::NoSuchGuild;
	}
	if (Amount <= 0 || Guild->Treasury > MAX_int64 - Amount)
	{
		return EDAGuildResult::InvalidAmount;
	}
	Guild->Treasury += Amount;
	return EDAGuildResult::Ok;
}

EDAGuildResult FDAGuildRoster::TakeFromTreasury(const FDAGuildId& GuildId, int64 Amount)
{
	FDAGuild* Guild = Guilds.Find(GuildId);
	if (!Guild)
	{
		return EDAGuildResult::NoSuchGuild;
	}
	if (Amount < 0)
	{
		return EDAGuildResult::InvalidAmount;
	}
	if (Guild->Treasury < Amount)
	{
		return EDAGuildResult::NotEnoughTreasury;
	}
	Guild->Treasury -= Amount;
	return EDAGuildResult::Ok;
}

EDAGuildResult FDAGuildRoster::CanWithdraw(const FDAPlayerKey& Player, int64 Amount, const FDAGuildRules& Rules, FDAGuildId& OutGuild) const
{
	OutGuild = GetGuildOf(Player);
	const FDAGuild* Guild = OutGuild.IsValid() ? Guilds.Find(OutGuild) : nullptr;
	if (!Guild)
	{
		return EDAGuildResult::NotInGuild;
	}
	if (!HasRank(Player, OutGuild, Rules.WithdrawRank))
	{
		return EDAGuildResult::RankTooLow;
	}
	if (Amount <= 0)
	{
		return EDAGuildResult::InvalidAmount;
	}
	if (Guild->Treasury < Amount)
	{
		return EDAGuildResult::NotEnoughTreasury;
	}
	return EDAGuildResult::Ok;
}

void FDAGuildRoster::Expire(int64 Now)
{
	Invites.RemoveAll([Now](const FDAGuildInvite& I) { return I.ExpiresAt <= Now; });
	TArray<FDAPlayerKey> Done;
	for (const auto& Pair : JoinCooldownUntil)
	{
		if (Pair.Value <= Now)
		{
			Done.Add(Pair.Key);
		}
	}
	for (const FDAPlayerKey& Key : Done)
	{
		JoinCooldownUntil.Remove(Key);
	}
}

// ---- Private ----

void FDAGuildRoster::RemoveMember(FDAGuild& Guild, const FDAPlayerKey& Player, int64 Now, const FDAGuildRules& Rules)
{
	Guild.Members.RemoveAll([&Player](const FDAGuildMember& M) { return M.Player == Player; });
	MemberOf.Remove(Player);
	if (Rules.JoinCooldownSeconds > 0)
	{
		JoinCooldownUntil.Add(Player, Now + Rules.JoinCooldownSeconds);
	}
}

void FDAGuildRoster::RemoveGuild(const FDAGuildId& Id, int64 Now, const FDAGuildRules& Rules)
{
	FDAGuild* Guild = Guilds.Find(Id);
	if (!Guild)
	{
		return;
	}
	// Copy: RemoveMember edits the array we would be walking.
	const TArray<FDAGuildMember> Members = Guild->Members;
	for (const FDAGuildMember& Member : Members)
	{
		RemoveMember(*Guild, Member.Player, Now, Rules);
	}
	Invites.RemoveAll([&Id](const FDAGuildInvite& I) { return I.Guild == Id; });
	// Leave and Disband refuse while the treasury holds coin, so a removed guild is always empty.
	ensureMsgf(Guild->Treasury == 0, TEXT("Guild %lld removed with %lld coin in its treasury"), Id.Value, Guild->Treasury);
	Guilds.Remove(Id);
}

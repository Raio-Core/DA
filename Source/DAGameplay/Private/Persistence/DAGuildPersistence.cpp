// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Persistence/DAGuildPersistence.h"
#include "Persistence/DASaveCodec.h"

namespace DAGuildPersistenceInternal
{
	template <typename KeyType, typename ValueType>
	TArray<KeyType> SortedKeys(const TMap<KeyType, ValueType>& Map, TFunctionRef<bool(const KeyType&, const KeyType&)> Less)
	{
		TArray<KeyType> Keys;
		Map.GetKeys(Keys);
		Keys.Sort(Less);
		return Keys;
	}

	void WriteGuildId(FDASaveWriter& W, const FDAGuildId& Id) { W.WriteI64(Id.Value); }

	bool ReadGuildId(FDASaveReader& R, FDAGuildId& Out)
	{
		int64 Value = 0;
		if (!R.ReadI64(Value))
		{
			return false;
		}
		Out = FDAGuildId(Value);
		return true;
	}

	bool Fail(FString& OutError, const TCHAR* Reason)
	{
		OutError = Reason;
		return false;
	}
}

void DAGuildPersistence::Write(const FDAGuildRoster& Roster, const FDATerritoryMap& Map, TArray<uint8>& OutData)
{
	using namespace DAGuildPersistenceInternal;
	FDASaveWriter W;

	// ---- Roster ----
	W.WriteI64(Roster.NextGuildId);
	const TArray<FDAGuildId> GuildIds = SortedKeys<FDAGuildId, FDAGuild>(Roster.Guilds, [](const FDAGuildId& A, const FDAGuildId& B) { return A.Value < B.Value; });
	W.WriteU32(GuildIds.Num());
	for (const FDAGuildId& Id : GuildIds)
	{
		const FDAGuild& Guild = Roster.Guilds[Id];
		WriteGuildId(W, Guild.Id);
		W.WriteString(Guild.Name);
		W.WriteString(Guild.Tag);
		W.WriteI64(Guild.CreatedAt);
		W.WriteI64(Guild.Treasury);
		W.WriteU32(Guild.Members.Num());
		for (const FDAGuildMember& Member : Guild.Members)
		{
			W.WriteString(Member.Player.Id);
			W.WriteU8(static_cast<uint8>(Member.Rank));
			W.WriteI64(Member.JoinedAt);
		}
	}
	W.WriteU32(Roster.Invites.Num());
	for (const FDAGuildInvite& Invite : Roster.Invites)
	{
		WriteGuildId(W, Invite.Guild);
		W.WriteString(Invite.Invitee.Id);
		W.WriteString(Invite.InvitedBy.Id);
		W.WriteI64(Invite.ExpiresAt);
	}
	const TArray<FDAPlayerKey> CooldownKeys = SortedKeys<FDAPlayerKey, int64>(Roster.JoinCooldownUntil, [](const FDAPlayerKey& A, const FDAPlayerKey& B) { return A.Id < B.Id; });
	W.WriteU32(CooldownKeys.Num());
	for (const FDAPlayerKey& Key : CooldownKeys)
	{
		W.WriteString(Key.Id);
		W.WriteI64(Roster.JoinCooldownUntil[Key]);
	}

	// ---- Territories ----
	W.WriteI64(Map.NextSiegeId);
	TArray<FName> TerritoryIds;
	Map.Territories.GetKeys(TerritoryIds);
	TerritoryIds.Sort([](const FName& A, const FName& B) { return A.LexicalLess(B); });
	W.WriteU32(TerritoryIds.Num());
	for (const FName TerritoryId : TerritoryIds)
	{
		const FDATerritoryState& T = Map.Territories[TerritoryId];
		const FDASiege* Siege = Map.FindSiege(T.SiegeId);
		W.WriteName(TerritoryId);
		WriteGuildId(W, T.Owner);
		W.WriteI64(T.HeldSince);
		W.WriteI64(T.ProtectedUntil);
		W.WriteI64(T.NextUpkeepAt);
		W.WriteI32(T.MissedUpkeep);
		W.WriteI32(T.WindowHourOfWeek);
		W.WriteI64(T.WindowChangedAt);
		// A siege that already ended is not saved, so the territory must not point at it.
		W.WriteI64((Siege && Siege->IsOpen()) ? T.SiegeId : 0);
	}

	// ---- Open sieges (finished ones are history, not state) ----
	TArray<int64> SiegeIds;
	for (const TPair<int64, FDASiege>& Pair : Map.Sieges)
	{
		if (Pair.Value.IsOpen())
		{
			SiegeIds.Add(Pair.Key);
		}
	}
	SiegeIds.Sort();
	W.WriteU32(SiegeIds.Num());
	for (const int64 SiegeId : SiegeIds)
	{
		const FDASiege& S = Map.Sieges[SiegeId];
		W.WriteI64(S.Id);
		W.WriteName(S.TerritoryId);
		WriteGuildId(W, S.Attacker);
		WriteGuildId(W, S.Defender);
		W.WriteString(S.DeclaredBy.Id);
		W.WriteI64(S.DeclaredAt);
		W.WriteI64(S.StartsAt);
		W.WriteI64(S.EndsAt);
		W.WriteU8(static_cast<uint8>(S.Phase));
		W.WriteI64(S.EscrowedCost);
		W.WriteU32(S.Objectives.Num());
		for (const FDASiegeObjectiveState& Objective : S.Objectives)
		{
			W.WriteFloat(Objective.Progress);
			W.WriteU8(static_cast<uint8>(Objective.Holder));
		}
		W.WriteFloat(S.AllHeldSeconds);
	}

	// ---- Failed sieges (the redeclare cooldown) ----
	W.WriteU32(Map.FailedSieges.Num());
	for (const FDATerritoryMap::FFailedSiege& Failed : Map.FailedSieges)
	{
		WriteGuildId(W, Failed.Attacker);
		W.WriteName(Failed.TerritoryId);
		W.WriteI64(Failed.EndedAt);
	}

	OutData = W.GetBuffer();
}

bool DAGuildPersistence::Read(uint32 SavedVersion, const TArray<uint8>& Data, FDAGuildRoster& OutRoster, FDATerritoryMap& OutMap, FString& OutError)
{
	using namespace DAGuildPersistenceInternal;
	if (SavedVersion != SectionVersion)
	{
		return Fail(OutError, TEXT("guild section is a different version and no migration exists"));
	}

	FDASaveReader R(Data);
	FDAGuildRoster Roster;
	FDATerritoryMap Map;

	// ---- Roster ----
	int32 GuildCount = 0;
	if (!R.ReadI64(Roster.NextGuildId) || Roster.NextGuildId < 1 || !R.ReadCount(GuildCount, 8 + 4 + 4 + 8 + 8 + 4) || GuildCount > MaxGuilds)
	{
		return Fail(OutError, TEXT("guild header is damaged"));
	}
	for (int32 i = 0; i < GuildCount; ++i)
	{
		FDAGuild Guild;
		int32 MemberCount = 0;
		if (!ReadGuildId(R, Guild.Id) || !R.ReadString(Guild.Name) || !R.ReadString(Guild.Tag) || !R.ReadI64(Guild.CreatedAt)
			|| !R.ReadI64(Guild.Treasury) || !R.ReadCount(MemberCount, 4 + 1 + 8))
		{
			return Fail(OutError, TEXT("guild record is damaged"));
		}
		if (!Guild.Id.IsValid() || Guild.Id.Value >= Roster.NextGuildId || Roster.Guilds.Contains(Guild.Id))
		{
			return Fail(OutError, TEXT("guild id is invalid, duplicated or not below NextGuildId"));
		}
		if (Guild.Name.IsEmpty() || Guild.Tag.IsEmpty() || Guild.Treasury < 0)
		{
			return Fail(OutError, TEXT("guild has an empty name or tag, or a negative treasury"));
		}
		int32 Leaders = 0;
		for (int32 m = 0; m < MemberCount; ++m)
		{
			FDAGuildMember Member;
			uint8 Rank = 0;
			if (!R.ReadString(Member.Player.Id) || !R.ReadU8(Rank) || !R.ReadI64(Member.JoinedAt))
			{
				return Fail(OutError, TEXT("guild member is damaged"));
			}
			if (!Member.Player.IsValid() || Rank > static_cast<uint8>(EDAGuildRank::Leader))
			{
				return Fail(OutError, TEXT("guild member has an empty key or an unknown rank"));
			}
			Member.Rank = static_cast<EDAGuildRank>(Rank);
			Leaders += Member.Rank == EDAGuildRank::Leader ? 1 : 0;
			if (Roster.MemberOf.Contains(Member.Player))
			{
				return Fail(OutError, TEXT("a player is in more than one guild"));
			}
			Roster.MemberOf.Add(Member.Player, Guild.Id);
			Guild.Members.Add(Member);
		}
		if (Guild.Members.IsEmpty() || Leaders != 1)
		{
			return Fail(OutError, TEXT("a guild has no members or does not have exactly one leader"));
		}
		for (const TPair<FDAGuildId, FDAGuild>& Other : Roster.Guilds)
		{
			if (Other.Value.Tag.Equals(Guild.Tag, ESearchCase::IgnoreCase) || Other.Value.Name.Equals(Guild.Name, ESearchCase::IgnoreCase))
			{
				return Fail(OutError, TEXT("two guilds share a name or tag"));
			}
		}
		Roster.Guilds.Add(Guild.Id, MoveTemp(Guild));
	}

	int32 InviteCount = 0;
	if (!R.ReadCount(InviteCount, 8 + 4 + 4 + 8))
	{
		return Fail(OutError, TEXT("invite list is damaged"));
	}
	for (int32 i = 0; i < InviteCount; ++i)
	{
		FDAGuildInvite Invite;
		if (!ReadGuildId(R, Invite.Guild) || !R.ReadString(Invite.Invitee.Id) || !R.ReadString(Invite.InvitedBy.Id) || !R.ReadI64(Invite.ExpiresAt))
		{
			return Fail(OutError, TEXT("invite is damaged"));
		}
		if (!Roster.Guilds.Contains(Invite.Guild) || !Invite.Invitee.IsValid())
		{
			return Fail(OutError, TEXT("invite points at no guild or no player"));
		}
		Roster.Invites.Add(Invite);
	}

	int32 CooldownCount = 0;
	if (!R.ReadCount(CooldownCount, 4 + 8))
	{
		return Fail(OutError, TEXT("cooldown list is damaged"));
	}
	for (int32 i = 0; i < CooldownCount; ++i)
	{
		FDAPlayerKey Key;
		int64 Until = 0;
		if (!R.ReadString(Key.Id) || !R.ReadI64(Until) || !Key.IsValid() || Roster.JoinCooldownUntil.Contains(Key))
		{
			return Fail(OutError, TEXT("join cooldown is damaged or duplicated"));
		}
		Roster.JoinCooldownUntil.Add(Key, Until);
	}

	// ---- Territories ----
	int32 TerritoryCount = 0;
	if (!R.ReadI64(Map.NextSiegeId) || Map.NextSiegeId < 1 || !R.ReadCount(TerritoryCount, 4 + 8 * 6 + 4 + 4))
	{
		return Fail(OutError, TEXT("territory header is damaged"));
	}
	for (int32 i = 0; i < TerritoryCount; ++i)
	{
		FDATerritoryState State;
		FName TerritoryId;
		if (!R.ReadName(TerritoryId) || !ReadGuildId(R, State.Owner) || !R.ReadI64(State.HeldSince) || !R.ReadI64(State.ProtectedUntil)
			|| !R.ReadI64(State.NextUpkeepAt) || !R.ReadI32(State.MissedUpkeep) || !R.ReadI32(State.WindowHourOfWeek)
			|| !R.ReadI64(State.WindowChangedAt) || !R.ReadI64(State.SiegeId))
		{
			return Fail(OutError, TEXT("territory record is damaged"));
		}
		if (TerritoryId.IsNone() || Map.Territories.Contains(TerritoryId) || State.WindowHourOfWeek < 0 || State.WindowHourOfWeek > 167
			|| State.MissedUpkeep < 0 || State.SiegeId < 0)
		{
			return Fail(OutError, TEXT("territory has a bad id, window, upkeep count or siege link"));
		}
		if (State.Owner.Value != 0 && !Roster.Guilds.Contains(State.Owner))
		{
			return Fail(OutError, TEXT("a territory is owned by a guild that does not exist"));
		}
		// Placeholder definition: RegisterTerritory fills in the real one from the placed volume and keeps this state.
		State.Definition.TerritoryId = TerritoryId;
		Map.Territories.Add(TerritoryId, State);
	}

	// ---- Open sieges ----
	int32 SiegeCount = 0;
	if (!R.ReadCount(SiegeCount, 8 + 4 + 8 + 8 + 4 + 8 * 4 + 1 + 4 + 4))
	{
		return Fail(OutError, TEXT("siege list is damaged"));
	}
	for (int32 i = 0; i < SiegeCount; ++i)
	{
		FDASiege S;
		uint8 Phase = 0;
		int32 ObjectiveCount = 0;
		if (!R.ReadI64(S.Id) || !R.ReadName(S.TerritoryId) || !ReadGuildId(R, S.Attacker) || !ReadGuildId(R, S.Defender)
			|| !R.ReadString(S.DeclaredBy.Id) || !R.ReadI64(S.DeclaredAt) || !R.ReadI64(S.StartsAt) || !R.ReadI64(S.EndsAt)
			|| !R.ReadU8(Phase) || !R.ReadI64(S.EscrowedCost) || !R.ReadCount(ObjectiveCount, 5))
		{
			return Fail(OutError, TEXT("siege record is damaged"));
		}
		S.Phase = static_cast<EDASiegePhase>(Phase);
		for (int32 o = 0; o < ObjectiveCount; ++o)
		{
			FDASiegeObjectiveState Objective;
			uint8 Holder = 0;
			if (!R.ReadFloat(Objective.Progress) || !R.ReadU8(Holder) || !FMath::IsFinite(Objective.Progress) || Holder > static_cast<uint8>(EDASiegeSide::Defender))
			{
				return Fail(OutError, TEXT("siege objective is damaged"));
			}
			Objective.Holder = static_cast<EDASiegeSide>(Holder);
			S.Objectives.Add(Objective);
		}
		if (!R.ReadFloat(S.AllHeldSeconds) || !FMath::IsFinite(S.AllHeldSeconds))
		{
			return Fail(OutError, TEXT("siege timer is damaged"));
		}
		if (S.Id < 1 || S.Id >= Map.NextSiegeId || Map.Sieges.Contains(S.Id) || Phase > static_cast<uint8>(EDASiegePhase::Cancelled) || !S.IsOpen()
			|| !Roster.Guilds.Contains(S.Attacker) || !Roster.Guilds.Contains(S.Defender) || S.Attacker == S.Defender
			|| S.EscrowedCost < 0 || S.EndsAt < S.StartsAt)
		{
			return Fail(OutError, TEXT("a siege has a bad id, phase, guild, cost or time range"));
		}
		FDATerritoryState* Territory = Map.Territories.Find(S.TerritoryId);
		if (!Territory || Territory->SiegeId != S.Id || Territory->Owner != S.Defender)
		{
			return Fail(OutError, TEXT("a siege does not match its territory's owner or siege link"));
		}
		Map.Sieges.Add(S.Id, MoveTemp(S));
	}
	// Every territory that points at a siege must have found it above.
	for (const TPair<FName, FDATerritoryState>& Pair : Map.Territories)
	{
		if (Pair.Value.SiegeId != 0 && !Map.Sieges.Contains(Pair.Value.SiegeId))
		{
			return Fail(OutError, TEXT("a territory points at a siege that was not saved"));
		}
	}

	// ---- Failed sieges ----
	int32 FailedCount = 0;
	if (!R.ReadCount(FailedCount, 8 + 4 + 8))
	{
		return Fail(OutError, TEXT("failed-siege list is damaged"));
	}
	for (int32 i = 0; i < FailedCount; ++i)
	{
		FDATerritoryMap::FFailedSiege Failed;
		if (!ReadGuildId(R, Failed.Attacker) || !R.ReadName(Failed.TerritoryId) || !R.ReadI64(Failed.EndedAt))
		{
			return Fail(OutError, TEXT("failed siege is damaged"));
		}
		Map.FailedSieges.Add(Failed);
	}

	if (R.HasFailed() || !R.IsAtEnd())
	{
		return Fail(OutError, TEXT("guild section has bytes left over or is cut short"));
	}

	// Keep the live lock hook the caller set; only data moves.
	Roster.IsSiegeLocked = OutRoster.IsSiegeLocked;
	OutRoster = MoveTemp(Roster);
	OutMap = MoveTemp(Map);
	return true;
}

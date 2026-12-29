// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Plight/DAPlightPersistence.h"
#include "Persistence/DASaveCodec.h"

namespace DAPlightPersistencePrivate
{
	void WriteDouble(FDASaveWriter& W, double Value)
	{
		uint64 Bits = 0;
		FMemory::Memcpy(&Bits, &Value, sizeof(Bits));
		W.WriteU64(Bits);
	}

	bool ReadDouble(FDASaveReader& R, double& Out)
	{
		uint64 Bits = 0;
		if (!R.ReadU64(Bits))
		{
			return false;
		}
		FMemory::Memcpy(&Out, &Bits, sizeof(Out));
		return FMath::IsFinite(Out);
	}

	void WriteVector(FDASaveWriter& W, const FVector& V)
	{
		WriteDouble(W, V.X);
		WriteDouble(W, V.Y);
		WriteDouble(W, V.Z);
	}

	bool ReadVector(FDASaveReader& R, FVector& Out)
	{
		return ReadDouble(R, Out.X) && ReadDouble(R, Out.Y) && ReadDouble(R, Out.Z);
	}

	void WritePerson(FDASaveWriter& W, const FDAPersonRef& P)
	{
		W.WriteU8(static_cast<uint8>(P.Kind));
		W.WriteI64(P.Id);
	}

	bool ReadPerson(FDASaveReader& R, FDAPersonRef& Out)
	{
		uint8 Kind = 0;
		int64 Id = 0;
		if (!R.ReadU8(Kind) || !R.ReadI64(Id) || Kind > static_cast<uint8>(EDAPersonKind::Player) || Id < 0)
		{
			return false;
		}
		Out = FDAPersonRef(static_cast<EDAPersonKind>(Kind), Id);
		return true;
	}

	bool Unit(float V)
	{
		return FMath::IsFinite(V) && V >= 0.f && V <= 1.f;
	}

	bool Standing(float V)
	{
		return FMath::IsFinite(V) && V >= -100.f && V <= 100.f;
	}

	bool Fail(FString& OutError, const TCHAR* Why)
	{
		OutError = FString::Printf(TEXT("Village plight section refused: %s"), Why);
		return false;
	}

	template <typename T>
	void SortedKeys(const TMap<FName, T>& Map, TArray<FName>& Out)
	{
		Map.GetKeys(Out);
		Out.Sort([](const FName& A, const FName& B) { return A.LexicalLess(B); });
	}

	void WritePlea(FDASaveWriter& W, const FDAPlightPlea& P)
	{
		W.WriteName(P.Region);
		W.WriteU8(static_cast<uint8>(P.Cause));
		W.WriteBool(P.bHunt);
		W.WriteName(P.ItemId);
		W.WriteI32(P.EnemyIds.Num());
		for (const FName Id : P.EnemyIds)
		{
			W.WriteName(Id);
		}
		W.WriteI32(P.Amount);
		W.WriteI32(P.TotalNeed);
		W.WriteI32(P.Part);
		W.WriteI32(P.Parts);
		W.WriteFloat(P.Severity);
		W.WriteFloat(P.DeadlineHours);
		W.WriteI64(P.CoinsPerUnit);
		W.WriteBool(P.bTrustedOnly);
	}

	bool ReadPlea(FDASaveReader& R, FDAPlightPlea& P)
	{
		uint8 Cause = 0;
		int32 Enemies = 0;
		if (!R.ReadName(P.Region) || !R.ReadU8(Cause) || !R.ReadBool(P.bHunt) || !R.ReadName(P.ItemId) || !R.ReadCount(Enemies, 1)
			|| Cause >= DAPlightCauseCount || Enemies > 64)
		{
			return false;
		}
		P.Cause = static_cast<EDAPlightCause>(Cause);
		P.EnemyIds.Reset();
		for (int32 Index = 0; Index < Enemies; ++Index)
		{
			FName Id;
			if (!R.ReadName(Id))
			{
				return false;
			}
			P.EnemyIds.Add(Id);
		}
		return R.ReadI32(P.Amount) && R.ReadI32(P.TotalNeed) && R.ReadI32(P.Part) && R.ReadI32(P.Parts) && R.ReadFloat(P.Severity)
			&& R.ReadFloat(P.DeadlineHours) && R.ReadI64(P.CoinsPerUnit) && R.ReadBool(P.bTrustedOnly)
			&& P.Amount > 0 && P.TotalNeed >= P.Amount && P.Parts >= 1 && P.Part >= 0 && P.Part < P.Parts && Unit(P.Severity)
			&& FMath::IsFinite(P.DeadlineHours) && P.DeadlineHours >= 0.f && P.CoinsPerUnit >= 0;
	}
}

void DAPlightPersistence::Write(const FDAPlightSaveState& State, TArray<uint8>& OutData)
{
	using namespace DAPlightPersistencePrivate;
	FDASaveWriter W;

	// Settlements, by region.
	TArray<const FDAVillagePlight*> Plights;
	for (const FDAVillagePlight& Plight : State.Plights)
	{
		Plights.Add(&Plight);
	}
	Plights.Sort([](const FDAVillagePlight& A, const FDAVillagePlight& B) { return A.Region.LexicalLess(B.Region); });
	W.WriteI32(Plights.Num());
	for (const FDAVillagePlight* P : Plights)
	{
		W.WriteName(P->Region);
		W.WriteName(P->Faction);
		WriteVector(W, P->Centre);
		for (int32 Index = 0; Index < DAPlightCauseCount; ++Index)
		{
			W.WriteFloat(P->Pressure[Index]);
		}
		W.WriteFloat(P->Wellbeing);
		W.WriteFloat(P->Scar);
		W.WriteFloat(P->SickShare);
		W.WriteFloat(P->ImmuneShare);
		W.WriteFloat(P->RaidHeat);
		W.WriteFloat(P->BeastHeat);
		W.WriteFloat(P->WorksCondition);
		W.WriteBool(P->bDistressed);
		WriteDouble(W, P->DistressSince);
		W.WriteFloat(P->LowestWellbeing);
		W.WriteI32(P->Episodes);
		W.WriteI32(P->Recoveries);
		W.WriteI64(P->Day);
		W.WriteBool(P->bSeeded);
	}

	// Standing.
	TArray<FName> Players;
	SortedKeys(State.Standing.Villages, Players);
	W.WriteI32(Players.Num());
	for (const FName Player : Players)
	{
		const TMap<FName, FDAPlightStandingLedger::FEntry>& ByRegion = State.Standing.Villages.FindChecked(Player);
		TArray<FName> Regions;
		SortedKeys(ByRegion, Regions);
		W.WriteName(Player);
		W.WriteI32(Regions.Num());
		for (const FName Region : Regions)
		{
			const FDAPlightStandingLedger::FEntry& Entry = ByRegion.FindChecked(Region);
			W.WriteName(Region);
			W.WriteFloat(Entry.Standing);
			W.WriteI32(Entry.Helps);
		}
	}
	SortedKeys(State.Standing.Factions, Players);
	W.WriteI32(Players.Num());
	for (const FName Player : Players)
	{
		const TMap<FName, float>& ByFaction = State.Standing.Factions.FindChecked(Player);
		TArray<FName> Factions;
		SortedKeys(ByFaction, Factions);
		W.WriteName(Player);
		W.WriteI32(Factions.Num());
		for (const FName Faction : Factions)
		{
			W.WriteName(Faction);
			W.WriteFloat(ByFaction.FindChecked(Faction));
		}
	}

	// Stories, in the order they are travelling.
	W.WriteI32(State.Stories.Num());
	for (const FDAPlightStory& Story : State.Stories)
	{
		W.WriteI64(Story.FactId);
		W.WriteName(Story.Player);
		WritePerson(W, Story.Person);
		W.WriteName(Story.OriginRegion);
		W.WriteName(Story.OriginFaction);
		WriteVector(W, Story.Origin);
		W.WriteU8(static_cast<uint8>(Story.Deed));
		W.WriteFloat(Story.Standing);
		W.WriteFloat(Story.Severity);
		WriteDouble(W, Story.StartSimTime);
		W.WriteI32(Story.Reached.Num());
		for (const FName Region : Story.Reached)
		{
			W.WriteName(Region);
		}
	}

	// Open pleas, by quest.
	TArray<const FDAPlightPleaRecord*> Pleas;
	for (const FDAPlightPleaRecord& Plea : State.Pleas)
	{
		Pleas.Add(&Plea);
	}
	Pleas.Sort([](const FDAPlightPleaRecord& A, const FDAPlightPleaRecord& B) { return A.QuestId < B.QuestId; });
	W.WriteI32(Pleas.Num());
	for (const FDAPlightPleaRecord* Plea : Pleas)
	{
		W.WriteI64(Plea->QuestId);
		WritePlea(W, Plea->Plea);
		W.WriteI64(Plea->Giver.Value);
		WriteDouble(W, Plea->PostedSimTime);
		WriteDouble(W, Plea->ExpiresSimTime);
		W.WriteI32(Plea->TakenBy.Num());
		for (const FName Player : Plea->TakenBy)
		{
			W.WriteName(Player);
		}
	}

	// Presence.
	TArray<const FDAPlightPresence*> Presence;
	for (const FDAPlightPresence& Entry : State.Presence)
	{
		Presence.Add(&Entry);
	}
	Presence.Sort([](const FDAPlightPresence& A, const FDAPlightPresence& B)
	{
		return A.Region != B.Region ? A.Region.LexicalLess(B.Region) : A.Player.LexicalLess(B.Player);
	});
	W.WriteI32(Presence.Num());
	for (const FDAPlightPresence* Entry : Presence)
	{
		W.WriteName(Entry->Region);
		W.WriteName(Entry->Player);
		WritePerson(W, Entry->Person);
		W.WriteFloat(Entry->Hours);
		W.WriteBool(Entry->bHelped);
		W.WriteFloat(Entry->WorstSeverity);
	}

	// Fair prices.
	TArray<const FDAPlightFairPrice*> Prices;
	for (const FDAPlightFairPrice& Price : State.FairPrices)
	{
		Prices.Add(&Price);
	}
	Prices.Sort([](const FDAPlightFairPrice& A, const FDAPlightFairPrice& B)
	{
		return A.Region != B.Region ? A.Region.LexicalLess(B.Region) : A.ItemId.LexicalLess(B.ItemId);
	});
	W.WriteI32(Prices.Num());
	for (const FDAPlightFairPrice* Price : Prices)
	{
		W.WriteName(Price->Region);
		W.WriteName(Price->ItemId);
		WriteDouble(W, Price->Price);
	}

	WriteDouble(W, State.LastDaySimTime);
	W.WriteI64(State.FoodCarriedOff);
	OutData = W.GetBuffer();
}

bool DAPlightPersistence::Read(uint32 SavedVersion, const TArray<uint8>& Data, FDAPlightSaveState& Out, FString& OutError)
{
	using namespace DAPlightPersistencePrivate;
	if (SavedVersion != SectionVersion)
	{
		return Fail(OutError, TEXT("unknown version"));
	}
	FDASaveReader R(Data);
	FDAPlightSaveState S;

	int32 Count = 0;
	if (!R.ReadCount(Count, 16) || Count > MaxSettlements)
	{
		return Fail(OutError, TEXT("settlement count"));
	}
	TSet<FName> SeenRegions;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FDAVillagePlight& P = S.Plights.AddDefaulted_GetRef();
		bool bOk = R.ReadName(P.Region) && R.ReadName(P.Faction) && ReadVector(R, P.Centre);
		for (int32 Cause = 0; bOk && Cause < DAPlightCauseCount; ++Cause)
		{
			bOk = R.ReadFloat(P.Pressure[Cause]) && Unit(P.Pressure[Cause]);
		}
		bOk = bOk && R.ReadFloat(P.Wellbeing) && R.ReadFloat(P.Scar) && R.ReadFloat(P.SickShare) && R.ReadFloat(P.ImmuneShare)
			&& R.ReadFloat(P.RaidHeat) && R.ReadFloat(P.BeastHeat) && R.ReadFloat(P.WorksCondition) && R.ReadBool(P.bDistressed)
			&& ReadDouble(R, P.DistressSince) && R.ReadFloat(P.LowestWellbeing) && R.ReadI32(P.Episodes) && R.ReadI32(P.Recoveries)
			&& R.ReadI64(P.Day) && R.ReadBool(P.bSeeded);
		if (!bOk || P.Region.IsNone() || SeenRegions.Contains(P.Region) || !Unit(P.Wellbeing) || !Unit(P.Scar) || !Unit(P.SickShare)
			|| !Unit(P.ImmuneShare) || P.SickShare + P.ImmuneShare > 1.001f || !Unit(P.RaidHeat) || !Unit(P.BeastHeat) || !Unit(P.WorksCondition)
			|| !Unit(P.LowestWellbeing) || P.Episodes < 0 || P.Recoveries < 0 || P.Recoveries > P.Episodes || P.Day < 0)
		{
			return Fail(OutError, TEXT("a settlement"));
		}
		SeenRegions.Add(P.Region);
	}

	if (!R.ReadCount(Count, 8) || Count > MaxPlayers)
	{
		return Fail(OutError, TEXT("village standing count"));
	}
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FName Player;
		int32 Entries = 0;
		if (!R.ReadName(Player) || Player.IsNone() || S.Standing.Villages.Contains(Player) || !R.ReadCount(Entries, 9) || Entries > MaxEntriesPerPlayer)
		{
			return Fail(OutError, TEXT("a player's village standing"));
		}
		TMap<FName, FDAPlightStandingLedger::FEntry>& ByRegion = S.Standing.Villages.Add(Player);
		for (int32 Entry = 0; Entry < Entries; ++Entry)
		{
			FName Region;
			FDAPlightStandingLedger::FEntry Value;
			if (!R.ReadName(Region) || !R.ReadFloat(Value.Standing) || !R.ReadI32(Value.Helps) || Region.IsNone() || ByRegion.Contains(Region)
				|| !Standing(Value.Standing) || Value.Helps < 0)
			{
				return Fail(OutError, TEXT("a village standing"));
			}
			ByRegion.Add(Region, Value);
		}
	}
	if (!R.ReadCount(Count, 8) || Count > MaxPlayers)
	{
		return Fail(OutError, TEXT("faction standing count"));
	}
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FName Player;
		int32 Entries = 0;
		if (!R.ReadName(Player) || Player.IsNone() || S.Standing.Factions.Contains(Player) || !R.ReadCount(Entries, 5) || Entries > MaxEntriesPerPlayer)
		{
			return Fail(OutError, TEXT("a player's faction standing"));
		}
		TMap<FName, float>& ByFaction = S.Standing.Factions.Add(Player);
		for (int32 Entry = 0; Entry < Entries; ++Entry)
		{
			FName Faction;
			float Value = 0.f;
			if (!R.ReadName(Faction) || !R.ReadFloat(Value) || Faction.IsNone() || ByFaction.Contains(Faction) || !Standing(Value))
			{
				return Fail(OutError, TEXT("a faction standing"));
			}
			ByFaction.Add(Faction, Value);
		}
	}

	if (!R.ReadCount(Count, 40) || Count > MaxStories)
	{
		return Fail(OutError, TEXT("story count"));
	}
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FDAPlightStory& Story = S.Stories.AddDefaulted_GetRef();
		uint8 Deed = 0;
		int32 Reached = 0;
		if (!R.ReadI64(Story.FactId) || !R.ReadName(Story.Player) || !ReadPerson(R, Story.Person) || !R.ReadName(Story.OriginRegion)
			|| !R.ReadName(Story.OriginFaction) || !ReadVector(R, Story.Origin) || !R.ReadU8(Deed) || !R.ReadFloat(Story.Standing)
			|| !R.ReadFloat(Story.Severity) || !ReadDouble(R, Story.StartSimTime) || !R.ReadCount(Reached, 1)
			|| Story.FactId < 0 || Story.Player.IsNone() || Deed > static_cast<uint8>(EDAPlightDeed::Profiteered) || !Standing(Story.Standing)
			|| !Unit(Story.Severity) || Reached > MaxListed)
		{
			return Fail(OutError, TEXT("a story"));
		}
		Story.Deed = static_cast<EDAPlightDeed>(Deed);
		for (int32 Region = 0; Region < Reached; ++Region)
		{
			FName Name;
			if (!R.ReadName(Name))
			{
				return Fail(OutError, TEXT("a story's villages"));
			}
			Story.Reached.Add(Name);
		}
	}

	if (!R.ReadCount(Count, 40) || Count > MaxPleas)
	{
		return Fail(OutError, TEXT("plea count"));
	}
	TSet<int64> SeenQuests;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FDAPlightPleaRecord& Plea = S.Pleas.AddDefaulted_GetRef();
		int32 Takers = 0;
		if (!R.ReadI64(Plea.QuestId) || !ReadPlea(R, Plea.Plea) || !R.ReadI64(Plea.Giver.Value) || !ReadDouble(R, Plea.PostedSimTime)
			|| !ReadDouble(R, Plea.ExpiresSimTime) || !R.ReadCount(Takers, 1) || Plea.QuestId < 1 || SeenQuests.Contains(Plea.QuestId)
			|| !Plea.Giver.IsValid() || Plea.ExpiresSimTime < Plea.PostedSimTime || Takers > MaxListed)
		{
			return Fail(OutError, TEXT("a plea"));
		}
		SeenQuests.Add(Plea.QuestId);
		for (int32 Taker = 0; Taker < Takers; ++Taker)
		{
			FName Player;
			if (!R.ReadName(Player) || Player.IsNone())
			{
				return Fail(OutError, TEXT("a plea's takers"));
			}
			Plea.TakenBy.Add(Player);
		}
	}

	if (!R.ReadCount(Count, 20) || Count > MaxPresence)
	{
		return Fail(OutError, TEXT("presence count"));
	}
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FDAPlightPresence& Entry = S.Presence.AddDefaulted_GetRef();
		if (!R.ReadName(Entry.Region) || !R.ReadName(Entry.Player) || !ReadPerson(R, Entry.Person) || !R.ReadFloat(Entry.Hours)
			|| !R.ReadBool(Entry.bHelped) || !R.ReadFloat(Entry.WorstSeverity) || Entry.Region.IsNone() || Entry.Player.IsNone()
			|| !FMath::IsFinite(Entry.Hours) || Entry.Hours < 0.f || !Unit(Entry.WorstSeverity))
		{
			return Fail(OutError, TEXT("a presence"));
		}
	}

	if (!R.ReadCount(Count, 16) || Count > MaxPrices)
	{
		return Fail(OutError, TEXT("price count"));
	}
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FDAPlightFairPrice& Price = S.FairPrices.AddDefaulted_GetRef();
		if (!R.ReadName(Price.Region) || !R.ReadName(Price.ItemId) || !ReadDouble(R, Price.Price) || Price.Region.IsNone()
			|| Price.ItemId.IsNone() || Price.Price < 0.0)
		{
			return Fail(OutError, TEXT("a fair price"));
		}
	}

	if (!ReadDouble(R, S.LastDaySimTime) || !R.ReadI64(S.FoodCarriedOff) || S.FoodCarriedOff < 0 || !R.IsAtEnd())
	{
		return Fail(OutError, TEXT("totals"));
	}
	Out = MoveTemp(S);
	return true;
}

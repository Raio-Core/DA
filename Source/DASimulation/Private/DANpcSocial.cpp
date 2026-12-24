// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DANpcSocial.h"
#include "DANpcSimulation.h"
#include "DASimRandom.h"

namespace DANpcSocialPrivate
{
	constexpr double SecondsPerHour = 3600.0;
	constexpr double MinGossipIntervalSeconds = 60.0;

	/** A first-hand memory of a fact as it truly happened. */
	FDANpcMemory FirstHand(const FDANpcFact& Fact, EDAMemorySource Source, float Salience, double Now)
	{
		FDANpcMemory Memory;
		Memory.Fact = Fact;
		Memory.Source = Source;
		Memory.Hops = 0;
		Memory.Confidence = 1.f;
		Memory.Salience = Salience;
		Memory.LearnedSimTime = Now;
		Memory.NextRetellSimTime = Now;
		Memory.bKnowsActor = Fact.Actor.IsValid();
		Memory.bKnowsTarget = Fact.Target.IsValid();
		return Memory;
	}

	bool Matches(const FDANpcMemory& Memory, const FDAPersonRef& Person, EDABeliefRole Role)
	{
		switch (Role)
		{
		case EDABeliefRole::AsActor:  return Memory.BelievesActor(Person);
		case EDABeliefRole::AsTarget: return Memory.BelievesTarget(Person);
		case EDABeliefRole::Either:   return Memory.BelievesActor(Person) || Memory.BelievesTarget(Person);
		}
		return false;
	}
}

int32 FDAPersonBeliefs::CountFacts(EDAFactKind Kind, float MinMeanConfidence, int32 MinBelievers) const
{
	int32 Count = 0;
	for (const FDABelievedFact& Fact : Facts)
	{
		Count += Fact.Kind == Kind && Fact.MeanConfidence >= MinMeanConfidence && Fact.Believers >= MinBelievers ? 1 : 0;
	}
	return Count;
}

void FDANpcSocialSystem::Remember(FDANpcSimulation& Sim, const FDANpcMemoryRules& Rules, FDANpcId Npc, const FDANpcMemory& Memory)
{
	TArray<FDANpcMemory>* Memories = Sim.GetMutableMemories(Npc);
	if (!Memories)
	{
		return; // unknown or dead: the dead learn nothing
	}
	switch (FDANpcMemoryBank::Remember(*Memories, Memory, Rules))
	{
	case EDARememberResult::Added:           ++Stats.Learned; break;
	case EDARememberResult::AddedByEviction: ++Stats.Learned; ++Stats.Evicted; break;
	case EDARememberResult::Reinforced:
	case EDARememberResult::Updated:         ++Stats.Reinforced; break;
	case EDARememberResult::Ignored:         ++Stats.Ignored; break;
	}
}

int64 FDANpcSocialSystem::ReportIncident(FDANpcSimulation& Sim, const FDANpcSocialRules& Rules, const FDANpcFact& InFact)
{
	using namespace DANpcSocialPrivate;
	if (InFact.Kind == EDAFactKind::None)
	{
		return 0;
	}

	FDANpcFact Fact = InFact;
	Fact.FactId = NextFactId++;
	Fact.Severity = FMath::Max(0.f, Fact.Severity);
	const double Now = Sim.GetSimTimeSeconds();
	const FDANpcId ActorNpc = Fact.Actor.AsNpc();
	const FDANpcId TargetNpc = Fact.Target.AsNpc();

	// Witnesses: nearest living neighbours in the same region, by home location until proxy actors give real positions.
	struct FWitness
	{
		double DistSquared;
		FDANpcId Id;
	};
	TArray<FWitness, TInlineAllocator<32>> Witnesses;
	const double Radius = FMath::Max(0.f, Rules.WitnessRadiusCm);
	const double RadiusSquared = Radius * Radius;
	for (const FDANpcRecord& Npc : Sim.GetNpcs())
	{
		if (!Npc.IsAlive() || Npc.HomeRegion != Fact.Region || Npc.Id == ActorNpc || Npc.Id == TargetNpc)
		{
			continue;
		}
		const double DistSquared = FVector::DistSquared(Npc.HomeLocation, Fact.Location);
		if (DistSquared <= RadiusSquared)
		{
			Witnesses.Add({ DistSquared, Npc.Id });
		}
	}
	Witnesses.Sort([](const FWitness& A, const FWitness& B)
	{
		return A.DistSquared != B.DistSquared ? A.DistSquared < B.DistSquared : A.Id < B.Id;
	});
	const int32 NumWitnesses = FMath::Min(Witnesses.Num(), FMath::Max(0, Rules.MaxWitnessesPerIncident));
	for (int32 Index = 0; Index < NumWitnesses; ++Index)
	{
		Remember(Sim, Rules.Memory, Witnesses[Index].Id, FirstHand(Fact, EDAMemorySource::Witnessed, Rules.Memory.WitnessSalience, Now));
	}

	// The people involved (if they are living NPCs) remember it most of all.
	for (const FDANpcId Involved : { ActorNpc, TargetNpc })
	{
		if (Involved.IsValid())
		{
			Remember(Sim, Rules.Memory, Involved, FirstHand(Fact, EDAMemorySource::Involved, Rules.Memory.InvolvedSalience, Now));
		}
	}
	return Fact.FactId;
}

void FDANpcSocialSystem::HandleEvents(FDANpcSimulation& Sim, const FDANpcSocialRules& Rules, const TArray<FDANpcEvent>& Events, int32 FirstIndex)
{
	using namespace DANpcSocialPrivate;
	for (int32 Index = FMath::Max(0, FirstIndex); Index < Events.Num(); ++Index)
	{
		const FDANpcEvent& Event = Events[Index];
		if (Event.Type != EDANpcEventType::Died)
		{
			continue;
		}
		const FDANpcRecord* Dead = Sim.FindNpc(Event.Npc);
		if (!Dead)
		{
			continue;
		}

		FDANpcFact Fact;
		Fact.Kind = Event.Instigator.IsValid() ? EDAFactKind::Killed : EDAFactKind::Died;
		Fact.Actor = Event.Instigator;
		Fact.Target = FDAPersonRef::FromNpc(Dead->Id);
		Fact.Region = Dead->HomeRegion;
		Fact.Location = Event.Location;
		Fact.SimTime = Event.SimTime;
		const FName DeadRegion = Dead->HomeRegion;
		const FDANpcId DeadId = Dead->Id;

		const int64 FactId = ReportIncident(Sim, Rules, Fact);
		Fact.FactId = FactId;

		// Relatives learn of the death, but not how or by whom unless they saw it (merged with any witness memory).
		FDANpcMemory Grief = FirstHand(Fact, EDAMemorySource::Family, Rules.Memory.FamilyDeathSalience, Sim.GetSimTimeSeconds());
		Grief.bKnowsActor = false;
		Grief.Fact.Actor = FDAPersonRef();
		Grief.bKnowsLocation = false;
		Grief.Fact.Location = FVector::ZeroVector;
		Grief.bKnowsSeverity = false;
		Grief.Fact.Severity = 0.f;
		Grief.Fact.Region = DeadRegion;

		Sim.GatherRelatives(DeadId, ScratchRelatives);
		for (const FDANpcId Relative : ScratchRelatives)
		{
			Remember(Sim, Rules.Memory, Relative, Grief);
		}
	}
}

void FDANpcSocialSystem::Advance(FDANpcSimulation& Sim, const FDANpcSocialRules& Rules, double StepSimSeconds)
{
	if (!FMath::IsFinite(StepSimSeconds) || StepSimSeconds <= 0.0)
	{
		return;
	}
	const double Interval = FMath::Max(DANpcSocialPrivate::MinGossipIntervalSeconds, static_cast<double>(Rules.Rumour.GossipIntervalSimMinutes) * 60.0);
	PendingGossipSeconds += StepSimSeconds;
	if (PendingGossipSeconds < Interval)
	{
		return;
	}
	// At most one gossip tick per step. If a long step covered several intervals, fade by all of them but talk once.
	const double Elapsed = PendingGossipSeconds - FMath::Fmod(PendingGossipSeconds, Interval);
	PendingGossipSeconds -= Elapsed;
	RunGossipTick(Sim, Rules, Elapsed);
}

void FDANpcSocialSystem::RunGossipTick(FDANpcSimulation& Sim, const FDANpcSocialRules& Rules, double FadeSimSeconds)
{
	Stats = FDASocialTickStats();
	++GossipTicks;
	const double Now = Sim.GetSimTimeSeconds();
	const TArray<FDANpcRecord>& Npcs = Sim.GetNpcs();

	// Index the living by region, in ID order (records are stored in ID order and never removed).
	ScratchAlive.Reset();
	for (TPair<FName, TArray<int32>>& Region : ScratchRegions)
	{
		Region.Value.Reset();
	}
	for (int32 Index = 0; Index < Npcs.Num(); ++Index)
	{
		if (Npcs[Index].IsAlive())
		{
			ScratchAlive.Add(Index);
			ScratchRegions.FindOrAdd(Npcs[Index].HomeRegion).Add(Index);
		}
	}

	// Fade: bounded by Alive x Capacity.
	for (const int32 Index : ScratchAlive)
	{
		if (TArray<FDANpcMemory>* Memories = Sim.GetMutableMemories(Npcs[Index].Id))
		{
			Stats.Forgotten += FDANpcMemoryBank::Fade(*Memories, Rules.Memory, FadeSimSeconds);
		}
	}

	// Talk: at most MaxConversationsPerTick, speakers take turns in ID order starting after last tick's last speaker.
	const int32 NumAlive = ScratchAlive.Num();
	const int32 PerNpc = FMath::Max(0, Rules.Rumour.ConversationsPerNpc);
	const int32 Budget = static_cast<int32>(FMath::Min<int64>(FMath::Max(0, Rules.Rumour.MaxConversationsPerTick), static_cast<int64>(NumAlive) * PerNpc));
	if (Budget <= 0 || NumAlive < 2)
	{
		return;
	}

	int32 Start = 0;
	while (Start < NumAlive && Npcs[ScratchAlive[Start]].Id.Value <= LastSpeakerId)
	{
		++Start;
	}
	if (Start >= NumAlive)
	{
		Start = 0;
	}

	for (int32 Offset = 0; Offset < NumAlive && Stats.Conversations < Budget; ++Offset)
	{
		const int32 SpeakerIndex = ScratchAlive[(Start + Offset) % NumAlive];
		const FDANpcId SpeakerId = Npcs[SpeakerIndex].Id;
		LastSpeakerId = SpeakerId.Value;
		for (int32 Conversation = 0; Conversation < PerNpc && Stats.Conversations < Budget; ++Conversation)
		{
			FDASimRandom Random(FDASimRandom::Seed(static_cast<uint64>(Rules.Seed), static_cast<uint64>(GossipTicks),
				static_cast<uint64>(SpeakerId.Value), static_cast<uint64>(Conversation)));
			const FDANpcId Listener = PickListener(Sim, Rules, SpeakerIndex, Random);
			if (!Listener.IsValid())
			{
				break; // nobody to talk to in this region; their turn still counts
			}
			++Stats.Conversations;
			Converse(Sim, Rules, SpeakerId, Listener, Now, Random);
		}
	}
}

FDANpcId FDANpcSocialSystem::PickListener(const FDANpcSimulation& Sim, const FDANpcSocialRules& Rules, int32 SpeakerIndex, FDASimRandom& Random)
{
	const TArray<FDANpcRecord>& Npcs = Sim.GetNpcs();
	const FDANpcRecord& Speaker = Npcs[SpeakerIndex];

	if (Random.Chance(Rules.Rumour.FamilyConversationChance))
	{
		Sim.GatherRelatives(Speaker.Id, ScratchRelatives);
		ScratchCandidates.Reset();
		for (const FDANpcId Relative : ScratchRelatives)
		{
			const FDANpcRecord* Record = Sim.FindNpc(Relative);
			if (Record && Record->IsAlive() && Record->HomeRegion == Speaker.HomeRegion)
			{
				ScratchCandidates.Add(Relative);
			}
		}
		if (ScratchCandidates.Num() > 0)
		{
			return ScratchCandidates[Random.Index(ScratchCandidates.Num())];
		}
	}

	const TArray<int32>* Region = ScratchRegions.Find(Speaker.HomeRegion);
	if (!Region || Region->Num() < 2)
	{
		return FDANpcId();
	}
	// Uniform over the others: pick among Num-1, and if that lands on the speaker take the last entry instead.
	int32 Pick = Random.Index(Region->Num() - 1);
	if ((*Region)[Pick] == SpeakerIndex)
	{
		Pick = Region->Num() - 1;
	}
	return Npcs[(*Region)[Pick]].Id;
}

bool FDANpcSocialSystem::IsRelativeOf(const FDANpcSimulation& Sim, FDANpcId Npc, const FDAPersonRef& Person) const
{
	return Person.IsNpc() && Sim.GetKinship(Npc, Person.AsNpc()) != EDAKinship::None;
}

void FDANpcSocialSystem::Converse(FDANpcSimulation& Sim, const FDANpcSocialRules& Rules, FDANpcId Speaker, FDANpcId Listener, double Now, FDASimRandom& Random)
{
	TArray<FDANpcMemory>* SpeakerMemories = Sim.GetMutableMemories(Speaker);
	if (!SpeakerMemories || !Sim.GetMutableMemories(Listener))
	{
		return; // the dead neither tell nor hear
	}

	// The speaker's most salient stories that may be retold (ties: lower FactId), at most StoriesPerConversation.
	const int32 MaxStories = FMath::Max(0, Rules.Rumour.StoriesPerConversation);
	ScratchStories.Reset();
	for (int32 Index = 0; Index < SpeakerMemories->Num(); ++Index)
	{
		if (FDANpcMemoryBank::CanRetell((*SpeakerMemories)[Index], Now, Rules.Rumour))
		{
			ScratchStories.Add(Index);
		}
	}
	ScratchStories.Sort([SpeakerMemories](const int32 A, const int32 B)
	{
		const FDANpcMemory& MA = (*SpeakerMemories)[A];
		const FDANpcMemory& MB = (*SpeakerMemories)[B];
		return MA.Salience != MB.Salience ? MA.Salience > MB.Salience : MA.Fact.FactId < MB.Fact.FactId;
	});
	if (ScratchStories.Num() > MaxStories)
	{
		ScratchStories.SetNum(MaxStories);
	}

	const double Cooldown = FMath::Max(0.f, Rules.Rumour.RetellCooldownSimHours) * DANpcSocialPrivate::SecondsPerHour;
	for (const int32 StoryIndex : ScratchStories)
	{
		FDANpcMemory& Story = (*SpeakerMemories)[StoryIndex];
		FDANpcMemory Copy = FDANpcMemoryBank::Retell(Story, Speaker, Now, Rules, Random);
		if ((Copy.bKnowsTarget && IsRelativeOf(Sim, Listener, Copy.Fact.Target)) || (Copy.bKnowsActor && IsRelativeOf(Sim, Listener, Copy.Fact.Actor)))
		{
			Copy.Salience = FMath::Min(1.f, Copy.Salience + Rules.Memory.KinRelevanceBonus);
		}
		Story.NextRetellSimTime = Now + Cooldown;
		++Stats.StoriesTold;
		Remember(Sim, Rules.Memory, Listener, Copy);
	}
}

void FDANpcSocialSystem::QueryBeliefs(const FDANpcSimulation& Sim, FName Region, const FDAPersonRef& Person, EDABeliefRole Role,
	float MinConfidence, FDAPersonBeliefs& OutBeliefs)
{
	OutBeliefs = FDAPersonBeliefs();
	OutBeliefs.Person = Person;
	OutBeliefs.Region = Region;

	struct FSums
	{
		double Confidence = 0.0;
		double Severity = 0.0;
		int32 SeverityCount = 0;
	};
	TMap<TPair<int64, uint8>, int32> IndexByKey;
	TArray<FSums> Sums;

	for (const FDANpcRecord& Npc : Sim.GetNpcs())
	{
		if (!Npc.IsAlive() || Npc.HomeRegion != Region)
		{
			continue;
		}
		++OutBeliefs.LivingNpcs;
		if (!Person.IsValid())
		{
			continue;
		}
		bool bBelieves = false;
		for (const FDANpcMemory& Memory : Npc.Memories)
		{
			if (Memory.Confidence < MinConfidence || !DANpcSocialPrivate::Matches(Memory, Person, Role))
			{
				continue;
			}
			bBelieves = true;
			const TPair<int64, uint8> Key(Memory.Fact.FactId, static_cast<uint8>(Memory.Fact.Kind));
			int32* Found = IndexByKey.Find(Key);
			if (!Found)
			{
				FDABelievedFact& NewFact = OutBeliefs.Facts.AddDefaulted_GetRef();
				NewFact.FactId = Memory.Fact.FactId;
				NewFact.Kind = Memory.Fact.Kind;
				Sums.AddDefaulted();
				Found = &IndexByKey.Add(Key, OutBeliefs.Facts.Num() - 1);
			}
			FDABelievedFact& Fact = OutBeliefs.Facts[*Found];
			FSums& Sum = Sums[*Found];
			++Fact.Believers;
			Fact.FirstHandBelievers += Memory.IsFirstHand() ? 1 : 0;
			Fact.MaxConfidence = FMath::Max(Fact.MaxConfidence, Memory.Confidence);
			Sum.Confidence += Memory.Confidence;
			if (Memory.bKnowsSeverity)
			{
				Sum.Severity += Memory.Fact.Severity;
				++Sum.SeverityCount;
			}
		}
		OutBeliefs.Believers += bBelieves ? 1 : 0;
	}

	for (int32 Index = 0; Index < OutBeliefs.Facts.Num(); ++Index)
	{
		FDABelievedFact& Fact = OutBeliefs.Facts[Index];
		Fact.MeanConfidence = static_cast<float>(Sums[Index].Confidence / FMath::Max(1, Fact.Believers));
		Fact.MeanSeverity = Sums[Index].SeverityCount > 0 ? static_cast<float>(Sums[Index].Severity / Sums[Index].SeverityCount) : 0.f;
	}
	OutBeliefs.Facts.Sort([](const FDABelievedFact& A, const FDABelievedFact& B)
	{
		if (A.Believers != B.Believers) { return A.Believers > B.Believers; }
		if (A.FactId != B.FactId) { return A.FactId < B.FactId; }
		return A.Kind < B.Kind;
	});
}

int32 FDANpcSocialSystem::CountBelieversOfFact(const FDANpcSimulation& Sim, FName Region, const FDAPersonRef& Actor, int64 FactId, EDAFactKind Kind,
	float MinConfidence)
{
	if (FactId <= 0 || !Actor.IsValid() || Region.IsNone())
	{
		return 0;
	}
	FDAPersonBeliefs Beliefs;
	QueryBeliefs(Sim, Region, Actor, EDABeliefRole::AsActor, MinConfidence, Beliefs);
	int32 Believers = 0;
	for (const FDABelievedFact& Fact : Beliefs.Facts)
	{
		if (Fact.FactId == FactId && Fact.Kind == Kind)
		{
			Believers += Fact.Believers;
		}
	}
	return Believers;
}

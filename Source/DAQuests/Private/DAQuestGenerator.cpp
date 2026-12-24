// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAQuestGenerator.h"
#include "DAQuestPurse.h"
#include "DANpcArchetype.h"
#include "DANpcSimulation.h"
#include "Items/DAInventory.h"
#include "Items/DARecipeDefinition.h"
#include "DASimRandom.h"

namespace
{
	bool IsGrievanceKind(EDAFactKind Kind)
	{
		return Kind == EDAFactKind::Killed || Kind == EDAFactKind::Assaulted || Kind == EDAFactKind::Robbed;
	}

	/** The pressing hunger quest for this NPC, or false. */
	bool TryHunger(const FDAQuestGenInput& Input, const FDANpcRecord& Npc, const UDANpcArchetype& Archetype, FDAQuest& Out)
	{
		const float Hunger = Npc.Needs.Hunger;
		const float Threshold = FMath::Min(Input.Rules.HungerQuestBelow, Archetype.Hunger.ActBelow);
		if (Hunger >= Threshold)
		{
			return false;
		}
		// An NPC holding anything they eat feeds themselves; no quest.
		const FDANpcConsumable* Wanted = nullptr;
		for (const FDANpcConsumable& Consumable : Archetype.Consumables)
		{
			if (Consumable.Need != EDANeed::Hunger || Consumable.GetItemId().IsNone())
			{
				continue;
			}
			if (Npc.Inventory.CountItem(Consumable.GetItemId()) > 0)
			{
				return false;
			}
			if (!Wanted)
			{
				Wanted = &Consumable;
			}
		}
		if (!Wanted)
		{
			return false;
		}

		const float Restore = FMath::Max(0.05f, Wanted->Restore);
		const int32 Needed = FMath::CeilToInt((1.f - Hunger) / Restore);
		Out.Kind = EDAQuestKind::Deliver;
		Out.Reason = EDAQuestReason::Hunger;
		Out.ItemId = Wanted->GetItemId();
		Out.ItemCount = FMath::Clamp(Needed, 1, FMath::Max(1, Input.Rules.MaxDeliverCount));
		Out.RewardCoins = FDAQuestLogic::DeliverReward(Input.Rules, Out.ItemCount, Hunger);
		// Emptier is more pressing: 0 at the threshold, 1 at empty. Hunger outranks the other reasons at equal pressure.
		Out.Priority = 1.f + (Threshold - Hunger) / FMath::Max(0.01f, Threshold);
		return true;
	}

	/** What this NPC pays per unit of ItemId: its own trade price if it trades the item, otherwise the default. */
	int64 UnitPrice(const FDAQuestRules& Rules, const UDANpcArchetype& Archetype, FName ItemId)
	{
		for (const FDANpcTradeGood& Good : Archetype.TradePolicy.Goods)
		{
			if (Good.GetItemId() == ItemId)
			{
				return FMath::Max<int64>(1, Good.BasePrice);
			}
		}
		return FMath::Max(1, Rules.WorkDefaultUnitPrice);
	}

	/** A supply order from a working NPC who cannot work, or false. */
	bool TryWork(const FDAQuestGenInput& Input, const FDANpcRecord& Npc, const UDANpcArchetype& Archetype, FDAQuest& Out)
	{
		if (!Input.Rules.bWorkOrders || !Input.Catalog || Archetype.WorkRecipes.IsEmpty())
		{
			return false;
		}
		const UDARecipeDefinition* Stuck = nullptr;
		for (const FPrimaryAssetId& RecipeId : Archetype.WorkRecipes)
		{
			const UDARecipeDefinition* Recipe = Input.Catalog->FindRecipeDefinition(RecipeId.PrimaryAssetName);
			if (!Recipe || !Recipe->IsWellFormed())
			{
				continue;
			}
			if (Npc.Inventory.HasItems(Recipe->Inputs))
			{
				return false; // They can work: nothing to ask for.
			}
			if (!Stuck)
			{
				Stuck = Recipe; // Their favourite recipe is the one they ask help with.
			}
		}
		if (!Stuck)
		{
			return false;
		}
		const int32 Batches = FMath::Max(1, Input.Rules.WorkOrderBatches);
		for (const FDAItemAmount& Needed : Stuck->Inputs)
		{
			const int32 Have = Npc.Inventory.CountItem(Needed.GetItemId());
			const int32 Short = Needed.Count * Batches - Have;
			if (Short <= 0)
			{
				continue;
			}
			Out.Kind = EDAQuestKind::Deliver;
			Out.Reason = EDAQuestReason::Work;
			Out.ItemId = Needed.GetItemId();
			Out.ItemCount = FMath::Clamp(Short, 1, FMath::Max(1, Input.Rules.MaxWorkOrderCount));
			Out.RewardCoins = FDAQuestLogic::WorkReward(Input.Rules, Out.ItemCount, UnitPrice(Input.Rules, Archetype, Out.ItemId));
			Out.Priority = Input.Rules.WorkPriority;
			return Out.RewardCoins > 0;
		}
		return false;
	}

	bool TrySafety(const FDAQuestGenInput& Input, const FDANpcRecord& Npc, FDAQuest& Out)
	{
		const float Safety = Npc.Needs.Safety;
		if (Safety >= Input.Rules.SafetyQuestBelow)
		{
			return false;
		}
		Out.Kind = EDAQuestKind::Hunt;
		Out.Reason = EDAQuestReason::Safety;
		Out.KillsRequired = FDAQuestLogic::HuntKills(Input.Rules, 1.f);
		Out.RewardCoins = FDAQuestLogic::HuntReward(Input.Rules, Out.KillsRequired);
		Out.Priority = (Input.Rules.SafetyQuestBelow - Safety) / FMath::Max(0.01f, Input.Rules.SafetyQuestBelow);
		return true;
	}

	/**
	 * A walk to kin in another region, or false. Refuge (they leave home for good) when they are badly frightened, otherwise
	 * a visit on a seeded roll from the NPC and the sim day. The nearest living relative in range is the destination; for a
	 * visit by someone with no such kin, the nearest person of their own faction (bVisitsWithoutKin).
	 */
	bool TryEscort(const FDAQuestGenInput& Input, const FDANpcRecord& Npc, FDAQuest& Out)
	{
		const FDAQuestRules& Rules = Input.Rules;
		if (!Rules.bEscorts)
		{
			return false;
		}
		const FDANpcRecord* Nearest = nullptr;
		double NearestDistance = 0.0;
		const auto Consider = [&](const FDANpcRecord* Other)
		{
			if (!Other || !Other->IsAlive() || Other->HomeRegion.IsNone() || Other->HomeRegion == Npc.HomeRegion)
			{
				return;
			}
			const double Distance = FVector::Dist2D(Npc.HomeLocation, Other->HomeLocation);
			if (Distance < Rules.MinEscortDistanceCm || Distance > Rules.MaxEscortDistanceCm)
			{
				return;
			}
			// Both lists below are in ID order, so on a tie the lower ID is kept.
			if (!Nearest || Distance < NearestDistance)
			{
				Nearest = Other;
				NearestDistance = Distance;
			}
		};
		TArray<FDANpcId> Relatives;
		Input.Sim.GatherRelatives(Npc.Id, Relatives);
		for (const FDANpcId RelativeId : Relatives)
		{
			Consider(Input.Sim.FindNpc(RelativeId));
		}
		const bool bHasKin = Nearest != nullptr;
		if (!bHasKin && (!Rules.bVisitsWithoutKin || Npc.FactionId.IsNone()))
		{
			return false;
		}

		const bool bRefuge = bHasKin && Npc.Needs.Safety < Rules.RefugeSafetyBelow;
		if (!bRefuge)
		{
			// Not every day: a seeded roll on (NPC, sim day), so the same world on the same day gives the same answer.
			const uint64 Day = static_cast<uint64>(FMath::Max(0.0, Input.Sim.GetSimTimeSeconds()) / 86400.0);
			FDASimRandom Roll(FDASimRandom::Seed(static_cast<uint64>(Npc.Id.Value), Day, 0xE5C0A7ull));
			if (Roll.Unit() >= Rules.KinVisitChancePerDay)
			{
				return false;
			}
		}
		if (!bHasKin)
		{
			// After the roll: this looks at everyone, and few NPCs get here on any one day.
			for (const FDANpcRecord& Other : Input.Sim.GetNpcs())
			{
				if (Other.FactionId == Npc.FactionId)
				{
					Consider(&Other);
				}
			}
			if (!Nearest)
			{
				return false;
			}
		}
		Out.Kind = EDAQuestKind::Escort;
		Out.Reason = bRefuge ? EDAQuestReason::Refuge : EDAQuestReason::Kin;
		Out.DestinationNpc = Nearest->Id;
		Out.DestinationRegion = Nearest->HomeRegion;
		Out.DestinationLocation = Nearest->HomeLocation;
		Out.RewardCoins = FDAQuestLogic::EscortReward(Rules, static_cast<float>(NearestDistance), bRefuge, Out.DestinationRegion);
		// Fleeing outranks asking for the hostiles to be culled at the same fear; a visit is a mild wish.
		Out.Priority = bRefuge
			? 1.f + (Rules.RefugeSafetyBelow - Npc.Needs.Safety) / FMath::Max(0.01f, Rules.RefugeSafetyBelow)
			: Rules.KinVisitPriority;
		return Out.RewardCoins > 0;
	}

	/** The most pressing grievance this NPC holds, or false. */
	bool TryGrievance(const FDAQuestGenInput& Input, const FDANpcRecord& Npc, FDAQuest& Out)
	{
		const FDANpcMemory* Best = nullptr;
		float BestScore = 0.f;
		for (const FDANpcMemory& Memory : Npc.Memories)
		{
			if (!IsGrievanceKind(Memory.Fact.Kind) || Memory.Confidence < Input.Rules.GrievanceMinConfidence
				|| Memory.Salience < Input.Rules.GrievanceMinSalience)
			{
				continue;
			}
			// Where it happened: the region they remember, or home if they forgot.
			const FName Place = Memory.bKnowsRegion ? Memory.Fact.Region : Npc.HomeRegion;
			if (Place != Npc.HomeRegion)
			{
				continue; // News from elsewhere does not make a local ask for help.
			}
			// A known player culprit is for the bounty board, not for a quest.
			if (Memory.bKnowsActor && Memory.Fact.Actor.IsPlayer())
			{
				continue;
			}
			const float Score = Memory.Salience * Memory.Confidence;
			if (!Best || Score > BestScore || (Score == BestScore && Memory.Fact.FactId < Best->Fact.FactId))
			{
				Best = &Memory;
				BestScore = Score;
			}
		}
		if (!Best)
		{
			return false;
		}
		const float Severity = Best->bKnowsSeverity ? Best->Fact.Severity : 1.f;
		Out.Kind = EDAQuestKind::Hunt;
		Out.Reason = EDAQuestReason::Grievance;
		Out.SourceFactId = Best->Fact.FactId;
		Out.KillsRequired = FDAQuestLogic::HuntKills(Input.Rules, Severity);
		Out.RewardCoins = FDAQuestLogic::HuntReward(Input.Rules, Out.KillsRequired);
		Out.Priority = BestScore * (1.f + FMath::Min(Severity, 3.f) / 3.f);
		return true;
	}
}

void FDAQuestGenerator::Generate(const FDAQuestGenInput& Input, TArray<FDAQuest>& OutOffers)
{
	if (Input.Room <= 0 || Input.Region.IsNone())
	{
		return;
	}
	const double Now = Input.Sim.GetSimTimeSeconds();
	const double Lifetime = static_cast<double>(Input.Rules.OfferLifetimeSimHours) * 3600.0;
	const TArray<FName>& Hostiles = Input.Rules.GetHostiles(Input.Region);

	TArray<FDAQuest> Candidates;
	for (const FDANpcRecord& Npc : Input.Sim.GetNpcs())
	{
		if (!Npc.IsAlive() || Npc.HomeRegion != Input.Region || Input.BusyGivers.Contains(Npc.Id))
		{
			continue;
		}
		const UDANpcArchetype* Archetype = Input.Archetypes.FindArchetype(Npc.ArchetypeId);
		if (!Archetype)
		{
			continue;
		}

		// Their most pressing need wins. Priorities are comparable across reasons by design.
		FDAQuest Best;
		bool bHave = false;
		for (int32 Reason = 0; Reason < 5; ++Reason)
		{
			FDAQuest Candidate;
			bool bOk = false;
			switch (Reason)
			{
			case 0: bOk = TryHunger(Input, Npc, *Archetype, Candidate); break;
			case 1: bOk = TryGrievance(Input, Npc, Candidate); break;
			case 2: bOk = TrySafety(Input, Npc, Candidate); break;
			case 3: bOk = TryWork(Input, Npc, *Archetype, Candidate); break;
			default: bOk = TryEscort(Input, Npc, Candidate); break;
			}
			// The asking NPC pays: if they cannot afford this reward, they do not ask for it.
			if (bOk && (!Input.Purse || Input.Purse->GetCoins(Npc.Id) < Candidate.RewardCoins))
			{
				bOk = false;
			}
			if (bOk && (!bHave || Candidate.Priority > Best.Priority))
			{
				Best = Candidate;
				bHave = true;
			}
		}
		if (!bHave)
		{
			continue;
		}
		if (Best.Kind == EDAQuestKind::Hunt)
		{
			if (Hostiles.IsEmpty())
			{
				continue;
			}
			Best.TargetEnemyIds = Hostiles;
		}
		Best.Status = EDAQuestStatus::Offered;
		Best.Giver = Npc.Id;
		Best.Region = Input.Region;
		Best.CreatedSimTime = Now;
		Best.ExpiresSimTime = Now + Lifetime;
		Candidates.Add(MoveTemp(Best));
	}

	Candidates.Sort([](const FDAQuest& A, const FDAQuest& B)
	{
		return A.Priority != B.Priority ? A.Priority > B.Priority : A.Giver < B.Giver;
	});
	const int32 Take = FMath::Min(Candidates.Num(), Input.Room);
	for (int32 Index = 0; Index < Take; ++Index)
	{
		OutOffers.Add(Candidates[Index]);
	}
}

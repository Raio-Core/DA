// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DANpcSimulation.h"
#include "DANpcPersistence.h"
#include "DANpcArchetype.h"
#include "DANpcNaming.h"
#include "DANpcRoutine.h"
#include "DASimulation.h"
#include "UObject/Class.h"
#include "Items/DARecipeDefinition.h"

namespace DANpcSimulationPrivate
{
	constexpr double SecondsPerHour = 3600.0;

	/** The needs in a fixed order, so every NPC is handled the same way every step. */
	constexpr EDANeed AllNeeds[FDANeedValues::NumNeeds] = { EDANeed::Hunger, EDANeed::Rest, EDANeed::Safety };

	void Emit(TArray<FDANpcEvent>* OutEvents, FDANpcId Npc, EDANpcEventType Type, double SimTime, FName Subject = NAME_None)
	{
		if (OutEvents)
		{
			OutEvents->Emplace(Npc, Type, SimTime, Subject);
		}
	}
}

FDANpcId FDANpcSimulation::AddNpc(const FDANpcSimContext& Context, const FDANpcSpawnParams& Params)
{
	const UDANpcArchetype* Archetype = Params.ArchetypeId.IsNone() ? nullptr : Context.Archetypes.FindArchetype(Params.ArchetypeId);
	if (!Archetype)
	{
		UE_LOG(LogDASimulation, Warning, TEXT("AddNpc: unknown archetype '%s'."), *Params.ArchetypeId.ToString());
		return FDANpcId();
	}

	FDANpcRecord Npc;
	Npc.Id = FDANpcId(NextId++);
	Npc.ArchetypeId = Params.ArchetypeId;
	FDANpcNaming::AssignIdentity(Npc, Params, *Archetype, Context, [this](FDANpcId Other) { return FindNpc(Other); });
	Npc.HomeRegion = Params.HomeRegion;
	Npc.HomeLocation = Params.HomeLocation;

	for (const EDANeed Need : DANpcSimulationPrivate::AllNeeds)
	{
		Npc.Needs.Set(Need, Archetype->GetNeedRule(Need).StartValue);
	}

	Npc.Inventory.Initialize(Archetype->InventorySlots, Archetype->MaxWeight);
	Npc.Coins = Archetype->TradePolicy.bTrades ? FMath::Max<int64>(0, Archetype->TradePolicy.StartingCoins) : 0;
	for (const TArray<FDAItemAmount>* List : { &Archetype->StartingItems, &Params.ExtraItems })
	{
		for (const FDAItemAmount& Amount : *List)
		{
			const EDAInventoryResult Result = Npc.Inventory.AddItem(Context.Catalog, Amount.GetItemId(), Amount.Count);
			if (Result != EDAInventoryResult::Success)
			{
				UE_LOG(LogDASimulation, Warning, TEXT("AddNpc: could not give %d x %s to NPC %lld (%s)."),
					Amount.Count, *Amount.GetItemId().ToString(), Npc.Id.Value, *UEnum::GetValueAsString(Result));
			}
		}
	}

	const FDANpcId Id = Npc.Id;
	IndexById.Add(Id, Npcs.Add(MoveTemp(Npc)));
	ApplySpawnFamily(Id, Params.Family);
	return Id;
}

int32 FDANpcSimulation::TopUpStartingItems(const FDAItemCatalog& Catalog, const FDANpcArchetypeSource& Archetypes, TArray<FDANpcRecord>& Npcs)
{
	int32 ToppedUp = 0;
	for (FDANpcRecord& Npc : Npcs)
	{
		const UDANpcArchetype* Archetype = Npc.IsAlive() ? Archetypes.FindArchetype(Npc.ArchetypeId) : nullptr;
		if (!Archetype)
		{
			continue;
		}
		bool bGave = false;
		for (const FDAItemAmount& Amount : Archetype->StartingItems)
		{
			const FName ItemId = Amount.GetItemId();
			const int32 Missing = Amount.Count - Npc.Inventory.CountItem(ItemId);
			// One item at a time and all-or-nothing each, so a full bag just gets fewer.
			if (Missing > 0 && Npc.Inventory.AddItem(Catalog, ItemId, Missing) == EDAInventoryResult::Success)
			{
				bGave = true;
			}
		}
		ToppedUp += bGave ? 1 : 0;
	}
	return ToppedUp;
}

void FDANpcSimulation::ApplySpawnFamily(FDANpcId Id, const FDANpcFamily& Requested)
{
	auto Warn = [Id](const TCHAR* What, FDANpcId Other)
	{
		UE_LOG(LogDASimulation, Warning, TEXT("AddNpc: NPC %lld: %s link to %lld refused (unknown NPC or family rule)."), Id.Value, What, Other.Value);
	};
	for (const FDANpcId Parent : Requested.Parents)
	{
		if (!LinkParentChild(Parent, Id)) { Warn(TEXT("parent"), Parent); }
	}
	if (Requested.Spouse.IsValid() && !LinkSpouses(Id, Requested.Spouse))
	{
		Warn(TEXT("spouse"), Requested.Spouse);
	}
	for (const FDANpcId Child : Requested.Children)
	{
		if (!LinkParentChild(Id, Child)) { Warn(TEXT("child"), Child); }
	}
	for (const FDANpcId Sibling : Requested.Siblings)
	{
		if (!LinkSiblings(Id, Sibling)) { Warn(TEXT("sibling"), Sibling); }
	}
	// FormerSpouses only come from a death followed by a new marriage; they can't be requested.
}

void FDANpcSimulation::Step(const FDANpcSimContext& Context, double StepSimSeconds, TArray<FDANpcEvent>* OutEvents)
{
	if (!FMath::IsFinite(StepSimSeconds) || StepSimSeconds <= 0.0)
	{
		return;
	}
	// Steps never overlap: finish a sliced one first.
	ContinueStep(Context, MAX_int32, OutEvents);
	if (BeginStep(StepSimSeconds))
	{
		ContinueStep(Context, MAX_int32, OutEvents);
	}
}

bool FDANpcSimulation::BeginStep(double StepSimSeconds)
{
	if (!FMath::IsFinite(StepSimSeconds) || StepSimSeconds <= 0.0 || IsStepInProgress())
	{
		return false;
	}
	SimTimeSeconds += StepSimSeconds;
	SliceStepSeconds = StepSimSeconds;
	SliceCursor = 0;
	SliceEnd = Npcs.Num();
	return true;
}

int32 FDANpcSimulation::ContinueStep(const FDANpcSimContext& Context, int32 MaxNpcs, TArray<FDANpcEvent>* OutEvents)
{
	const int32 Last = static_cast<int32>(FMath::Min<int64>(SliceEnd, static_cast<int64>(SliceCursor) + FMath::Max(0, MaxNpcs)));
	const int32 Ran = FMath::Max(0, Last - SliceCursor);
	// One sun for everyone: sim time stands still while a step is in progress, so every slice gets the same grid time.
	FDANpcGridTime GridTime;
	const bool bRoutines = Ran > 0 && Context.Routines && Context.Routines->bEnabled;
	if (bRoutines)
	{
		GridTime = Context.Routines->ToGrid(SimTimeSeconds + Context.CalendarOffsetSeconds, Context.WorldTime);
	}
	for (; SliceCursor < Last; ++SliceCursor)
	{
		FDANpcRecord& Npc = Npcs[SliceCursor];
		if (!Npc.IsAlive())
		{
			continue; // The dead never act.
		}
		const UDANpcArchetype* Archetype = Context.Archetypes.FindArchetype(Npc.ArchetypeId);
		if (!Archetype)
		{
			continue; // Archetype removed or not loaded: freeze the NPC rather than guess its rules.
		}
		StepNpc(Context, bRoutines ? &GridTime : nullptr, Npc, *Archetype, SliceStepSeconds, OutEvents);
	}
	return Ran;
}

void FDANpcSimulation::StepNpc(const FDANpcSimContext& Context, const FDANpcGridTime* GridTime, FDANpcRecord& Npc, const UDANpcArchetype& Archetype, double Dt, TArray<FDANpcEvent>* OutEvents)
{
	const FName* Override = GridTime && Context.RoutineOverrides ? Context.RoutineOverrides->Find(Npc.Id.Value) : nullptr;
	const FDANpcRoutine* Routine = GridTime ? Context.Routines->FindRoutine(Npc, Archetype, Override ? *Override : FName()) : nullptr;
	if (Routine)
	{
		FollowRoutine(*Context.Routines, *Routine, *GridTime, Npc, Archetype, OutEvents);
	}
	else
	{
		Npc.Activity = EDANpcRoutineActivity::None;
	}

	DecayNeeds(Context, Npc, Archetype, Dt);
	ProgressAction(Context, Npc, Archetype, Dt, OutEvents);
	TryEat(Context, Npc, Archetype, OutEvents);
	if (Npc.Activity == EDANpcRoutineActivity::EatAtHome || Npc.Activity == EDANpcRoutineActivity::EatAtTavern)
	{
		EatMeal(*Context.Routines, Npc, Archetype, OutEvents);
	}

	// Starvation: Hunger has to stay at zero, even after trying to eat, for the whole allowance.
	if (Npc.Needs.Hunger <= 0.f)
	{
		Npc.StarvingSeconds += Dt;
		const double Allowance = static_cast<double>(Archetype.StarvationDeathSimHours) * DANpcSimulationPrivate::SecondsPerHour;
		if (Allowance > 0.0 && Npc.StarvingSeconds >= Allowance)
		{
			Die(Npc, EDANpcDeathCause::Starvation, OutEvents);
			return;
		}
	}
	else
	{
		Npc.StarvingSeconds = 0.0;
	}

	if (Npc.Action == EDANpcAction::Idle)
	{
		ChooseAction(Context, Npc, Archetype, OutEvents);
	}
}

void FDANpcSimulation::FollowRoutine(const FDANpcRoutineRules& Rules, const FDANpcRoutine& Routine, const FDANpcGridTime& GridTime, FDANpcRecord& Npc,
	const UDANpcArchetype& Archetype, TArray<FDANpcEvent>* OutEvents) const
{
	Npc.Activity = Rules.Resolve(Routine, Npc, Archetype, GridTime);

	if (Npc.Action == EDANpcAction::Resting && Npc.Activity != EDANpcRoutineActivity::Sleep)
	{
		// Morning, or a feast: up, unless they are still worn out or afraid.
		if (Npc.Needs.Rest >= FMath::Max(Rules.WakeAbove, Rules.ExhaustedBelow) && Npc.Needs.Safety >= FMath::Max(Rules.WakeAbove, Archetype.Safety.ActBelow))
		{
			Npc.Action = EDANpcAction::Idle;
			DANpcSimulationPrivate::Emit(OutEvents, Npc.Id, EDANpcEventType::FinishedResting, SimTimeSeconds);
		}
	}
	else if (Npc.Action == EDANpcAction::Working && Npc.CurrentRecipeId.IsNone() && Npc.Activity != EDANpcRoutineActivity::Work)
	{
		// Shift work stops for a meal, a prayer or the end of the day. Something on the bench is finished first.
		Npc.Action = EDANpcAction::Idle;
		Npc.ActionRemainingSeconds = 0.0;
		DANpcSimulationPrivate::Emit(OutEvents, Npc.Id, EDANpcEventType::FinishedShift, SimTimeSeconds);
	}
}

void FDANpcSimulation::EatMeal(const FDANpcRoutineRules& Rules, FDANpcRecord& Npc, const UDANpcArchetype& Archetype, TArray<FDANpcEvent>* OutEvents) const
{
	if (Npc.Needs.Hunger >= Rules.MealEatBelow)
	{
		return;
	}
	for (const FDANpcConsumable& Food : Archetype.Consumables)
	{
		const FName ItemId = Food.GetItemId();
		if (Food.Need != EDANeed::Hunger || Food.Restore <= 0.f || ItemId.IsNone() || Npc.Inventory.CountItem(ItemId) <= 0)
		{
			continue;
		}
		// Only their best food, and only if they have room for all of it: mealtimes move eating earlier, they don't make a
		// town eat more, and nobody fills up on raw grain because the bread would not quite fit.
		if (Npc.Needs.Hunger + Food.Restore <= 1.f && Npc.Inventory.RemoveItem(ItemId, 1) == EDAInventoryResult::Success)
		{
			Npc.Needs.Add(EDANeed::Hunger, Food.Restore);
			DANpcSimulationPrivate::Emit(OutEvents, Npc.Id, EDANpcEventType::Ate, SimTimeSeconds, ItemId);
		}
		return;
	}
}

void FDANpcSimulation::DecayNeeds(const FDANpcSimContext& Context, FDANpcRecord& Npc, const UDANpcArchetype& Archetype, double Dt) const
{
	const double Hours = Dt / DANpcSimulationPrivate::SecondsPerHour;
	for (const EDANeed Need : DANpcSimulationPrivate::AllNeeds)
	{
		double Decay = FMath::Max(0.0, static_cast<double>(Archetype.GetNeedRule(Need).DecayPerSimHour)) * Hours;
		if (Need == EDANeed::Rest && Npc.Activity != EDANpcRoutineActivity::None)
		{
			Decay *= FMath::Max(0.f, Context.Routines->RestDecayScale);
		}
		Npc.Needs.Add(Need, static_cast<float>(-Decay));
	}
}

void FDANpcSimulation::ProgressAction(const FDANpcSimContext& Context, FDANpcRecord& Npc, const UDANpcArchetype& Archetype, double Dt, TArray<FDANpcEvent>* OutEvents) const
{
	switch (Npc.Action)
	{
	case EDANpcAction::Resting:
	{
		const double Hours = Dt / DANpcSimulationPrivate::SecondsPerHour;
		const bool bAsleep = Npc.Activity == EDANpcRoutineActivity::Sleep;
		const float RestScale = bAsleep ? FMath::Max(0.f, Context.Routines->SleepRecoveryScale) : 1.f;
		Npc.Needs.Add(EDANeed::Rest, static_cast<float>(FMath::Max(0.f, Archetype.RestRecoveryPerSimHour) * RestScale * Hours));
		Npc.Needs.Add(EDANeed::Safety, static_cast<float>(FMath::Max(0.f, Archetype.SafetyRecoveryPerSimHour) * Hours));
		// In the routine's sleeping hours they sleep on, however rested.
		if (!bAsleep && Npc.Needs.Rest >= Archetype.RestUntil && Npc.Needs.Safety >= Archetype.RestUntil)
		{
			Npc.Action = EDANpcAction::Idle;
			DANpcSimulationPrivate::Emit(OutEvents, Npc.Id, EDANpcEventType::FinishedResting, SimTimeSeconds);
		}
		break;
	}
	case EDANpcAction::Working:
	{
		Npc.ActionRemainingSeconds -= Dt;
		if (Npc.ActionRemainingSeconds > 0.0)
		{
			break;
		}
		if (Npc.CurrentRecipeId.IsNone())
		{
			// A block of shift work: nothing to craft, nothing made.
			Npc.Action = EDANpcAction::Idle;
			Npc.ActionRemainingSeconds = 0.0;
			DANpcSimulationPrivate::Emit(OutEvents, Npc.Id, EDANpcEventType::FinishedShift, SimTimeSeconds);
			break;
		}
		// Same rule as player crafting: inputs are only taken now, after a fresh check, all or nothing.
		const FName RecipeId = Npc.CurrentRecipeId;
		const UDARecipeDefinition* Recipe = Context.Catalog.FindRecipeDefinition(RecipeId);
		const bool bCrafted = Recipe && Npc.Inventory.Craft(Context.Catalog, *Recipe) == EDAInventoryResult::Success;
		DANpcSimulationPrivate::Emit(OutEvents, Npc.Id, bCrafted ? EDANpcEventType::Crafted : EDANpcEventType::CraftFailed, SimTimeSeconds, RecipeId);

		Npc.Action = EDANpcAction::Idle;
		Npc.CurrentRecipeId = NAME_None;
		Npc.ActionRemainingSeconds = 0.0;
		break;
	}
	case EDANpcAction::Idle:
	default:
		break;
	}
}

void FDANpcSimulation::TryEat(const FDANpcSimContext& Context, FDANpcRecord& Npc, const UDANpcArchetype& Archetype, TArray<FDANpcEvent>* OutEvents) const
{
	// At most one item per need per step, taken from the archetype's preference order.
	for (const EDANeed Need : DANpcSimulationPrivate::AllNeeds)
	{
		if (Npc.Needs.Get(Need) >= Archetype.GetNeedRule(Need).ActBelow)
		{
			continue;
		}
		for (const FDANpcConsumable& Consumable : Archetype.Consumables)
		{
			const FName ItemId = Consumable.GetItemId();
			if (Consumable.Need != Need || Consumable.Restore <= 0.f || ItemId.IsNone() || Npc.Inventory.CountItem(ItemId) <= 0)
			{
				continue;
			}
			if (Npc.Inventory.RemoveItem(ItemId, 1) == EDAInventoryResult::Success)
			{
				Npc.Needs.Add(Need, Consumable.Restore);
				DANpcSimulationPrivate::Emit(OutEvents, Npc.Id, EDANpcEventType::Ate, SimTimeSeconds, ItemId);
				break;
			}
		}
	}
}

void FDANpcSimulation::ChooseAction(const FDANpcSimContext& Context, FDANpcRecord& Npc, const UDANpcArchetype& Archetype, TArray<FDANpcEvent>* OutEvents) const
{
	const bool bRoutine = Npc.Activity != EDANpcRoutineActivity::None;
	// A routine has a night for sleeping, so only the worn out go home before it.
	const float TiredBelow = bRoutine ? FMath::Min(Archetype.Rest.ActBelow, Context.Routines->ExhaustedBelow) : Archetype.Rest.ActBelow;
	if (Npc.Activity == EDANpcRoutineActivity::Sleep || Npc.Needs.Rest < TiredBelow || Npc.Needs.Safety < Archetype.Safety.ActBelow)
	{
		Npc.Action = EDANpcAction::Resting;
		DANpcSimulationPrivate::Emit(OutEvents, Npc.Id, EDANpcEventType::StartedResting, SimTimeSeconds);
		return;
	}

	if (bRoutine && Npc.Activity != EDANpcRoutineActivity::Work)
	{
		return; // A meal, the tavern, a prayer, a feast or their own time. The body goes where Activity says.
	}

	for (const FPrimaryAssetId& RecipeAssetId : Archetype.WorkRecipes)
	{
		const UDARecipeDefinition* Recipe = Context.Catalog.FindRecipeDefinition(RecipeAssetId.PrimaryAssetName);
		if (!Recipe || Npc.Inventory.CanCraft(Context.Catalog, *Recipe) != EDAInventoryResult::Success)
		{
			continue;
		}
		if (Archetype.StopWorkAtHeld > 0 && !Recipe->Outputs.IsEmpty())
		{
			bool bStocked = true;
			for (const FDAItemAmount& Made : Recipe->Outputs)
			{
				bStocked &= Npc.Inventory.CountItem(Made.GetItemId()) >= Archetype.StopWorkAtHeld;
			}
			if (bStocked)
			{
				continue; // enough of it unsold already
			}
		}
		Npc.Action = EDANpcAction::Working;
		Npc.CurrentRecipeId = RecipeAssetId.PrimaryAssetName;
		Npc.ActionRemainingSeconds = CraftDurationSimSeconds(Context, Archetype, *Recipe);
		DANpcSimulationPrivate::Emit(OutEvents, Npc.Id, EDANpcEventType::StartedWork, SimTimeSeconds, Npc.CurrentRecipeId);
		return;
	}

	if (bRoutine)
	{
		// The routine has already settled that this is a working hour, and FollowRoutine ends the block when it stops
		// being one. Archetypes without shifts (farmers) stay idle, which leaves them free for farm jobs.
		if (Archetype.bWorksShifts)
		{
			Npc.Action = EDANpcAction::Working;
			Npc.CurrentRecipeId = NAME_None;
			Npc.ActionRemainingSeconds = FMath::Max(0.1, static_cast<double>(Archetype.ShiftBlockSimHours)) * DANpcSimulationPrivate::SecondsPerHour;
			DANpcSimulationPrivate::Emit(OutEvents, Npc.Id, EDANpcEventType::StartedWork, SimTimeSeconds);
		}
		return;
	}

	// Nothing to craft: work the trade anyway during shift hours, in blocks, ending no later than the shift does.
	const float Hour = Context.HourAt(SimTimeSeconds);
	if (Archetype.IsShiftHour(Hour))
	{
		float HoursLeft = Archetype.ShiftEndHour - Hour;
		if (HoursLeft <= 0.f)
		{
			HoursLeft += 24.f;
		}
		const double Block = FMath::Min(FMath::Max(0.1f, Archetype.ShiftBlockSimHours), HoursLeft) * DANpcSimulationPrivate::SecondsPerHour;
		Npc.Action = EDANpcAction::Working;
		Npc.CurrentRecipeId = NAME_None;
		Npc.ActionRemainingSeconds = FMath::Max(1.0, Block);
		DANpcSimulationPrivate::Emit(OutEvents, Npc.Id, EDANpcEventType::StartedWork, SimTimeSeconds);
	}
}

double FDANpcSimulation::CraftDurationSimSeconds(const FDANpcSimContext& Context, const UDANpcArchetype& Archetype, const UDARecipeDefinition& Recipe)
{
	// CraftSeconds is real time (a player's craft). In sim time that is TimeRatio times longer,
	// so at multiplier 1 an NPC produces at the same real-world pace as a player.
	const double Seconds = static_cast<double>(FMath::Max(0.f, Recipe.CraftSeconds))
		* FMath::Max(0.0, Context.TimeRatio)
		* static_cast<double>(FMath::Max(0.01f, Archetype.WorkTimeMultiplier));
	return FMath::IsFinite(Seconds) ? Seconds : 0.0;
}

int32 FDANpcSimulation::EndShiftWork(TArray<FDANpcEvent>* OutEvents)
{
	int32 Ended = 0;
	for (FDANpcRecord& Npc : Npcs)
	{
		if (Npc.IsAlive() && Npc.Action == EDANpcAction::Working && Npc.CurrentRecipeId.IsNone())
		{
			Npc.Action = EDANpcAction::Idle;
			Npc.ActionRemainingSeconds = 0.0;
			DANpcSimulationPrivate::Emit(OutEvents, Npc.Id, EDANpcEventType::FinishedShift, SimTimeSeconds);
			++Ended;
		}
	}
	return Ended;
}

bool FDANpcSimulation::KillNpc(FDANpcId Id, EDANpcDeathCause Cause, TArray<FDANpcEvent>* OutEvents, const FDAPersonRef& Killer, const FVector* Location)
{
	FDANpcRecord* Npc = FindMutableNpc(Id);
	if (!Npc || !Npc->IsAlive())
	{
		return false;
	}
	Die(*Npc, Cause == EDANpcDeathCause::None ? EDANpcDeathCause::Killed : Cause, OutEvents, Killer, Location);
	return true;
}

void FDANpcSimulation::Die(FDANpcRecord& Npc, EDANpcDeathCause Cause, TArray<FDANpcEvent>* OutEvents, const FDAPersonRef& Killer, const FVector* Location) const
{
	Npc.bAlive = false;
	Npc.DeathCause = Cause;
	Npc.DeathSimTime = SimTimeSeconds;
	Npc.Action = EDANpcAction::Idle;
	Npc.Activity = EDANpcRoutineActivity::None;
	Npc.CurrentRecipeId = NAME_None;
	Npc.ActionRemainingSeconds = 0.0;
	if (OutEvents)
	{
		FDANpcEvent& Event = OutEvents->Emplace_GetRef(Npc.Id, EDANpcEventType::Died, SimTimeSeconds);
		// An NPC can't be recorded as its own killer.
		Event.Instigator = Killer != FDAPersonRef::FromNpc(Npc.Id) ? Killer : FDAPersonRef();
		Event.Location = Location ? *Location : Npc.HomeLocation;
	}
}

// ---- Families ----

bool FDANpcSimulation::IsAncestorOf(FDANpcId Ancestor, FDANpcId Descendant) const
{
	// Breadth-first up the parent links. Bounded: each record has at most two parents and we stop after
	// visiting a fixed number of records, which is far deeper than any family tree the sim will build.
	constexpr int32 MaxVisited = 256;
	TArray<FDANpcId, TInlineAllocator<16>> Queue;
	Queue.Add(Descendant);
	for (int32 Index = 0; Index < Queue.Num() && Index < MaxVisited; ++Index)
	{
		const FDANpcRecord* Record = FindNpc(Queue[Index]);
		if (!Record)
		{
			continue;
		}
		for (const FDANpcId Parent : Record->Family.Parents)
		{
			if (Parent == Ancestor)
			{
				return true;
			}
			Queue.AddUnique(Parent);
		}
	}
	return false;
}

bool FDANpcSimulation::ShareAParent(const FDANpcRecord& A, const FDANpcRecord& B) const
{
	for (const FDANpcId Parent : A.Family.Parents)
	{
		if (B.Family.Parents.Contains(Parent))
		{
			return true;
		}
	}
	return false;
}

bool FDANpcSimulation::LinkParentChild(FDANpcId Parent, FDANpcId Child)
{
	FDANpcRecord* ParentRecord = FindMutableNpc(Parent);
	FDANpcRecord* ChildRecord = FindMutableNpc(Child);
	if (!ParentRecord || !ChildRecord || Parent == Child)
	{
		return false;
	}
	if (GetKinship(Child, Parent) != EDAKinship::None)
	{
		return false; // already linked as something (parent, spouse, sibling...)
	}
	if (ChildRecord->Family.Parents.Num() >= FDANpcFamily::MaxParents || IsAncestorOf(Child, Parent))
	{
		return false;
	}
	ChildRecord->Family.Parents.Add(Parent);
	ParentRecord->Family.Children.Add(Child);
	return true;
}

bool FDANpcSimulation::LinkSpouses(FDANpcId A, FDANpcId B)
{
	FDANpcRecord* RecordA = FindMutableNpc(A);
	FDANpcRecord* RecordB = FindMutableNpc(B);
	if (!RecordA || !RecordB || A == B || !RecordA->IsAlive() || !RecordB->IsAlive())
	{
		return false;
	}
	if (GetKinship(A, B) != EDAKinship::None)
	{
		return false; // no marrying parents, children, siblings, or the same spouse twice
	}
	auto HasLivingSpouse = [this](const FDANpcRecord& Record)
	{
		const FDANpcRecord* Spouse = Record.Family.Spouse.IsValid() ? FindNpc(Record.Family.Spouse) : nullptr;
		return Spouse && Spouse->IsAlive();
	};
	if (HasLivingSpouse(*RecordA) || HasLivingSpouse(*RecordB))
	{
		return false;
	}
	for (FDANpcRecord* Record : { RecordA, RecordB })
	{
		if (Record->Family.Spouse.IsValid())
		{
			Record->Family.FormerSpouses.AddUnique(Record->Family.Spouse);
		}
	}
	RecordA->Family.Spouse = B;
	RecordB->Family.Spouse = A;
	return true;
}

bool FDANpcSimulation::LinkSiblings(FDANpcId A, FDANpcId B)
{
	FDANpcRecord* RecordA = FindMutableNpc(A);
	FDANpcRecord* RecordB = FindMutableNpc(B);
	if (!RecordA || !RecordB || A == B || GetKinship(A, B) != EDAKinship::None)
	{
		return false;
	}
	RecordA->Family.Siblings.Add(B);
	RecordB->Family.Siblings.Add(A);
	return true;
}

EDAKinship FDANpcSimulation::GetKinship(FDANpcId Id, FDANpcId Other) const
{
	const FDANpcRecord* Record = FindNpc(Id);
	const FDANpcRecord* OtherRecord = FindNpc(Other);
	if (!Record || !OtherRecord || Id == Other)
	{
		return EDAKinship::None;
	}
	const FDANpcFamily& Family = Record->Family;
	if (Family.Parents.Contains(Other))       { return EDAKinship::Parent; }
	if (Family.Children.Contains(Other))      { return EDAKinship::Child; }
	if (Family.Spouse == Other)               { return EDAKinship::Spouse; }
	if (Family.FormerSpouses.Contains(Other)) { return EDAKinship::FormerSpouse; }
	if (Family.Siblings.Contains(Other) || ShareAParent(*Record, *OtherRecord))
	{
		return EDAKinship::Sibling;
	}
	return EDAKinship::None;
}

void FDANpcSimulation::GatherRelatives(FDANpcId Id, TArray<FDANpcId>& OutIds) const
{
	OutIds.Reset();
	const FDANpcRecord* Record = FindNpc(Id);
	if (!Record)
	{
		return;
	}
	const FDANpcFamily& Family = Record->Family;
	OutIds.Append(Family.Parents);
	OutIds.Append(Family.Children);
	if (Family.Spouse.IsValid())
	{
		OutIds.Add(Family.Spouse);
	}
	OutIds.Append(Family.FormerSpouses);
	OutIds.Append(Family.Siblings);
	for (const FDANpcId Parent : Family.Parents)
	{
		if (const FDANpcRecord* ParentRecord = FindNpc(Parent))
		{
			OutIds.Append(ParentRecord->Family.Children); // half and full siblings
		}
	}
	OutIds.RemoveAll([Id](const FDANpcId Other) { return Other == Id || !Other.IsValid(); });
	OutIds.Sort();
	// Drop repeats (the list is sorted).
	for (int32 Index = OutIds.Num() - 1; Index > 0; --Index)
	{
		if (OutIds[Index] == OutIds[Index - 1])
		{
			OutIds.RemoveAt(Index);
		}
	}
}

TArray<FDANpcMemory>* FDANpcSimulation::GetMutableMemories(FDANpcId Id)
{
	FDANpcRecord* Npc = FindMutableNpc(Id);
	return Npc && Npc->IsAlive() ? &Npc->Memories : nullptr;
}

const FDANpcRecord* FDANpcSimulation::FindNpc(FDANpcId Id) const
{
	const int32* Index = IndexById.Find(Id);
	return Index ? &Npcs[*Index] : nullptr;
}

FDANpcRecord* FDANpcSimulation::FindMutableNpc(FDANpcId Id)
{
	const int32* Index = IndexById.Find(Id);
	return Index ? &Npcs[*Index] : nullptr;
}

int32 FDANpcSimulation::NumAlive() const
{
	int32 Count = 0;
	for (const FDANpcRecord& Npc : Npcs)
	{
		Count += Npc.IsAlive() ? 1 : 0;
	}
	return Count;
}

void FDANpcSimulation::GatherAliveNpcsNear(const FVector& Origin, double Radius, TArray<FDANpcId>& OutIds) const
{
	OutIds.Reset();
	if (Radius < 0.0)
	{
		return;
	}
	const double RadiusSquared = Radius * Radius;
	for (const FDANpcRecord& Npc : Npcs)
	{
		if (Npc.IsAlive() && FVector::DistSquared(Npc.HomeLocation, Origin) <= RadiusSquared)
		{
			OutIds.Add(Npc.Id);
		}
	}
}

FDANpcRecord* FDANpcSimulation::GetMutableLivingNpc(FDANpcId Id)
{
	FDANpcRecord* Npc = FindMutableNpc(Id);
	return Npc && Npc->IsAlive() ? Npc : nullptr;
}

FDAInventory* FDANpcSimulation::GetMutableInventory(FDANpcId Id)
{
	FDANpcRecord* Npc = FindMutableNpc(Id);
	return Npc && Npc->IsAlive() ? &Npc->Inventory : nullptr;
}

int64 FDANpcSimulation::TakeCoins(FDANpcId Id, int64 Amount)
{
	FDANpcRecord* Npc = FindMutableNpc(Id);
	if (!Npc || !Npc->IsAlive() || Amount <= 0)
	{
		return 0;
	}
	const int64 Taken = FMath::Min(Amount, FMath::Max<int64>(0, Npc->Coins));
	Npc->Coins -= Taken;
	return Taken;
}

bool FDANpcSimulation::RestoreState(TArray<FDANpcRecord>&& Records, double InSimTimeSeconds, int64 InNextNpcId, FString& OutError)
{
	if (!Npcs.IsEmpty())
	{
		OutError = TEXT("the simulation already has NPCs, so a saved world can't be loaded over them");
		return false;
	}
	if (InSimTimeSeconds < 0.0 || !FMath::IsFinite(InSimTimeSeconds) || InNextNpcId < 1)
	{
		OutError = TEXT("saved sim time or next id is out of range");
		return false;
	}
	int64 Previous = 0;
	for (const FDANpcRecord& Record : Records)
	{
		if (Record.Id.Value <= Previous || Record.Id.Value >= InNextNpcId)
		{
			OutError = TEXT("saved NPC ids are not strictly increasing and below the next id");
			return false;
		}
		Previous = Record.Id.Value;
	}
	if (!DANpcPersistence::ValidateRelations(Records, OutError))
	{
		return false;
	}
	Npcs = MoveTemp(Records);
	IndexById.Reset();
	for (int32 Index = 0; Index < Npcs.Num(); ++Index)
	{
		IndexById.Add(Npcs[Index].Id, Index);
	}
	NextId = InNextNpcId;
	SimTimeSeconds = InSimTimeSeconds;
	SliceCursor = 0;
	SliceEnd = 0;
	return true;
}

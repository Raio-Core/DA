// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DADialogue.h"
#include "DAQuestPremises.h"
#include "World/DAWorldNames.h"
#include "DANpcSimulation.h"
#include "DASimRandom.h"

FDADialogueTemplates::FDADialogueTemplates()
{
	GreetingDay = {
		TEXT("Well met."),
		TEXT("Good day to you."),
		TEXT("Mind the road, traveller."),
		TEXT("Keep your boots dry and your blade near."),
		TEXT("Salt and iron hold this parish together.")
	};
	GreetingNight = {
		TEXT("Late to be out."),
		TEXT("Keep your voice down, it's night."),
		TEXT("You'd best find a fire."),
		TEXT("Do not stray past the lantern posts after dark."),
		TEXT("The fog settles low in the hollows tonight.")
	};

	Hungry = {
		TEXT("I haven't eaten since yesterday."),
		TEXT("My belly has been empty a while now."),
		TEXT("Winter stores are thin and bread is dear.")
	};
	Tired = {
		TEXT("I'm worn to the bone."),
		TEXT("I could sleep standing up."),
		TEXT("Been hauling timber and stone since dawn.")
	};
	Afraid = {
		TEXT("I don't sleep easy these days."),
		TEXT("Something's wrong out there. I can feel it."),
		TEXT("Wolves have been bold near the fold, and worse in the barrows.")
	};

	IntroWitnessed = { TEXT("I saw it myself. "), TEXT("I was there. ") };
	IntroInvolved = { TEXT("It happened to me. "), TEXT("I will not forget it. ") };
	IntroFamily = { TEXT("I lost kin. ") };
	IntroToldBy = { TEXT("{Teller} told me: "), TEXT("I had it from {Teller}: ") };
	IntroRumour = { TEXT("They say: "), TEXT("Folk are saying: "), TEXT("I heard tell: ") };

	Killed = { TEXT("{Actor} killed {Target} {Place}, {When}."), TEXT("{Target} was killed {Place}, {When}, by {Actor}.") };
	Assaulted = { TEXT("{Actor} attacked {Target} {Place}, {When}."), TEXT("{Actor} set upon {Target} {Place}, {When}.") };
	Robbed = { TEXT("{Actor} robbed {Target} {Place}, {When}."), TEXT("{Target} was robbed {Place}, {When}, by {Actor}.") };
	Helped = { TEXT("{Actor} helped {Target} {Place}, {When}."), TEXT("{Target} was helped {Place}, {When}, by {Actor}.") };
	Traded = { TEXT("{Actor} struck a fair deal with {Target} {Place}, {When}.") };
	Died = { TEXT("{Target} died {Place}, {When}."), TEXT("{Target} is dead. It happened {Place}, {When}.") };
	Jailed = { TEXT("{Actor} was thrown in the cells {Place}, {When}."), TEXT("They locked {Actor} up {Place}, {When}.") };
	Imprisoned = { TEXT("{Actor} was sent to prison {Place}, {When}."), TEXT("They put {Actor} away {Place}, {When}. Prison, not the cells.") };
	Abandoned = { TEXT("{Actor} turned away when {Target} begged for help {Place}, {When}."), TEXT("{Target} asked {Actor} for help {Place}, {When}, and got none.") };
	Profiteered = { TEXT("{Actor} sold to {Target} at a robber's price in the hard days {Place}, {When}."), TEXT("{Actor} made {Target} pay through the nose {Place}, {When}, while folk went without.") };

	Unsure = TEXT(" I wouldn't swear to it.");
	SeverityLow = TEXT(" It was hardly more than a scuffle.");
	SeverityHigh = TEXT(" It was terrible, by all accounts.");

	AccuseKilled = { TEXT("I know your face. You killed {Target}."), TEXT("You're the one who killed {Target}. Don't deny it.") };
	AccuseAssaulted = { TEXT("You're the one who attacked {Target}. I remember."), TEXT("I've heard what you did to {Target}.") };
	AccuseRobbed = { TEXT("You robbed {Target}. Don't think we've forgotten."), TEXT("So you're the thief who robbed {Target}.") };
	ThanksHelped = { TEXT("You helped {Target}. I won't forget that."), TEXT("They say you helped {Target}. Thank you.") };
	KnowsJailed = { TEXT("Out of the cells already? Keep your hands to yourself."), TEXT("I know you've seen the inside of a cell. Mind yourself here.") };
	KnowsImprisoned = { TEXT("I heard where you've been. Prison leaves a mark."), TEXT("You did your time in prison, they say. I'll be watching all the same.") };
	ReproachAbandoned = { TEXT("You're the one who turned your back on {Target} when they needed you."), TEXT("{Target} asked you for help, they say. You walked on.") };
	ReproachProfiteered = { TEXT("You sold to {Target} at a robber's price when they were going hungry. I know about you."), TEXT("They say you got rich on {Target}'s bad luck.") };

	AskDeliver = {
		TEXT("Could you bring me {Count} {Item}? I'll pay {Reward} coin."),
		TEXT("I need {Count} {Item}, and soon. {Reward} coin for your trouble."),
		TEXT("My shelves are bare of {Item}. Fetch {Count} and {Reward} coin is yours.")
	};
	AskHunt = {
		TEXT("It's not safe around {Region}. Put down {Count} of the {Enemies} and I'll pay {Reward} coin."),
		TEXT("Clear out {Count} of the {Enemies} near {Region}: {Reward} coin."),
		TEXT("The roads around {Region} won't stay open with {Enemies} prowling. Cull {Count} for {Reward} coin.")
	};
	AskEscortVisit = {
		TEXT("I mean to visit {Kin} in {Destination}, but I won't walk that road alone. See me there and I'll pay {Reward} coin."),
		TEXT("Are you headed towards {Destination}? {Kin} is expecting me. {Reward} coin if you walk with me.")
	};
	AskEscortRefuge = {
		TEXT("I can't stay here another night. Get me to {Kin} in {Destination} and {Reward} coin is yours."),
		TEXT("I'm leaving for good. {Kin} will take me in at {Destination}, if I live to reach it. {Reward} coin to see me there.")
	};
	EscortSettingOff = {
		TEXT("Lead on. I'll keep close behind you."),
		TEXT("I'm ready. Don't get too far ahead of me.")
	};
	EscortOnTheRoad = {
		TEXT("Let's keep moving. I don't like standing still out here."),
		TEXT("I'm still with you. Which way now?")
	};
}

FString FDADialogueBuilder::Render(const FString& Template, const TMap<FString, FString>& Tokens)
{
	FString Result = Template;
	for (const TPair<FString, FString>& Pair : Tokens)
	{
		Result.ReplaceInline(*(TEXT("{") + Pair.Key + TEXT("}")), *Pair.Value, ESearchCase::CaseSensitive);
	}
	return Result;
}

FString FDADialogueBuilder::DescribeWhen(double NowSimSeconds, double FactSimSeconds, double UncertaintySeconds)
{
	const double Hours = FMath::Max(0.0, NowSimSeconds - FactSimSeconds) / 3600.0;
	if (UncertaintySeconds / 3600.0 > 24.0)
	{
		return TEXT("some days back, I can't say when");
	}
	const FString About = (UncertaintySeconds / 3600.0 > 6.0) ? TEXT("about ") : TEXT("");
	if (Hours < 1.0)
	{
		return TEXT("just now");
	}
	if (Hours < 12.0)
	{
		return TEXT("earlier today");
	}
	if (Hours < 36.0)
	{
		return About + TEXT("yesterday");
	}
	return FString::Printf(TEXT("%s%d days ago"), *About, FMath::RoundToInt(static_cast<float>(Hours / 24.0)));
}

namespace
{
	FString Capitalize(FString Text)
	{
		if (!Text.IsEmpty())
		{
			Text[0] = FChar::ToUpper(Text[0]);
		}
		return Text;
	}

	FString Pick(const TArray<FString>& Options, FDASimRandom& Random)
	{
		return Options.IsEmpty() ? FString() : Options[Random.Index(Options.Num())];
	}

	bool IsBadKind(EDAFactKind Kind)
	{
		return Kind == EDAFactKind::Killed || Kind == EDAFactKind::Assaulted || Kind == EDAFactKind::Robbed;
	}

	FString PersonText(const FDADialogueContext& Context, const FDAPersonRef& Person, bool bKnown)
	{
		if (!bKnown || !Person.IsValid())
		{
			return TEXT("someone");
		}
		if (Person == Context.Listener)
		{
			return TEXT("you");
		}
		if (Person.IsNpc())
		{
			const FDANpcRecord* Record = Context.Sim.FindNpc(Person.AsNpc());
			return (Record && !Record->DisplayName.IsEmpty()) ? Record->DisplayName : TEXT("a local");
		}
		return Context.PlayerName ? Context.PlayerName(Person) : FString(TEXT("a traveller"));
	}

	/** "the Great Marsh" (World.json), never the region ID. */
	FString RegionText(FName Region)
	{
		return FDAWorldNames::Get().RegionName(Region);
	}

	const TArray<FString>& BodyFor(const FDADialogueTemplates& T, EDAFactKind Kind)
	{
		switch (Kind)
		{
		case EDAFactKind::Killed:    return T.Killed;
		case EDAFactKind::Assaulted: return T.Assaulted;
		case EDAFactKind::Robbed:    return T.Robbed;
		case EDAFactKind::Helped:    return T.Helped;
		case EDAFactKind::Traded:    return T.Traded;
		case EDAFactKind::Jailed:    return T.Jailed;
		case EDAFactKind::Imprisoned: return T.Imprisoned;
		case EDAFactKind::Abandoned: return T.Abandoned;
		case EDAFactKind::Profiteered: return T.Profiteered;
		default:                     return T.Died;
		}
	}

	float Rank(const FDANpcMemory& Memory)
	{
		return Memory.Salience * (0.5f + 0.5f * Memory.Confidence);
	}

	TMap<FString, FString> MemoryTokens(const FDADialogueContext& Context, const FDANpcRecord& Npc, const FDANpcMemory& Memory)
	{
		TMap<FString, FString> Tokens;
		Tokens.Add(TEXT("Actor"), PersonText(Context, Memory.Fact.Actor, Memory.bKnowsActor));
		Tokens.Add(TEXT("Target"), PersonText(Context, Memory.Fact.Target, Memory.bKnowsTarget));
		Tokens.Add(TEXT("Teller"), PersonText(Context, FDAPersonRef::FromNpc(Memory.ToldBy), Memory.ToldBy.IsValid()));
		FString Place = TEXT("somewhere");
		if (Memory.bKnowsRegion && !Memory.Fact.Region.IsNone())
		{
			Place = (Memory.Fact.Region == Npc.HomeRegion ? TEXT("here in ") : TEXT("in ")) + RegionText(Memory.Fact.Region);
		}
		Tokens.Add(TEXT("Place"), Place);
		Tokens.Add(TEXT("When"), FDADialogueBuilder::DescribeWhen(Context.Sim.GetSimTimeSeconds(), Memory.Fact.SimTime, Memory.TimeUncertaintySeconds));
		return Tokens;
	}

	FString SayMemory(const FDADialogueContext& Context, const FDADialogueTemplates& T, const FDANpcRecord& Npc, const FDANpcMemory& Memory, FDASimRandom& Random)
	{
		const TMap<FString, FString> Tokens = MemoryTokens(Context, Npc, Memory);

		FString Intro;
		switch (Memory.Source)
		{
		case EDAMemorySource::Witnessed: Intro = Pick(T.IntroWitnessed, Random); break;
		case EDAMemorySource::Involved:  Intro = Pick(T.IntroInvolved, Random); break;
		case EDAMemorySource::Family:    Intro = Pick(T.IntroFamily, Random); break;
		case EDAMemorySource::Rumour:
			// A rumour that came straight from a known neighbour is credited to them; older hearsay is just "folk say".
			Intro = (Memory.Hops <= 1 && Memory.ToldBy.IsValid()) ? Pick(T.IntroToldBy, Random) : Pick(T.IntroRumour, Random);
			break;
		}

		FString Text = Capitalize(Intro.IsEmpty() ? FString() : FDADialogueBuilder::Render(Intro, Tokens));
		Text += Capitalize(FDADialogueBuilder::Render(Pick(BodyFor(T, Memory.Fact.Kind), Random), Tokens));
		if (Memory.bKnowsSeverity && IsBadKind(Memory.Fact.Kind))
		{
			if (Memory.Fact.Severity < 0.7f)
			{
				Text += T.SeverityLow;
			}
			else if (Memory.Fact.Severity > 2.5f)
			{
				Text += T.SeverityHigh;
			}
		}
		if (!Memory.IsFirstHand() && Memory.Confidence < 0.4f)
		{
			Text += T.Unsure;
		}
		return Text;
	}
}

void FDADialogueBuilder::Build(const FDADialogueContext& Context, const FDADialogueTemplates& T, FDADialogueResult& Out)
{
	Out = FDADialogueResult();
	const FDANpcRecord* Npc = Context.Sim.FindNpc(Context.Npc);
	if (!Npc || !Npc->IsAlive())
	{
		return;
	}
	Out.NpcName = Npc->DisplayName.IsEmpty() ? TEXT("A local") : Npc->DisplayName;
	Out.Npc = Npc->Id;

	FDASimRandom Random(FDASimRandom::Seed(Context.Seed, static_cast<uint64>(Npc->Id.Value), static_cast<uint64>(Context.Listener.Id)));
	auto AddLine = [&Out](EDADialogueTopic Topic, FString Text, int64 FactId = 0)
	{
		FDADialogueLine Line;
		Line.Topic = Topic;
		Line.Text = MoveTemp(Text);
		Line.FactId = FactId;
		Out.Lines.Add(MoveTemp(Line));
	};

	// 1. Greeting by the time of day.
	const double Hour = FMath::Fmod(Context.Sim.GetSimTimeSeconds() / 3600.0, 24.0);
	const bool bNight = Hour < 6.0 || Hour >= 21.0;
	AddLine(EDADialogueTopic::Greeting, Pick(bNight ? T.GreetingNight : T.GreetingDay, Random));

	// On the road with the listener there is one thing on their mind.
	if (Context.EscortTalk != EDAEscortTalk::None)
	{
		const FString Words = Pick(Context.EscortTalk == EDAEscortTalk::SettingOff ? T.EscortSettingOff : T.EscortOnTheRoad, Random);
		if (!Words.IsEmpty())
		{
			AddLine(EDADialogueTopic::Greeting, Words);
		}
		return;
	}

	// 2. What they believe about the listener themselves: the most salient accusation, the most salient thanks.
	const FDANpcMemory* Accuse = nullptr;
	const FDANpcMemory* Thank = nullptr;
	const FDANpcMemory* LockedUpMemory = nullptr;
	const FDANpcMemory* Reproach = nullptr;
	for (const FDANpcMemory& Memory : Npc->Memories)
	{
		if (!Memory.BelievesActor(Context.Listener))
		{
			continue;
		}
		const bool bRecord = Memory.Fact.Kind == EDAFactKind::Jailed || Memory.Fact.Kind == EDAFactKind::Imprisoned;
		if (bRecord)
		{
			// Prison outranks the cells: it says more about who they are.
			if (!LockedUpMemory || (Memory.Fact.Kind == EDAFactKind::Imprisoned && LockedUpMemory->Fact.Kind != EDAFactKind::Imprisoned)
				|| (Memory.Fact.Kind == LockedUpMemory->Fact.Kind && Rank(Memory) > Rank(*LockedUpMemory)))
			{
				LockedUpMemory = &Memory;
			}
			continue;
		}
		if (Memory.Fact.Kind == EDAFactKind::Abandoned || Memory.Fact.Kind == EDAFactKind::Profiteered)
		{
			// Gouging the hungry outranks walking past them.
			if (!Reproach || (Memory.Fact.Kind == EDAFactKind::Profiteered && Reproach->Fact.Kind != EDAFactKind::Profiteered)
				|| (Memory.Fact.Kind == Reproach->Fact.Kind && Rank(Memory) > Rank(*Reproach)))
			{
				Reproach = &Memory;
			}
			continue;
		}
		const FDANpcMemory*& Slot = IsBadKind(Memory.Fact.Kind) ? Accuse : Thank;
		if (Memory.Fact.Kind == EDAFactKind::Helped || IsBadKind(Memory.Fact.Kind))
		{
			if (!Slot || Rank(Memory) > Rank(*Slot))
			{
				Slot = &Memory;
			}
		}
	}
	TSet<int64> Told;
	auto SayAboutListener = [&](const FDANpcMemory& Memory, EDADialogueTopic Topic, const TArray<FString>& Options)
	{
		AddLine(Topic, Capitalize(Render(Pick(Options, Random), MemoryTokens(Context, *Npc, Memory))), Memory.Fact.FactId);
		Told.Add(Memory.Fact.FactId);
	};
	if (Accuse)
	{
		const TArray<FString>& Options = Accuse->Fact.Kind == EDAFactKind::Killed ? T.AccuseKilled
			: Accuse->Fact.Kind == EDAFactKind::Assaulted ? T.AccuseAssaulted : T.AccuseRobbed;
		SayAboutListener(*Accuse, EDADialogueTopic::Accusation, Options);
	}
	else if (Reproach)
	{
		// Nothing worse believed of them: the village remembers how they treated it in its trouble.
		SayAboutListener(*Reproach, EDADialogueTopic::Accusation, Reproach->Fact.Kind == EDAFactKind::Profiteered ? T.ReproachProfiteered : T.ReproachAbandoned);
	}
	else if (LockedUpMemory)
	{
		// Nothing worse believed of them: the NPC still knows they were locked up.
		SayAboutListener(*LockedUpMemory, EDADialogueTopic::Accusation, LockedUpMemory->Fact.Kind == EDAFactKind::Imprisoned ? T.KnowsImprisoned : T.KnowsJailed);
	}
	if (Thank)
	{
		SayAboutListener(*Thank, EDADialogueTopic::Thanks, T.ThanksHelped);
	}

	// 3. Their most pressing need, if any.
	const float Hunger = Npc->Needs.Hunger, Rest = Npc->Needs.Rest, Safety = Npc->Needs.Safety;
	const float Lowest = FMath::Min3(Hunger, Rest, Safety);
	if (Lowest < 0.4f)
	{
		AddLine(EDADialogueTopic::Need, Pick(Lowest == Hunger ? T.Hungry : (Lowest == Safety ? T.Afraid : T.Tired), Random));
	}

	// 4. The stories that matter most to them right now, best remembered first.
	TArray<const FDANpcMemory*> Ranked;
	for (const FDANpcMemory& Memory : Npc->Memories)
	{
		if (!Told.Contains(Memory.Fact.FactId))
		{
			Ranked.Add(&Memory);
		}
	}
	Ranked.Sort([](const FDANpcMemory& A, const FDANpcMemory& B)
	{
		return Rank(A) != Rank(B) ? Rank(A) > Rank(B) : A.Fact.FactId < B.Fact.FactId;
	});
	for (int32 Index = 0; Index < Ranked.Num() && Index < Context.MaxMemoryLines; ++Index)
	{
		AddLine(EDADialogueTopic::Memory, SayMemory(Context, T, *Npc, *Ranked[Index], Random), Ranked[Index]->Fact.FactId);
	}
	if (Ranked.Num() < Context.MaxMemoryLines && Context.MaxMemoryLines > 0)
	{
		if (!Context.ChronicleLines.IsEmpty())
		{
			AddLine(EDADialogueTopic::Memory, Pick(Context.ChronicleLines, Random));
		}
		else
		{
			const FString WorldRumour = FDAQuestPremiseCatalog::Get().PickRumourForFaction(Npc->FactionId, GetTypeHash(Npc->Id));
			if (!WorldRumour.IsEmpty())
			{
				AddLine(EDADialogueTopic::Memory, WorldRumour);
			}
		}
		if (Ranked.Num() + 1 < Context.MaxMemoryLines && !Npc->HomeRegion.IsNone() && !Npc->FactionId.IsNone())
		{
			const FString RegionLabel = RegionText(Npc->HomeRegion);
			const FString FactionLabel = FDAWorldNames::Get().FactionName(Npc->FactionId);
			AddLine(EDADialogueTopic::Memory, FString::Printf(TEXT("In %s, folk still look to %s when trouble rises on the road."), *RegionLabel, *FactionLabel));
		}
	}

	// 5. Anything they want done.
	for (const FDAQuest& Quest : Context.Offers)
	{
		TMap<FString, FString> Tokens;
		Tokens.Add(TEXT("Region"), RegionText(Quest.Region));
		Tokens.Add(TEXT("Reward"), FString::Printf(TEXT("%lld"), Quest.RewardCoins));
		const TArray<FString>* Ask = &T.AskHunt;
		if (Quest.Kind == EDAQuestKind::Escort)
		{
			Ask = Quest.Reason == EDAQuestReason::Refuge ? &T.AskEscortRefuge : &T.AskEscortVisit;
			Tokens.Add(TEXT("Kin"), PersonText(Context, FDAPersonRef::FromNpc(Quest.DestinationNpc), true));
			Tokens.Add(TEXT("Destination"), RegionText(Quest.DestinationRegion));
		}
		else if (Quest.Kind == EDAQuestKind::Deliver)
		{
			Ask = &T.AskDeliver;
			Tokens.Add(TEXT("Count"), FString::FromInt(Quest.ItemCount));
			Tokens.Add(TEXT("Item"), Context.ItemName ? Context.ItemName(Quest.ItemId) : Quest.ItemId.ToString());
		}
		else
		{
			TArray<FString> Names;
			for (const FName Enemy : Quest.TargetEnemyIds)
			{
				Names.Add(Context.EnemyName ? Context.EnemyName(Enemy) : Enemy.ToString());
			}
			Tokens.Add(TEXT("Count"), FString::FromInt(Quest.KillsRequired));
			Tokens.Add(TEXT("Enemies"), FString::Join(Names, TEXT(", ")));
		}
		AddLine(EDADialogueTopic::Quest, Capitalize(Render(Pick(*Ask, Random), Tokens)), Quest.SourceFactId);
		Out.OfferedQuestIds.Add(Quest.QuestId);
	}
}

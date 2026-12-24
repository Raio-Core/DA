// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Guide/DAUIGuideText.h"

#include "DADialogue.h"
#include "DAUIMapLogic.h"
#include "DAUIUserPrefs.h"

#define LOCTEXT_NAMESPACE "DAUIGuide"

FText DAUIGuideText::StepTitle(EDAGuideStep Step)
{
	switch (Step)
	{
	case EDAGuideStep::Homeland:   return LOCTEXT("HomelandTitle", "Choose your homeland");
	case EDAGuideStep::SetOut:     return LOCTEXT("SetOutTitle", "Set out");
	case EDAGuideStep::Shopkeeper: return LOCTEXT("ShopkeeperTitle", "Meet a shopkeeper");
	case EDAGuideStep::Gather:     return LOCTEXT("GatherTitle", "Gather something");
	case EDAGuideStep::Craft:      return LOCTEXT("CraftTitle", "Make something");
	case EDAGuideStep::Job:        return LOCTEXT("JobTitle", "Take a job");
	default:                       return FText::GetEmpty();
	}
}

FText DAUIGuideText::StepHint(EDAGuideStep Step, bool bHasPointer)
{
	switch (Step)
	{
	case EDAGuideStep::Homeland:   return LOCTEXT("HomelandHint", "Where you grew up gives you a head start in two skills.");
	case EDAGuideStep::SetOut:
		return bHasPointer ? LOCTEXT("SetOutHint", "There is a town nearby. Follow the road.") : LOCTEXT("SetOutHintHere", "Step outside and look around.");
	case EDAGuideStep::Shopkeeper: return LOCTEXT("ShopkeeperHint", "See what they sell, and what they pay for.");
	case EDAGuideStep::Gather:     return LOCTEXT("GatherHint", "Fell a tree with your axe, or pick herbs by hand.");
	case EDAGuideStep::Craft:      return LOCTEXT("CraftHint", "A workbench saws one log into planks.");
	case EDAGuideStep::Job:        return LOCTEXT("JobHint", "Read a job board, or ask people what they need.");
	default:                       return FText::GetEmpty();
	}
}

FText DAUIGuideText::Way(const FVector& From, const FVector& To)
{
	const double Metres = FVector::Dist2D(From, To) / 100.0;
	if (Metres < 15.0)
	{
		return LOCTEXT("CloseBy", "close by");
	}
	const FText Directions[] = {
		LOCTEXT("North", "north"), LOCTEXT("NorthEast", "north-east"), LOCTEXT("East", "east"), LOCTEXT("SouthEast", "south-east"),
		LOCTEXT("South", "south"), LOCTEXT("SouthWest", "south-west"), LOCTEXT("West", "west"), LOCTEXT("NorthWest", "north-west"),
	};
	// World +X is north and +Y is east, as on the map.
	const float Heading = DAUIMapLogic::HeadingDegrees(static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(To.Y - From.Y, To.X - From.X))));
	const int32 Direction = FMath::FloorToInt((Heading + 22.5f) / 45.f) % 8;
	const int32 Paces = FMath::RoundToInt(Metres / 10.0) * 10;
	return FText::Format(LOCTEXT("Way", "about {0} paces {1}"), FText::AsNumber(Paces), Directions[Direction]);
}

FText DAUIGuideText::NpcLine(EDAGuideStep Step, int32 Variant)
{
	const int32 Pick = FMath::Abs(Variant % 3);
	switch (Step)
	{
	case EDAGuideStep::Shopkeeper:
	{
		const FText Lines[] = {
			LOCTEXT("NpcShop0", "New here? Learn who buys and who sells before your purse is empty."),
			LOCTEXT("NpcShop1", "A trader will tell you what things are worth in this town."),
			LOCTEXT("NpcShop2", "If you've coin to spend, our shopkeepers won't turn you away."),
		};
		return Lines[Pick];
	}
	case EDAGuideStep::Gather:
	{
		const FText Lines[] = {
			LOCTEXT("NpcGather0", "That axe isn't for show. There's always a want for timber."),
			LOCTEXT("NpcGather1", "Herbs grow wild and cost you nothing but a bent back."),
			LOCTEXT("NpcGather2", "Nobody goes hungry who can fell a tree and sell the logs."),
		};
		return Lines[Pick];
	}
	case EDAGuideStep::Craft:
	{
		const FText Lines[] = {
			LOCTEXT("NpcCraft0", "Planks fetch more than logs. Any workbench will do for the sawing."),
			LOCTEXT("NpcCraft1", "Got timber? Use the workbench, nobody minds."),
			LOCTEXT("NpcCraft2", "Everything worth owning here was made by somebody's hands. Try yours."),
		};
		return Lines[Pick];
	}
	case EDAGuideStep::Job:
	{
		const FText Lines[] = {
			LOCTEXT("NpcJob0", "Looking for work? Folk pin what they need to the job board."),
			LOCTEXT("NpcJob1", "Read the board before you take to the road. Somebody always needs something."),
			LOCTEXT("NpcJob2", "Do a job for someone here and they'll remember your face."),
		};
		return Lines[Pick];
	}
	default:
		return FText::GetEmpty();
	}
}

FText DAUIGuideText::NpcLineWithWay(EDAGuideStep Step, int32 Variant, const FText& Where)
{
	const FText Line = NpcLine(Step, Variant);
	return Line.IsEmpty() || Where.IsEmpty() ? Line : FText::Format(LOCTEXT("NpcWay", "{0} Look {1}."), Line, Where);
}

FText DAUIGuideText::WithKeys(const FText& Text)
{
	const UDAUIUserPrefs& Prefs = UDAUIUserPrefs::Get();
	FFormatNamedArguments Keys;
	for (int32 Index = 0; Index < static_cast<int32>(EDAUIHotkey::Count); ++Index)
	{
		Keys.Add(StaticEnum<EDAUIHotkey>()->GetNameStringByValue(Index), Prefs.GetHotkey(static_cast<EDAUIHotkey>(Index)).GetDisplayName());
	}
	return FText::Format(Text, Keys);
}

bool DAUIGuideText::WouldHelp(EDANpcGreeting Greeting)
{
	return Greeting == EDANpcGreeting::Nod || Greeting == EDANpcGreeting::Friendly || Greeting == EDANpcGreeting::Warm;
}

void DAUIGuideText::AddHint(FDADialogueResult& Dialogue, const FText& Hint)
{
	const bool bAccused = Dialogue.Lines.ContainsByPredicate([](const FDADialogueLine& Line) { return Line.Topic == EDADialogueTopic::Accusation; });
	if (Hint.IsEmpty() || bAccused || Dialogue.Lines.IsEmpty())
	{
		return;
	}
	FDADialogueLine Line;
	Line.Topic = EDADialogueTopic::Greeting;
	Line.Text = Hint.ToString();
	Dialogue.Lines.Insert(MoveTemp(Line), 1);
}

#undef LOCTEXT_NAMESPACE

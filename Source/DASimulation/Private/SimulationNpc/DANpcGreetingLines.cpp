// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// The words NPCs greet players with. Only the kind and line number cross the network; each client looks the words up
// here, so they can be translated. Three lines per spoken kind (FDANpcGreetingRules::NumLines must match).

#include "SimulationNpc/DANpcGreeting.h"

#define LOCTEXT_NAMESPACE "DANpcGreeting"

FText FDANpcGreetingRules::GetLine(EDANpcGreeting Kind, uint8 Line)
{
	if (Line >= NumLines(Kind))
	{
		return FText::GetEmpty();
	}
	switch (Kind)
	{
	case EDANpcGreeting::Friendly:
	{
		const FText Lines[] = {
			LOCTEXT("Friendly0", "Good day to you."),
			LOCTEXT("Friendly1", "Safe roads, traveller."),
			LOCTEXT("Friendly2", "Well met."),
		};
		return Lines[Line];
	}
	case EDANpcGreeting::Warm:
	{
		const FText Lines[] = {
			LOCTEXT("Warm0", "Ah, good to see you again."),
			LOCTEXT("Warm1", "There's a friendly face."),
			LOCTEXT("Warm2", "Back again? Welcome."),
		};
		return Lines[Line];
	}
	case EDANpcGreeting::Grateful:
	{
		const FText Lines[] = {
			LOCTEXT("Grateful0", "I haven't forgotten what you did for us."),
			LOCTEXT("Grateful1", "You'll always have a friend here."),
			LOCTEXT("Grateful2", "Bless you. Truly."),
		};
		return Lines[Line];
	}
	case EDANpcGreeting::Weary:
	{
		const FText Lines[] = {
			LOCTEXT("Weary0", "Long day... long week."),
			LOCTEXT("Weary1", "Can barely keep my eyes open."),
			LOCTEXT("Weary2", "Mm. Evening. Or is it morning."),
		};
		return Lines[Line];
	}
	case EDANpcGreeting::Hungry:
	{
		const FText Lines[] = {
			LOCTEXT("Hungry0", "Wouldn't have a crust to spare?"),
			LOCTEXT("Hungry1", "Haven't eaten since yesterday."),
			LOCTEXT("Hungry2", "Bread's dear this season."),
		};
		return Lines[Line];
	}
	case EDANpcGreeting::Grieving:
	{
		const FText Lines[] = {
			LOCTEXT("Grieving0", "Forgive me. We buried one of ours."),
			LOCTEXT("Grieving1", "Not today, friend. Not today."),
			LOCTEXT("Grieving2", "The house is too quiet now."),
		};
		return Lines[Line];
	}
	case EDANpcGreeting::Wary:
	{
		const FText Lines[] = {
			LOCTEXT("Wary0", "I've heard talk about you."),
			LOCTEXT("Wary1", "Keep your hands where I can see them."),
			LOCTEXT("Wary2", "Move along."),
		};
		return Lines[Line];
	}
	case EDANpcGreeting::Fearful:
	{
		const FText Lines[] = {
			LOCTEXT("Fearful0", "Please, I want no trouble."),
			LOCTEXT("Fearful1", "Stay back..."),
			LOCTEXT("Fearful2", "Gods keep me."),
		};
		return Lines[Line];
	}
	case EDANpcGreeting::Hostile:
	{
		const FText Lines[] = {
			LOCTEXT("Hostile0", "You've got some nerve showing your face here."),
			LOCTEXT("Hostile1", "I know what you did."),
			LOCTEXT("Hostile2", "Get out of my sight."),
		};
		return Lines[Line];
	}
	case EDANpcGreeting::Watchful:
	{
		const FText Lines[] = {
			LOCTEXT("Watchful0", "I know you. Hands off my things."),
			LOCTEXT("Watchful1", "I'm counting my coin while you're here."),
			LOCTEXT("Watchful2", "Thief. I've got my eye on you."),
		};
		return Lines[Line];
	}
	case EDANpcGreeting::Released:
	{
		const FText Lines[] = {
			LOCTEXT("Released0", "Out already? Keep your nose clean."),
			LOCTEXT("Released1", "Did your time, did you? We'll see."),
			LOCTEXT("Released2", "Back from behind bars. Mind yourself here."),
		};
		return Lines[Line];
	}
	case EDANpcGreeting::Shunning:
	{
		const FText Lines[] = {
			LOCTEXT("Shunning0", "They turn away. They won't speak to a killer."),
			LOCTEXT("Shunning1", "Not a word for you. Not after what you did."),
			LOCTEXT("Shunning2", "Go. I'll have no dealings with a murderer."),
		};
		return Lines[Line];
	}
	default:
		return FText::GetEmpty();
	}
}

#undef LOCTEXT_NAMESPACE

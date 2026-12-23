// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Guide/DAGuideLogic.h"
#include "SimulationNpc/DANpcGreeting.h"

struct FDADialogueResult;

/** Every word of the first-hour guide, and when it is said. Pure functions, for tests. */
namespace DAUIGuideText
{
	/** The tracker's two lines for a step. Empty for Count. */
	DAUI_API FText StepTitle(EDAGuideStep Step);
	DAUI_API FText StepHint(EDAGuideStep Step, bool bHasPointer);

	/** Which way To lies from From, in words: "close by", or "about 120 paces north-east". A pace is a metre. */
	DAUI_API FText Way(const FVector& From, const FVector& To);

	/** What a townsperson says to point a newcomer at Step. Variant picks between wordings. Empty if they have nothing to say. */
	DAUI_API FText NpcLine(EDAGuideStep Step, int32 Variant);

	/** NpcLine, and which way to look when Where is not empty. */
	DAUI_API FText NpcLineWithWay(EDAGuideStep Step, int32 Variant, const FText& Where);

	/** Text with {Interact}, {Map} and the other EDAUIHotkey names replaced by the keys the player has bound. */
	DAUI_API FText WithKeys(const FText& Text);

	/** Only someone in the mood to help gives directions: not the grieving, hungry, wary or hostile. */
	DAUI_API bool WouldHelp(EDANpcGreeting Greeting);

	/** Adds Hint after the greeting. Someone who accuses the player of something helps them with nothing. */
	DAUI_API void AddHint(FDADialogueResult& Dialogue, const FText& Hint);
}

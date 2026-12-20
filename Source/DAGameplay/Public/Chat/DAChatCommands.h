// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Chat/DAChatTypes.h"
#include "DAChatCommands.generated.h"

/** What one typed line asks for. */
enum class EDAChatLineKind : uint8
{
	/** Blank line: do nothing. */
	Nothing,
	/** Send Text on Channel (Target is the whisper target). */
	Send,
	/** Make Channel (and Target, for whispers) the default for lines with no prefix. */
	SetChannel,
	Ignore,
	Unignore,
	ListIgnored,
	Help,
	/** A slash command chat doesn't know. Command is lower case without the slash; Args is the rest. */
	Unhandled,
	/** A chat command used wrongly. Error says why. */
	Invalid,
};

/** The parsed form of one line typed into the chat box. */
struct DAGAMEPLAY_API FDAChatParsedLine
{
	EDAChatLineKind Kind = EDAChatLineKind::Nothing;
	EDAChatChannel Channel = EDAChatChannel::Nearby;
	FString Text;
	FString Target;
	FString Command;
	FString Args;
	FText Error;
};

/** Which messages a chat box tab shows. */
UENUM(BlueprintType)
enum class EDAChatTab : uint8
{
	All,
	Nearby,
	Region,
	Guild,
	Party,
	Whisper,
};

/**
 * Pure helpers for the chat box: reading slash commands, picking what a tab shows and formatting a line.
 * Client side only in practice; nothing here is trusted by the server.
 *
 * Commands (case-insensitive):
 *   /s /say /n       nearby        /rg /region /z /zone   region
 *   /g /guild        guild         /p /party              party
 *   /w /whisper /t /tell <name> <text>   whisper (quote names with spaces: /w "Ada Wren" hi)
 *   /r /reply <text>  whisper the last person who whispered you
 *   /ignore <name>   /unignore <name>   /ignore (alone) lists who you ignore
 *   /help /?         list these
 *   //text           sends "/text" literally on the default channel
 * A channel command with no text ("/g") makes that channel the default.
 */
namespace DAChatCommands
{
	/**
	 * Reads one line. DefaultChannel and DefaultTarget are what a line with no prefix goes to; LastWhisperFrom is
	 * who /r answers.
	 */
	DAGAMEPLAY_API FDAChatParsedLine ParseLine(const FString& Line, EDAChatChannel DefaultChannel, const FString& DefaultTarget,
		const FString& LastWhisperFrom);

	/** True when a message on Channel belongs in Tab. System lines show everywhere; whispers in All and Whisper. */
	DAGAMEPLAY_API bool ShowsInTab(EDAChatChannel Channel, EDAChatTab Tab);

	/** The channel a line typed in Tab goes to by default. All and Nearby use nearby. */
	DAGAMEPLAY_API EDAChatChannel DefaultChannelForTab(EDAChatTab Tab);

	/** Short prefix shown in front of a line, such as "[Guild]". */
	DAGAMEPLAY_API FString ChannelLabel(EDAChatChannel Channel);

	/** One line as the chat box shows it: "[Guild] Ada: hello", "[From Ada] hi", "[To Ada] hi", "[System] text". */
	DAGAMEPLAY_API FString FormatChatLine(const FDAChatMessage& Message);

	/** Player-facing words for a refused line. */
	DAGAMEPLAY_API FText DescribeResult(EDAChatResult Result);

	/** The /help text, one command per line. */
	DAGAMEPLAY_API TArray<FString> HelpLines();
}

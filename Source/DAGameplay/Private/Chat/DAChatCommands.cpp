// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Chat/DAChatCommands.h"

#define LOCTEXT_NAMESPACE "DAChat"

namespace DAChatCommandsPrivate
{
	bool IsSpace(TCHAR Char)
	{
		return Char == TEXT(' ') || Char == TEXT('\t');
	}

	int32 SkipSpaces(const FString& In, int32 Index)
	{
		while (Index < In.Len() && IsSpace(In[Index]))
		{
			++Index;
		}
		return Index;
	}

	/**
	 * Splits In into its first word and the rest. With bAllowQuotes, a first word that starts with a double quote
	 * runs to the closing quote (or the end), so names with spaces work.
	 */
	void SplitFirst(const FString& In, bool bAllowQuotes, FString& OutWord, FString& OutRest)
	{
		OutWord.Reset();
		OutRest.Reset();
		int32 Index = SkipSpaces(In, 0);
		if (Index >= In.Len())
		{
			return;
		}
		int32 End = Index;
		if (bAllowQuotes && In[Index] == TEXT('"'))
		{
			++Index;
			End = Index;
			while (End < In.Len() && In[End] != TEXT('"'))
			{
				++End;
			}
			OutWord = In.Mid(Index, End - Index);
			End = FMath::Min(End + 1, In.Len());
		}
		else
		{
			while (End < In.Len() && !IsSpace(In[End]))
			{
				++End;
			}
			OutWord = In.Mid(Index, End - Index);
		}
		OutRest = In.Mid(SkipSpaces(In, End));
	}

	/** A whole-argument name: the quoted part if quoted, otherwise everything. */
	FString NameArgument(const FString& Rest)
	{
		const FString Trimmed = Rest.TrimStartAndEnd();
		if (Trimmed.Len() > 0 && Trimmed[0] == TEXT('"'))
		{
			FString Word, Ignored;
			SplitFirst(Trimmed, true, Word, Ignored);
			return Word.TrimStartAndEnd();
		}
		return Trimmed;
	}

	bool IsAny(const FString& Command, std::initializer_list<const TCHAR*> Names)
	{
		for (const TCHAR* Name : Names)
		{
			if (Command.Equals(FString(Name), ESearchCase::IgnoreCase))
			{
				return true;
			}
		}
		return false;
	}

	FDAChatParsedLine Invalid(const FText& Error)
	{
		FDAChatParsedLine Out;
		Out.Kind = EDAChatLineKind::Invalid;
		Out.Error = Error;
		return Out;
	}

	FDAChatParsedLine ChannelLine(EDAChatChannel Channel, const FString& Text, const FString& Target)
	{
		FDAChatParsedLine Out;
		Out.Kind = Text.IsEmpty() ? EDAChatLineKind::SetChannel : EDAChatLineKind::Send;
		Out.Channel = Channel;
		Out.Text = Text;
		Out.Target = Target;
		return Out;
	}

	FDAChatParsedLine SendOnDefault(const FString& Text, EDAChatChannel DefaultChannel, const FString& DefaultTarget)
	{
		if (DefaultChannel == EDAChatChannel::Whisper && DefaultTarget.IsEmpty())
		{
			return Invalid(LOCTEXT("NoWhisperTarget", "No one to whisper. Type /w and a name."));
		}
		const EDAChatChannel Channel = DefaultChannel == EDAChatChannel::System ? EDAChatChannel::Nearby : DefaultChannel;
		FDAChatParsedLine Out;
		Out.Kind = EDAChatLineKind::Send;
		Out.Channel = Channel;
		Out.Text = Text;
		Out.Target = Channel == EDAChatChannel::Whisper ? DefaultTarget : FString();
		return Out;
	}
}

FDAChatParsedLine DAChatCommands::ParseLine(const FString& Line, EDAChatChannel DefaultChannel, const FString& DefaultTarget, const FString& LastWhisperFrom)
{
	using namespace DAChatCommandsPrivate;

	const FString Trimmed = Line.TrimStartAndEnd();
	if (Trimmed.IsEmpty())
	{
		return FDAChatParsedLine();
	}
	if (Trimmed[0] != TEXT('/'))
	{
		return SendOnDefault(Trimmed, DefaultChannel, DefaultTarget);
	}
	if (Trimmed.Len() > 1 && Trimmed[1] == TEXT('/'))
	{
		return SendOnDefault(Trimmed.Mid(1), DefaultChannel, DefaultTarget);
	}

	FString Command, Rest;
	SplitFirst(Trimmed.Mid(1), false, Command, Rest);
	Rest = Rest.TrimStartAndEnd();
	if (Command.IsEmpty())
	{
		return FDAChatParsedLine();
	}

	if (IsAny(Command, {TEXT("s"), TEXT("say"), TEXT("n"), TEXT("near"), TEXT("nearby")}))
	{
		return ChannelLine(EDAChatChannel::Nearby, Rest, FString());
	}
	if (IsAny(Command, {TEXT("rg"), TEXT("region"), TEXT("z"), TEXT("zone")}))
	{
		return ChannelLine(EDAChatChannel::Region, Rest, FString());
	}
	if (IsAny(Command, {TEXT("g"), TEXT("guild")}))
	{
		return ChannelLine(EDAChatChannel::Guild, Rest, FString());
	}
	if (IsAny(Command, {TEXT("p"), TEXT("party")}))
	{
		return ChannelLine(EDAChatChannel::Party, Rest, FString());
	}
	if (IsAny(Command, {TEXT("w"), TEXT("whisper"), TEXT("t"), TEXT("tell"), TEXT("msg")}))
	{
		FString Target, Text;
		SplitFirst(Rest, true, Target, Text);
		Target = Target.TrimStartAndEnd();
		if (Target.IsEmpty())
		{
			return Invalid(LOCTEXT("WhisperUsage", "Whisper who? Type /w name message."));
		}
		return ChannelLine(EDAChatChannel::Whisper, Text.TrimStartAndEnd(), Target);
	}
	if (IsAny(Command, {TEXT("r"), TEXT("reply")}))
	{
		if (LastWhisperFrom.IsEmpty())
		{
			return Invalid(LOCTEXT("NoReply", "No one has whispered you yet."));
		}
		return ChannelLine(EDAChatChannel::Whisper, Rest, LastWhisperFrom);
	}
	if (IsAny(Command, {TEXT("ignore")}))
	{
		FDAChatParsedLine Out;
		Out.Target = NameArgument(Rest);
		Out.Kind = Out.Target.IsEmpty() ? EDAChatLineKind::ListIgnored : EDAChatLineKind::Ignore;
		return Out;
	}
	if (IsAny(Command, {TEXT("unignore")}))
	{
		FDAChatParsedLine Out;
		Out.Target = NameArgument(Rest);
		if (Out.Target.IsEmpty())
		{
			return Invalid(LOCTEXT("UnignoreUsage", "Unignore who? Type /unignore name."));
		}
		Out.Kind = EDAChatLineKind::Unignore;
		return Out;
	}
	if (IsAny(Command, {TEXT("help"), TEXT("?")}))
	{
		FDAChatParsedLine Out;
		Out.Kind = EDAChatLineKind::Help;
		return Out;
	}

	FDAChatParsedLine Out;
	Out.Kind = EDAChatLineKind::Unhandled;
	Out.Command = Command.ToLower();
	Out.Args = Rest;
	return Out;
}

bool DAChatCommands::ShowsInTab(EDAChatChannel Channel, EDAChatTab Tab)
{
	if (Tab == EDAChatTab::All || Channel == EDAChatChannel::System)
	{
		return true;
	}
	switch (Tab)
	{
	case EDAChatTab::Nearby: return Channel == EDAChatChannel::Nearby;
	case EDAChatTab::Region: return Channel == EDAChatChannel::Region;
	case EDAChatTab::Guild: return Channel == EDAChatChannel::Guild;
	case EDAChatTab::Party: return Channel == EDAChatChannel::Party;
	case EDAChatTab::Whisper: return Channel == EDAChatChannel::Whisper;
	default: return false;
	}
}

EDAChatChannel DAChatCommands::DefaultChannelForTab(EDAChatTab Tab)
{
	switch (Tab)
	{
	case EDAChatTab::Region: return EDAChatChannel::Region;
	case EDAChatTab::Guild: return EDAChatChannel::Guild;
	case EDAChatTab::Party: return EDAChatChannel::Party;
	case EDAChatTab::Whisper: return EDAChatChannel::Whisper;
	default: return EDAChatChannel::Nearby;
	}
}

FString DAChatCommands::ChannelLabel(EDAChatChannel Channel)
{
	switch (Channel)
	{
	case EDAChatChannel::Nearby: return TEXT("[Nearby]");
	case EDAChatChannel::Region: return TEXT("[Region]");
	case EDAChatChannel::Guild: return TEXT("[Guild]");
	case EDAChatChannel::Party: return TEXT("[Party]");
	case EDAChatChannel::Whisper: return TEXT("[Whisper]");
	default: return TEXT("[System]");
	}
}

FString DAChatCommands::FormatChatLine(const FDAChatMessage& Message)
{
	if (Message.Channel == EDAChatChannel::Whisper)
	{
		return Message.bOutgoing ? FString::Printf(TEXT("[To %s] %s"), *Message.TargetName, *Message.Text)
								 : FString::Printf(TEXT("[From %s] %s"), *Message.SenderName, *Message.Text);
	}
	if (Message.Channel == EDAChatChannel::System || Message.SenderName.IsEmpty())
	{
		return FString::Printf(TEXT("%s %s"), *ChannelLabel(Message.Channel), *Message.Text);
	}
	return FString::Printf(TEXT("%s %s: %s"), *ChannelLabel(Message.Channel), *Message.SenderName, *Message.Text);
}

FText DAChatCommands::DescribeResult(EDAChatResult Result)
{
	switch (Result)
	{
	case EDAChatResult::Ok: return FText::GetEmpty();
	case EDAChatResult::Empty: return LOCTEXT("Empty", "There was nothing to send.");
	case EDAChatResult::TooLong: return LOCTEXT("TooLong", "That message is too long.");
	case EDAChatResult::RateLimited: return LOCTEXT("RateLimited", "You're sending messages too fast. Wait a moment.");
	case EDAChatResult::Repeated: return LOCTEXT("Repeated", "You just said that.");
	case EDAChatResult::Muted: return LOCTEXT("Muted", "You can't chat right now: a moderator muted you.");
	case EDAChatResult::NotInWorld: return LOCTEXT("NotInWorld", "Nearby chat needs you to be in the world.");
	case EDAChatResult::NoRegion: return LOCTEXT("NoRegion", "You aren't in a region right now.");
	case EDAChatResult::NotInGuild: return LOCTEXT("NotInGuild", "You aren't in a guild.");
	case EDAChatResult::NotInParty: return LOCTEXT("NotInParty", "You aren't in a party.");
	case EDAChatResult::NoTarget: return LOCTEXT("NoTarget", "No one online has that name.");
	case EDAChatResult::CannotTargetSelf: return LOCTEXT("Self", "You can't do that to yourself.");
	case EDAChatResult::ChannelNotSendable: return LOCTEXT("NotSendable", "You can't send on that channel.");
	case EDAChatResult::IgnoreListFull: return LOCTEXT("IgnoreFull", "Your ignore list is full.");
	case EDAChatResult::AlreadyIgnored: return LOCTEXT("AlreadyIgnored", "You already ignore that player.");
	case EDAChatResult::NotIgnored: return LOCTEXT("NotIgnored", "You don't ignore anyone by that name.");
	default: return LOCTEXT("ServerError", "Chat isn't available right now.");
	}
}

TArray<FString> DAChatCommands::HelpLines()
{
	return {
		TEXT("/s text: nearby"),
		TEXT("/rg text: your region"),
		TEXT("/g text: your guild"),
		TEXT("/p text: your party"),
		TEXT("/w name text: whisper (quote names with spaces)"),
		TEXT("/r text: reply to the last whisper"),
		TEXT("/dowse: hold out a dowsing rod for what lies under the ground"),
		TEXT("/ignore name, /unignore name, /ignore to list"),
		TEXT("A channel command alone, like /g, makes it the default."),
	};
}

#undef LOCTEXT_NAMESPACE

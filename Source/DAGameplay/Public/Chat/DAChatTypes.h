// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Infamy/DAInfamyTypes.h"
#include "DAChatTypes.generated.h"

/** Where a chat line goes. The server decides who is in each one; a client only says which it wants. */
UENUM(BlueprintType)
enum class EDAChatChannel : uint8
{
	/** Everyone whose body is within the nearby radius of the speaker. */
	Nearby,
	/** Everyone standing in the same market region as the speaker. */
	Region,
	/** The speaker's guild, wherever its members are. */
	Guild,
	/** The speaker's party. Needs the party system's resolver (UDAChatSubsystem::SetPartyResolver). */
	Party,
	/** One named player. */
	Whisper,
	/** Server notices. Players can't send on it. */
	System,
};

/** The server's answer to a chat request. Only failures are sent back to the client. */
UENUM(BlueprintType)
enum class EDAChatResult : uint8
{
	Ok,
	/** Nothing left after cleaning (only spaces or control characters). */
	Empty,
	/** Longer than the message limit. Lines are refused, not cut, so nobody sends half a sentence. */
	TooLong,
	/** Sending too fast. */
	RateLimited,
	/** The same line on the same channel again within the repeat window. */
	Repeated,
	/** A moderator muted this player. */
	Muted,
	/** Nearby chat needs a body in the world. */
	NotInWorld,
	/** Region chat outside every market region. */
	NoRegion,
	NotInGuild,
	NotInParty,
	/** Whisper or ignore: no online player has that name (or more than one does). */
	NoTarget,
	CannotTargetSelf,
	/** System chat, or a channel value the server doesn't know. */
	ChannelNotSendable,
	IgnoreListFull,
	AlreadyIgnored,
	NotIgnored,
	ServerError,
};

/** One chat line as a client receives it. Carries display names only, never player ids. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAChatMessage
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Chat")
	EDAChatChannel Channel = EDAChatChannel::System;

	/** The name the server knows the speaker by. Empty for system lines. */
	UPROPERTY(BlueprintReadOnly, Category = "Chat")
	FString SenderName;

	/** Cleaned by the server: no control characters, single spaces, within the length limit. */
	UPROPERTY(BlueprintReadOnly, Category = "Chat")
	FString Text;

	/** Whisper echo only: who the whisper went to. */
	UPROPERTY(BlueprintReadOnly, Category = "Chat")
	FString TargetName;

	/** True on the copy of a whisper shown to the person who sent it. */
	UPROPERTY(BlueprintReadOnly, Category = "Chat")
	bool bOutgoing = false;

	/** UTC unix seconds, server clock. */
	UPROPERTY(BlueprintReadOnly, Category = "Chat")
	int64 SentAt = 0;

	bool operator==(const FDAChatMessage& Other) const
	{
		return Channel == Other.Channel && SenderName == Other.SenderName && Text == Other.Text && TargetName == Other.TargetName
			&& bOutgoing == Other.bOutgoing && SentAt == Other.SentAt;
	}
};

/** Chat tuning. The server copies these from config (UDAChatSubsystem); the defaults are the shipped values. */
struct DAGAMEPLAY_API FDAChatRules
{
	/** Characters allowed in one line after cleaning. */
	int32 MaxMessageLength = 200;
	/** Anything longer than this is refused before it is even looked at. */
	int32 MaxRawLength = 1024;
	/** Longest name accepted for a whisper or ignore target. */
	int32 MaxNameLength = 64;
	/** Nearby chat reach, in Unreal units (cm). */
	float NearbyRadius = 2500.f;
	/** Lines a player may send in a burst. */
	float BurstSize = 5.f;
	/** Lines per second the burst refills at. 0.5 is one line every two seconds once the burst is spent. */
	float RefillPerSecond = 0.5f;
	/** The same text on the same channel within this many seconds is refused. 0 turns the check off. */
	double RepeatWindowSeconds = 10.0;
	/** Players one person can ignore. */
	int32 MaxIgnored = 100;
};

/** What the router needs to know about one online player. Built by the server from its own state, never from a client. */
struct DAGAMEPLAY_API FDAChatParticipant
{
	FDAPlayerKey Key;
	FString DisplayName;
	/** False when the player has no body (dead and not respawned, spectating, loading). */
	bool bHasLocation = false;
	FVector Location = FVector::ZeroVector;
	/** The market region they stand in, or None. */
	FName RegionId;
	/** 0 when in no guild. */
	int64 GuildId = 0;
	/** 0 when in no party. */
	int64 PartyId = 0;
};

/** One entry on a player's ignore list. The name is kept so they can unignore someone who is offline. */
struct DAGAMEPLAY_API FDAChatIgnoreEntry
{
	FDAPlayerKey Key;
	FString Name;
};

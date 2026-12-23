// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Chat/DAChatTypes.h"

/** What routing one line produced. Recipients get Message; the sender of a whisper also gets Echo. */
struct DAGAMEPLAY_API FDAChatOutcome
{
	EDAChatResult Result = EDAChatResult::ServerError;
	FDAChatMessage Message;
	TArray<FDAPlayerKey> Recipients;
	bool bHasEcho = false;
	FDAChatMessage Echo;
};

/**
 * Chat as plain data with pure rules: cleaning text, per-player rate limits, repeat blocking, moderator mutes,
 * ignore lists and who hears each line. No world, actor or network here; UDAChatSubsystem gathers the online
 * players from its own replicated state and delivers what Route returns.
 *
 * The sender is always the server's own participant record for the connection. A client names a channel, some
 * text and (for whispers) a target name; membership of a guild, party or region is read from the server's state,
 * so a client can't talk into a group it isn't in.
 *
 * Ignoring is one-way and silent: a player who is ignored is never told. Their lines (whispers included) simply
 * don't reach the person ignoring them, and they still see their own echo.
 */
struct DAGAMEPLAY_API FDAChatRouter
{
	FDAChatRules Rules;

	// ---- Pure helpers ----

	/** True for channels a player may send on (everything but System). */
	static bool CanPlayersSend(EDAChatChannel Channel);

	/**
	 * Cleans a line: control characters, zero-width and text-direction characters become spaces, runs of spaces
	 * collapse to one, and the ends are trimmed. Empty and too-long lines are refused (OutText is then empty).
	 */
	static EDAChatResult CleanText(const FString& Raw, const FDAChatRules& InRules, FString& OutText);

	/** Trims a whisper or ignore target name. False when it is empty or longer than the name limit. */
	static bool CleanName(const FString& Raw, const FDAChatRules& InRules, FString& OutName);

	/**
	 * The one online player called Name: an exact (case-sensitive) match wins, otherwise exactly one
	 * case-insensitive match. Null when nobody, or more than one player, matches.
	 */
	static const FDAChatParticipant* FindByName(TConstArrayView<FDAChatParticipant> Online, const FString& Name);

	// ---- Routing ----

	/**
	 * Checks and routes one line from Sender. Now is a steady clock in seconds (rate limits and repeats); UnixNow
	 * stamps the message. Every check that can fail runs before anything is recorded, except the rate limit, which
	 * spends a token for any attempt past the cheap checks so a client can't flood the server with bad lines.
	 */
	FDAChatOutcome Route(const FDAChatParticipant& Sender, EDAChatChannel Channel, const FString& RawText, const FString& WhisperTarget,
		TConstArrayView<FDAChatParticipant> Online, double Now, int64 UnixNow);

	/** A system line (no sender). Who gets it is the caller's choice. */
	static FDAChatMessage MakeSystemMessage(const FString& Text, int64 UnixNow);

	/** Spends one token from Player's bucket if one is there. Exposed for tests. */
	bool TryConsumeToken(const FDAPlayerKey& Player, double Now);

	/** Drops rate and repeat state that has fully recovered, so the maps don't grow forever. */
	void PruneIdle(double Now);

	// ---- Moderation ----

	/** Mutes Player until the steady clock reaches Until. */
	void Mute(const FDAPlayerKey& Player, double Until);
	void Unmute(const FDAPlayerKey& Player);
	bool IsMuted(const FDAPlayerKey& Player, double Now) const;

	// ---- Ignore lists ----

	EDAChatResult AddIgnore(const FDAPlayerKey& Owner, const FDAPlayerKey& Target, const FString& TargetName);
	/** Removes by name (case-insensitive), so offline players can be unignored. */
	EDAChatResult RemoveIgnoreByName(const FDAPlayerKey& Owner, const FString& TargetName);
	bool IsIgnoring(const FDAPlayerKey& Owner, const FDAPlayerKey& Target) const;
	/** Owner's list, oldest first. Empty when they ignore nobody. */
	TArray<FDAChatIgnoreEntry> GetIgnored(const FDAPlayerKey& Owner) const;
	/** Replaces Owner's list (used when a saved list is loaded). Cut to MaxIgnored. */
	void SetIgnored(const FDAPlayerKey& Owner, const TArray<FDAChatIgnoreEntry>& Entries);
	/** Every non-empty list, keyed by owner (for saving). */
	const TMap<FDAPlayerKey, TArray<FDAChatIgnoreEntry>>& GetAllIgnored() const { return Ignores; }
	/** Drops every list and applies Lists through SetIgnored (used when a saved world is loaded). */
	void ReplaceAllIgnored(const TMap<FDAPlayerKey, TArray<FDAChatIgnoreEntry>>& Lists);

private:
	struct FBucket
	{
		float Tokens = 0.f;
		double LastTime = 0.0;
	};
	struct FLastLine
	{
		EDAChatChannel Channel = EDAChatChannel::System;
		FString Text;
		double Time = 0.0;
	};

	TMap<FDAPlayerKey, FBucket> Buckets;
	TMap<FDAPlayerKey, FLastLine> LastLines;
	TMap<FDAPlayerKey, double> MutedUntil;
	TMap<FDAPlayerKey, TArray<FDAChatIgnoreEntry>> Ignores;
};

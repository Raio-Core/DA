// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Parties/DAPartyTypes.h"

/** Pure helpers for the party frame, testable without a world. */
namespace DAUIPartyLogic
{
	/** One line of the frame. */
	struct FRow
	{
		FString PlayerKey;
		FString Label;
		bool bLeader = false;
		bool bOnline = false;
	};

	/**
	 * The rows to draw: everyone but the local player (the HUD already shows their own vitals), leader first, then in
	 * join order. Unknown names show as "Away" or "Adventurer" so a row is never blank.
	 */
	DAUI_API TArray<FRow> BuildRows(const TArray<FDAPartyMemberView>& Members, const FString& SelfKey);

	/** Whole seconds left on an invite, never negative. NaN gives 0. */
	DAUI_API int32 SecondsLeft(double ExpiresAtServerTime, double ServerNow);

	/** The inviter's name, or a stand-in when the server never saw one. */
	DAUI_API FString InviterLabel(const FDAPartyInviteView& Invite);
}

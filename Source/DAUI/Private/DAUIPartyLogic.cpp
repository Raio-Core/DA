// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUIPartyLogic.h"

namespace DAUIPartyLogic
{
	TArray<FRow> BuildRows(const TArray<FDAPartyMemberView>& Members, const FString& SelfKey)
	{
		TArray<FRow> Rows;
		for (const FDAPartyMemberView& Member : Members)
		{
			if (Member.PlayerKey.IsEmpty() || Member.PlayerKey == SelfKey)
			{
				continue;
			}
			FRow Row;
			Row.PlayerKey = Member.PlayerKey;
			Row.bLeader = Member.bLeader;
			Row.bOnline = Member.bOnline;
			Row.Label = !Member.DisplayName.IsEmpty() ? Member.DisplayName : FString(Member.bOnline ? TEXT("Adventurer") : TEXT("Away"));
			if (Row.bLeader)
			{
				// Members arrive in join order; the leader moves to the top and the rest keep their order.
				Rows.Insert(Row, 0);
			}
			else
			{
				Rows.Add(Row);
			}
		}
		return Rows;
	}

	int32 SecondsLeft(double ExpiresAtServerTime, double ServerNow)
	{
		const double Left = ExpiresAtServerTime - ServerNow;
		// NaN fails this comparison too.
		if (!(Left > 0.0))
		{
			return 0;
		}
		return static_cast<int32>(FMath::Min(Left, 1.0e6) + 0.999);
	}

	FString InviterLabel(const FDAPartyInviteView& Invite)
	{
		return Invite.InviterName.IsEmpty() ? FString(TEXT("Someone")) : Invite.InviterName;
	}
}

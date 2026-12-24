// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Chat/DAChatRouter.h"

namespace DAChatRouterPrivate
{
	/**
	 * Characters treated as a space: ASCII control characters and DEL, the no-break and ideographic spaces, and the
	 * invisible ones that can hide text or flip its direction (zero-width, bidi embeddings and isolates, BOM).
	 */
	bool IsBlankLike(TCHAR Char)
	{
		const uint32 Code = static_cast<uint32>(Char);
		return Code <= 32u || Code == 127u || Code == 0xA0u || Code == 0x1680u || (Code >= 0x2000u && Code <= 0x200Fu)
			|| (Code >= 0x2028u && Code <= 0x202Fu) || (Code >= 0x205Fu && Code <= 0x206Fu) || Code == 0x3000u || Code == 0xFEFFu;
	}

	bool ShareGroup(int64 A, int64 B)
	{
		return A > 0 && A == B;
	}
}

bool FDAChatRouter::CanPlayersSend(EDAChatChannel Channel)
{
	switch (Channel)
	{
	case EDAChatChannel::Nearby:
	case EDAChatChannel::Region:
	case EDAChatChannel::Guild:
	case EDAChatChannel::Party:
	case EDAChatChannel::Whisper:
		return true;
	default:
		return false;
	}
}

EDAChatResult FDAChatRouter::CleanText(const FString& Raw, const FDAChatRules& InRules, FString& OutText)
{
	OutText.Reset();
	if (Raw.Len() > InRules.MaxRawLength)
	{
		return EDAChatResult::TooLong;
	}
	bool bPendingSpace = false;
	for (int32 Index = 0; Index < Raw.Len(); ++Index)
	{
		const TCHAR Char = Raw[Index];
		if (DAChatRouterPrivate::IsBlankLike(Char))
		{
			bPendingSpace = !OutText.IsEmpty();
			continue;
		}
		if (bPendingSpace)
		{
			OutText.AppendChar(TEXT(' '));
			bPendingSpace = false;
		}
		OutText.AppendChar(Char);
	}
	if (OutText.IsEmpty())
	{
		return EDAChatResult::Empty;
	}
	if (OutText.Len() > InRules.MaxMessageLength)
	{
		OutText.Reset();
		return EDAChatResult::TooLong;
	}
	return EDAChatResult::Ok;
}

bool FDAChatRouter::CleanName(const FString& Raw, const FDAChatRules& InRules, FString& OutName)
{
	OutName.Reset();
	if (Raw.Len() > InRules.MaxRawLength)
	{
		return false;
	}
	// Names go through the same cleaning as text, so "Ada\u200B" can't pose as "Ada".
	FDAChatRules NameRules = InRules;
	NameRules.MaxMessageLength = InRules.MaxNameLength;
	return CleanText(Raw, NameRules, OutName) == EDAChatResult::Ok;
}

const FDAChatParticipant* FDAChatRouter::FindByName(TConstArrayView<FDAChatParticipant> Online, const FString& Name)
{
	if (Name.IsEmpty())
	{
		return nullptr;
	}
	const FDAChatParticipant* Loose = nullptr;
	int32 LooseCount = 0;
	for (const FDAChatParticipant& Player : Online)
	{
		if (Player.DisplayName.Equals(Name, ESearchCase::CaseSensitive))
		{
			return &Player;
		}
		if (Player.DisplayName.Equals(Name, ESearchCase::IgnoreCase))
		{
			Loose = &Player;
			++LooseCount;
		}
	}
	return LooseCount == 1 ? Loose : nullptr;
}

FDAChatMessage FDAChatRouter::MakeSystemMessage(const FString& Text, int64 UnixNow)
{
	FDAChatMessage Message;
	Message.Channel = EDAChatChannel::System;
	Message.Text = Text;
	Message.SentAt = UnixNow;
	return Message;
}

bool FDAChatRouter::TryConsumeToken(const FDAPlayerKey& Player, double Now)
{
	const float Burst = FMath::Max(1.f, Rules.BurstSize);
	FBucket* Bucket = Buckets.Find(Player);
	if (!Bucket)
	{
		Bucket = &Buckets.Add(Player, FBucket{Burst, Now});
	}
	// A clock that steps backwards refills nothing rather than going negative.
	const double Elapsed = FMath::Max(0.0, Now - Bucket->LastTime);
	Bucket->Tokens = FMath::Min(Burst, Bucket->Tokens + static_cast<float>(Elapsed * FMath::Max(0.f, Rules.RefillPerSecond)));
	Bucket->LastTime = FMath::Max(Bucket->LastTime, Now);
	if (Bucket->Tokens < 1.f)
	{
		return false;
	}
	Bucket->Tokens -= 1.f;
	return true;
}

void FDAChatRouter::PruneIdle(double Now)
{
	const float Burst = FMath::Max(1.f, Rules.BurstSize);
	const double Refill = FMath::Max(0.0001, static_cast<double>(Rules.RefillPerSecond));
	TArray<FDAPlayerKey> Done;
	for (const auto& Pair : Buckets)
	{
		if (Pair.Value.Tokens + (Now - Pair.Value.LastTime) * Refill >= Burst)
		{
			Done.Add(Pair.Key);
		}
	}
	for (const FDAPlayerKey& Key : Done)
	{
		Buckets.Remove(Key);
	}
	Done.Reset();
	for (const auto& Pair : LastLines)
	{
		if (Now - Pair.Value.Time > Rules.RepeatWindowSeconds)
		{
			Done.Add(Pair.Key);
		}
	}
	for (const FDAPlayerKey& Key : Done)
	{
		LastLines.Remove(Key);
	}
	Done.Reset();
	for (const auto& Pair : MutedUntil)
	{
		if (Now >= Pair.Value)
		{
			Done.Add(Pair.Key);
		}
	}
	for (const FDAPlayerKey& Key : Done)
	{
		MutedUntil.Remove(Key);
	}
}

FDAChatOutcome FDAChatRouter::Route(const FDAChatParticipant& Sender, EDAChatChannel Channel, const FString& RawText, const FString& WhisperTarget,
	TConstArrayView<FDAChatParticipant> Online, double Now, int64 UnixNow)
{
	FDAChatOutcome Out;
	Out.Message.Channel = Channel;

	// Cheap checks first: these never spend a token.
	if (!CanPlayersSend(Channel))
	{
		Out.Result = EDAChatResult::ChannelNotSendable;
		return Out;
	}
	if (!Sender.Key.IsValid())
	{
		Out.Result = EDAChatResult::ServerError;
		return Out;
	}
	if (IsMuted(Sender.Key, Now))
	{
		Out.Result = EDAChatResult::Muted;
		return Out;
	}
	if (RawText.Len() > Rules.MaxRawLength || WhisperTarget.Len() > Rules.MaxRawLength)
	{
		Out.Result = EDAChatResult::TooLong;
		return Out;
	}

	// Every attempt from here on costs a token, valid or not.
	if (!TryConsumeToken(Sender.Key, Now))
	{
		Out.Result = EDAChatResult::RateLimited;
		return Out;
	}

	FString Text;
	Out.Result = CleanText(RawText, Rules, Text);
	if (Out.Result != EDAChatResult::Ok)
	{
		return Out;
	}

	if (Rules.RepeatWindowSeconds > 0.0)
	{
		if (const FLastLine* Last = LastLines.Find(Sender.Key))
		{
			if (Last->Channel == Channel && Now - Last->Time < Rules.RepeatWindowSeconds && Last->Text.Equals(Text, ESearchCase::IgnoreCase))
			{
				Out.Result = EDAChatResult::Repeated;
				return Out;
			}
		}
	}

	const FDAChatParticipant* WhisperTo = nullptr;
	switch (Channel)
	{
	case EDAChatChannel::Nearby:
		if (!Sender.bHasLocation)
		{
			Out.Result = EDAChatResult::NotInWorld;
			return Out;
		}
		{
			const double RadiusSquared = FMath::Square(static_cast<double>(FMath::Max(0.f, Rules.NearbyRadius)));
			for (const FDAChatParticipant& Player : Online)
			{
				if (Player.Key == Sender.Key || (Player.bHasLocation && FVector::DistSquared(Player.Location, Sender.Location) <= RadiusSquared))
				{
					Out.Recipients.AddUnique(Player.Key);
				}
			}
		}
		break;

	case EDAChatChannel::Region:
		if (Sender.RegionId.IsNone())
		{
			Out.Result = EDAChatResult::NoRegion;
			return Out;
		}
		for (const FDAChatParticipant& Player : Online)
		{
			if (Player.Key == Sender.Key || Player.RegionId == Sender.RegionId)
			{
				Out.Recipients.AddUnique(Player.Key);
			}
		}
		break;

	case EDAChatChannel::Guild:
		if (Sender.GuildId <= 0)
		{
			Out.Result = EDAChatResult::NotInGuild;
			return Out;
		}
		for (const FDAChatParticipant& Player : Online)
		{
			if (Player.Key == Sender.Key || DAChatRouterPrivate::ShareGroup(Player.GuildId, Sender.GuildId))
			{
				Out.Recipients.AddUnique(Player.Key);
			}
		}
		break;

	case EDAChatChannel::Party:
		if (Sender.PartyId <= 0)
		{
			Out.Result = EDAChatResult::NotInParty;
			return Out;
		}
		for (const FDAChatParticipant& Player : Online)
		{
			if (Player.Key == Sender.Key || DAChatRouterPrivate::ShareGroup(Player.PartyId, Sender.PartyId))
			{
				Out.Recipients.AddUnique(Player.Key);
			}
		}
		break;

	case EDAChatChannel::Whisper:
	{
		FString TargetName;
		if (!CleanName(WhisperTarget, Rules, TargetName))
		{
			Out.Result = EDAChatResult::NoTarget;
			return Out;
		}
		WhisperTo = FindByName(Online, TargetName);
		if (!WhisperTo)
		{
			Out.Result = EDAChatResult::NoTarget;
			return Out;
		}
		if (WhisperTo->Key == Sender.Key)
		{
			Out.Result = EDAChatResult::CannotTargetSelf;
			return Out;
		}
		Out.Recipients.Add(WhisperTo->Key);
		break;
	}

	default:
		Out.Result = EDAChatResult::ChannelNotSendable;
		return Out;
	}

	// Silent ignore: drop anyone ignoring the sender. The sender always keeps their own copy.
	Out.Recipients.RemoveAll([this, &Sender](const FDAPlayerKey& Key) { return Key != Sender.Key && IsIgnoring(Key, Sender.Key); });

	Out.Message.SenderName = Sender.DisplayName;
	Out.Message.Text = Text;
	Out.Message.SentAt = UnixNow;
	if (WhisperTo)
	{
		Out.bHasEcho = true;
		Out.Echo = Out.Message;
		Out.Echo.TargetName = WhisperTo->DisplayName;
		Out.Echo.bOutgoing = true;
	}

	FLastLine& Last = LastLines.FindOrAdd(Sender.Key);
	Last.Channel = Channel;
	Last.Text = Text;
	Last.Time = Now;

	Out.Result = EDAChatResult::Ok;
	return Out;
}

void FDAChatRouter::Mute(const FDAPlayerKey& Player, double Until)
{
	if (Player.IsValid())
	{
		MutedUntil.Add(Player, Until);
	}
}

void FDAChatRouter::Unmute(const FDAPlayerKey& Player)
{
	MutedUntil.Remove(Player);
}

bool FDAChatRouter::IsMuted(const FDAPlayerKey& Player, double Now) const
{
	const double* Until = MutedUntil.Find(Player);
	return Until && Now < *Until;
}

EDAChatResult FDAChatRouter::AddIgnore(const FDAPlayerKey& Owner, const FDAPlayerKey& Target, const FString& TargetName)
{
	if (!Owner.IsValid() || !Target.IsValid())
	{
		return EDAChatResult::NoTarget;
	}
	if (Owner == Target)
	{
		return EDAChatResult::CannotTargetSelf;
	}
	TArray<FDAChatIgnoreEntry>& List = Ignores.FindOrAdd(Owner);
	if (FDAChatIgnoreEntry* Existing = List.FindByPredicate([&Target](const FDAChatIgnoreEntry& E) { return E.Key == Target; }))
	{
		// Keep the newest name so the list reads right after a rename.
		Existing->Name = TargetName;
		return EDAChatResult::AlreadyIgnored;
	}
	if (List.Num() >= FMath::Max(0, Rules.MaxIgnored))
	{
		return EDAChatResult::IgnoreListFull;
	}
	List.Add(FDAChatIgnoreEntry{Target, TargetName});
	return EDAChatResult::Ok;
}

EDAChatResult FDAChatRouter::RemoveIgnoreByName(const FDAPlayerKey& Owner, const FString& TargetName)
{
	TArray<FDAChatIgnoreEntry>* List = Ignores.Find(Owner);
	if (!List)
	{
		return EDAChatResult::NotIgnored;
	}
	const int32 Removed = List->RemoveAll([&TargetName](const FDAChatIgnoreEntry& E) { return E.Name.Equals(TargetName, ESearchCase::IgnoreCase); });
	if (List->IsEmpty())
	{
		Ignores.Remove(Owner);
	}
	return Removed > 0 ? EDAChatResult::Ok : EDAChatResult::NotIgnored;
}

bool FDAChatRouter::IsIgnoring(const FDAPlayerKey& Owner, const FDAPlayerKey& Target) const
{
	const TArray<FDAChatIgnoreEntry>* List = Ignores.Find(Owner);
	return List && List->ContainsByPredicate([&Target](const FDAChatIgnoreEntry& E) { return E.Key == Target; });
}

TArray<FDAChatIgnoreEntry> FDAChatRouter::GetIgnored(const FDAPlayerKey& Owner) const
{
	const TArray<FDAChatIgnoreEntry>* List = Ignores.Find(Owner);
	return List ? *List : TArray<FDAChatIgnoreEntry>();
}

void FDAChatRouter::ReplaceAllIgnored(const TMap<FDAPlayerKey, TArray<FDAChatIgnoreEntry>>& Lists)
{
	Ignores.Reset();
	for (const TPair<FDAPlayerKey, TArray<FDAChatIgnoreEntry>>& Pair : Lists)
	{
		SetIgnored(Pair.Key, Pair.Value);
	}
}

void FDAChatRouter::SetIgnored(const FDAPlayerKey& Owner, const TArray<FDAChatIgnoreEntry>& Entries)
{
	if (!Owner.IsValid())
	{
		return;
	}
	TArray<FDAChatIgnoreEntry> Clean;
	for (const FDAChatIgnoreEntry& Entry : Entries)
	{
		if (Clean.Num() >= FMath::Max(0, Rules.MaxIgnored))
		{
			break;
		}
		if (Entry.Key.IsValid() && Entry.Key != Owner && !Clean.ContainsByPredicate([&Entry](const FDAChatIgnoreEntry& E) { return E.Key == Entry.Key; }))
		{
			Clean.Add(Entry);
		}
	}
	if (Clean.IsEmpty())
	{
		Ignores.Remove(Owner);
	}
	else
	{
		Ignores.Add(Owner, Clean);
	}
}

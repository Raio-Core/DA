// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Forensics/DAForensicsPersistence.h"
#include "Persistence/DASaveCodec.h"

namespace DAForensicsPersistenceInternal
{
	enum EFlags : uint8
	{
		FlagWeaponKnown = 1 << 0,
		FlagRootrot = 1 << 1,
		FlagHadKiller = 1 << 2,
		FlagHasHeading = 1 << 3,
		FlagRemainsGone = 1 << 4,
	};

	/** Id, kind, location, age, time left, cause, wound, weapon, flags, track maker, heading, label length. */
	constexpr int32 MinRecordBytes = 8 + 1 + 12 + 4 + 4 + 1 + 1 + 1 + 1 + 1 + 4 + 4;

	bool FailWith(FString& OutError, const TCHAR* Why)
	{
		OutError = Why;
		return false;
	}
}

void DAForensicsPersistence::Write(const FDADeathSiteLedger& Ledger, double WorldNow, TArray<uint8>& OutData)
{
	using namespace DAForensicsPersistenceInternal;
	TArray<const FDADeathRecord*> Live;
	for (const FDADeathRecord& Entry : Ledger.GetRecords())
	{
		if (!Entry.IsExpired(WorldNow))
		{
			Live.Add(&Entry);
		}
	}
	Live.Sort([](const FDADeathRecord& A, const FDADeathRecord& B) { return A.Id < B.Id; });

	FDASaveWriter W;
	W.WriteI64(Ledger.GetNextId());
	W.WriteI32(Live.Num());
	for (const FDADeathRecord* Entry : Live)
	{
		uint8 Flags = 0;
		Flags |= Entry->bWeaponKindKnown ? FlagWeaponKnown : 0;
		Flags |= Entry->bRootrotTouched ? FlagRootrot : 0;
		Flags |= Entry->bHadKiller ? FlagHadKiller : 0;
		Flags |= Entry->bHasHeading ? FlagHasHeading : 0;
		Flags |= Entry->bRemainsGone ? FlagRemainsGone : 0;

		W.WriteI64(Entry->Id);
		W.WriteU8(static_cast<uint8>(Entry->Kind));
		W.WriteFloat(static_cast<float>(Entry->Location.X));
		W.WriteFloat(static_cast<float>(Entry->Location.Y));
		W.WriteFloat(static_cast<float>(Entry->Location.Z));
		W.WriteFloat(static_cast<float>(FMath::Max(0.0, WorldNow - Entry->DeathWorldTime)));
		W.WriteFloat(static_cast<float>(FMath::Max(0.0, Entry->ExpiresWorldTime - WorldNow)));
		W.WriteU8(static_cast<uint8>(Entry->Cause));
		W.WriteU8(static_cast<uint8>(Entry->Wound));
		W.WriteU8(static_cast<uint8>(Entry->WeaponKind));
		W.WriteU8(Flags);
		W.WriteU8(static_cast<uint8>(Entry->TrackMaker));
		W.WriteFloat(Entry->HeadingDegrees);
		W.WriteString(Entry->VictimLabel.Left(MaxLabelChars));
		// Version 2: tracking factors.
		W.WriteI32(FMath::Max(0, Entry->AttackerCount));
		W.WriteFloat(Entry->Softness);
		W.WriteFloat(Entry->Heft);
		W.WriteFloat(Entry->Stealth);
		W.WriteFloat(Entry->Washout);
		W.WriteI32(FMath::Max(0, Entry->Traffic));
		W.WriteFloat(Entry->TrackDistance);
		const int32 Points = FMath::Min(Entry->TrailPoints.Num(), MaxTrailPoints);
		W.WriteI32(Points);
		for (int32 Point = 0; Point < Points; ++Point)
		{
			W.WriteFloat(static_cast<float>(Entry->TrailPoints[Point].X));
			W.WriteFloat(static_cast<float>(Entry->TrailPoints[Point].Y));
			W.WriteFloat(static_cast<float>(Entry->TrailPoints[Point].Z));
		}
	}
	OutData = W.GetBuffer();
}

bool DAForensicsPersistence::Read(uint32 SavedVersion, const TArray<uint8>& Data, double WorldNow, TArray<FDADeathRecord>& OutRecords,
	int64& OutNextId, FString& OutError)
{
	using namespace DAForensicsPersistenceInternal;
	if (SavedVersion != 1 && SavedVersion != SectionVersion)
	{
		return FailWith(OutError, TEXT("death-site section is a different version and no migration exists"));
	}

	FDASaveReader R(Data);
	int64 NextId = 0;
	int32 Count = 0;
	if (!R.ReadI64(NextId) || NextId < 1 || !R.ReadCount(Count, MinRecordBytes) || Count > MaxSavedRecords)
	{
		return FailWith(OutError, TEXT("death-site header is damaged"));
	}

	TArray<FDADeathRecord> Loaded;
	Loaded.Reserve(Count);
	TSet<int64> SeenIds;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FDADeathRecord Entry;
		uint8 Kind = 0, Cause = 0, Wound = 0, Weapon = 0, Flags = 0, Track = 0;
		float X = 0.f, Y = 0.f, Z = 0.f, Age = 0.f, Left = 0.f, Heading = 0.f;
		if (!R.ReadI64(Entry.Id) || !R.ReadU8(Kind) || !R.ReadFloat(X) || !R.ReadFloat(Y) || !R.ReadFloat(Z)
			|| !R.ReadFloat(Age) || !R.ReadFloat(Left) || !R.ReadU8(Cause) || !R.ReadU8(Wound) || !R.ReadU8(Weapon)
			|| !R.ReadU8(Flags) || !R.ReadU8(Track) || !R.ReadFloat(Heading) || !R.ReadString(Entry.VictimLabel))
		{
			return FailWith(OutError, TEXT("death-site record is damaged"));
		}
		const bool bFinite = FMath::IsFinite(X) && FMath::IsFinite(Y) && FMath::IsFinite(Z) && FMath::IsFinite(Age)
			&& FMath::IsFinite(Left) && FMath::IsFinite(Heading);
		if (Entry.Id < 1 || Entry.Id >= NextId || SeenIds.Contains(Entry.Id) || !bFinite || Age < 0.f || Left < 0.f
			|| Heading < 0.f || Heading > 360.f || Entry.VictimLabel.Len() > MaxLabelChars
			|| Kind > static_cast<uint8>(EDADeathSiteKind::NpcGrave) || Cause > static_cast<uint8>(EDAForensicCause::OldAge)
			|| Wound > static_cast<uint8>(EDAForensicWound::Weapons) || Weapon > static_cast<uint8>(EDAWeaponKind::Staff)
			|| Track > static_cast<uint8>(EDAForensicTrackMaker::Unknown) || (Flags & ~0x1Fu) != 0)
		{
			return FailWith(OutError, TEXT("death-site record has a bad value"));
		}
		if (SavedVersion >= 2)
		{
			int32 Points = 0;
			if (!R.ReadI32(Entry.AttackerCount) || !R.ReadFloat(Entry.Softness) || !R.ReadFloat(Entry.Heft) || !R.ReadFloat(Entry.Stealth)
				|| !R.ReadFloat(Entry.Washout) || !R.ReadI32(Entry.Traffic) || !R.ReadFloat(Entry.TrackDistance) || !R.ReadCount(Points, 12))
			{
				return FailWith(OutError, TEXT("death-site tracking data is damaged"));
			}
			const bool bFactorsOk = Entry.AttackerCount >= 0 && Entry.Traffic >= 0 && Points <= MaxTrailPoints
				&& FMath::IsFinite(Entry.Softness) && FMath::IsFinite(Entry.Heft) && FMath::IsFinite(Entry.Stealth)
				&& FMath::IsFinite(Entry.Washout) && FMath::IsFinite(Entry.TrackDistance) && Entry.Washout >= 0.f && Entry.TrackDistance >= 0.f;
			if (!bFactorsOk)
			{
				return FailWith(OutError, TEXT("death-site tracking data has a bad value"));
			}
			Entry.Softness = FMath::Clamp(Entry.Softness, 0.f, 1.f);
			Entry.Heft = FMath::Clamp(Entry.Heft, 0.f, 1.f);
			Entry.Stealth = FMath::Clamp(Entry.Stealth, 0.f, 1.f);
			for (int32 Point = 0; Point < Points; ++Point)
			{
				float PX = 0.f, PY = 0.f, PZ = 0.f;
				if (!R.ReadFloat(PX) || !R.ReadFloat(PY) || !R.ReadFloat(PZ) || !FMath::IsFinite(PX) || !FMath::IsFinite(PY) || !FMath::IsFinite(PZ))
				{
					return FailWith(OutError, TEXT("death-site trail point is damaged"));
				}
				Entry.TrailPoints.Add(FVector(PX, PY, PZ));
			}
		}
		SeenIds.Add(Entry.Id);
		if (Left <= 0.f)
		{
			continue;
		}
		Entry.Kind = static_cast<EDADeathSiteKind>(Kind);
		Entry.Location = FVector(X, Y, Z);
		Entry.DeathWorldTime = WorldNow - Age;
		Entry.LastExposureWorldTime = WorldNow;
		Entry.ExpiresWorldTime = WorldNow + Left;
		Entry.Cause = static_cast<EDAForensicCause>(Cause);
		Entry.Wound = static_cast<EDAForensicWound>(Wound);
		Entry.WeaponKind = static_cast<EDAWeaponKind>(Weapon);
		Entry.TrackMaker = static_cast<EDAForensicTrackMaker>(Track);
		Entry.HeadingDegrees = Heading;
		Entry.bWeaponKindKnown = (Flags & FlagWeaponKnown) != 0;
		Entry.bRootrotTouched = (Flags & FlagRootrot) != 0;
		Entry.bHadKiller = (Flags & FlagHadKiller) != 0;
		Entry.bHasHeading = (Flags & FlagHasHeading) != 0;
		// The loot container never survives a restart.
		Entry.bRemainsGone = Entry.Kind == EDADeathSiteKind::PlayerRemains || (Flags & FlagRemainsGone) != 0;
		Loaded.Add(MoveTemp(Entry));
	}
	if (!R.IsAtEnd() || R.HasFailed())
	{
		return FailWith(OutError, TEXT("death-site section has trailing or unreadable bytes"));
	}

	OutRecords = MoveTemp(Loaded);
	OutNextId = NextId;
	return true;
}

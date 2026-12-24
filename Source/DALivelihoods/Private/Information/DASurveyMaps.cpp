// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Information/DASurveyMaps.h"
#include "Misc/Crc.h"
#include "Persistence/DASaveCodec.h"

namespace DASurveyMapsPrivate
{
	constexpr float MaxRadiusCm = 1000000.f; // 10 km
	constexpr int32 MaxStringLen = 128;

	uint32 SurveyMix(uint32 A, uint32 B)
	{
		uint32 H = A ^ (B + 0x9E3779B9u + (A << 6) + (A >> 2));
		H ^= H >> 16;
		H *= 0x85EBCA6Bu;
		H ^= H >> 13;
		H *= 0xC2B2AE35u;
		H ^= H >> 16;
		return H;
	}

	/** 0..1 from a hash. */
	float Unit(uint32 H)
	{
		return static_cast<float>(H % 100001u) / 100000.f;
	}

	void WriteSurveyHours(FDASaveWriter& W, double Value)
	{
		uint64 Bits = 0;
		FMemory::Memcpy(&Bits, &Value, sizeof(Bits));
		W.WriteU64(Bits);
	}

	bool ReadSurveyHours(FDASaveReader& R, double& Out)
	{
		uint64 Bits = 0;
		if (!R.ReadU64(Bits))
		{
			return false;
		}
		FMemory::Memcpy(&Out, &Bits, sizeof(Out));
		return FMath::IsFinite(Out) && Out >= 0.0;
	}

	bool IsFiniteVec(const FVector2D& V)
	{
		return FMath::IsFinite(V.X) && FMath::IsFinite(V.Y) && FMath::Abs(V.X) < 1.0e9 && FMath::Abs(V.Y) < 1.0e9;
	}

	void WriteVec(FDASaveWriter& W, const FVector2D& V)
	{
		W.WriteFloat(static_cast<float>(V.X));
		W.WriteFloat(static_cast<float>(V.Y));
	}

	bool ReadVec(FDASaveReader& R, FVector2D& Out)
	{
		float X = 0.f;
		float Y = 0.f;
		if (!R.ReadFloat(X) || !R.ReadFloat(Y))
		{
			return false;
		}
		Out = FVector2D(X, Y);
		return IsFiniteVec(Out);
	}

	void WriteMap(FDASaveWriter& W, const FDASurveyMap& Map)
	{
		W.WriteI64(Map.MapId);
		W.WriteName(Map.Region);
		WriteVec(W, Map.Centre);
		W.WriteFloat(Map.RadiusCm);
		W.WriteString(Map.PlaceName.Left(MaxStringLen));
		WriteSurveyHours(W, Map.SurveyedAtHours);
		W.WriteString(Map.SurveyorName.Left(MaxStringLen));
		W.WriteI32(Map.SurveyorSkill);
		W.WriteI32(Map.Entries.Num());
		for (const FDASurveyEntry& Entry : Map.Entries)
		{
			W.WriteU8(static_cast<uint8>(Entry.Kind));
			W.WriteName(Entry.Detail);
			WriteVec(W, Entry.Location);
			W.WriteFloat(Entry.ErrorCm);
			W.WriteName(Entry.FeatureKey);
		}
	}

	bool ReadMap(FDASaveReader& R, FDASurveyMap& Out)
	{
		int32 NumEntries = 0;
		if (!R.ReadI64(Out.MapId) || !R.ReadName(Out.Region) || !ReadVec(R, Out.Centre) || !R.ReadFloat(Out.RadiusCm)
			|| !R.ReadString(Out.PlaceName) || !ReadSurveyHours(R, Out.SurveyedAtHours) || !R.ReadString(Out.SurveyorName)
			|| !R.ReadI32(Out.SurveyorSkill) || !R.ReadCount(NumEntries, 1 + 4 + 8 + 4 + 4))
		{
			return false;
		}
		if (Out.MapId <= 0 || !FMath::IsFinite(Out.RadiusCm) || Out.RadiusCm < 0.f || Out.RadiusCm > MaxRadiusCm
			|| Out.PlaceName.Len() > MaxStringLen || Out.SurveyorName.Len() > MaxStringLen || Out.SurveyorSkill < 1
			|| NumEntries > FDASurveyMapLibrary::MaxEntriesHard)
		{
			return false;
		}
		Out.Entries.Reset(NumEntries);
		for (int32 Index = 0; Index < NumEntries; ++Index)
		{
			FDASurveyEntry Entry;
			uint8 Kind = 0;
			if (!R.ReadU8(Kind) || !R.ReadName(Entry.Detail) || !ReadVec(R, Entry.Location) || !R.ReadFloat(Entry.ErrorCm)
				|| !R.ReadName(Entry.FeatureKey))
			{
				return false;
			}
			if (Kind == 0 || Kind > static_cast<uint8>(EDASurveyFeatureKind::Spring) || !FMath::IsFinite(Entry.ErrorCm) || Entry.ErrorCm < 0.f)
			{
				return false;
			}
			Entry.Kind = static_cast<EDASurveyFeatureKind>(Kind);
			Out.Entries.Add(Entry);
		}
		return true;
	}

	/** Bytes one saved map takes at least. */
	constexpr int32 MinMapBytes = 8 + 4 + 8 + 4 + 4 + 8 + 4 + 4 + 4;
}

// ---- Drawing and reading ----

FDASurveyMap FDASurveyMapLibrary::DrawSurvey(int64 MapId, FName Region, const FVector2D& Centre, float RadiusCm, const FString& PlaceName,
	TConstArrayView<FDASurveyFeature> World, int32 Skill, double NowHours, const FString& SurveyorName, const FDASurveyMapRules& Rules)
{
	using namespace DASurveyMapsPrivate;
	FDASurveyMap Map;
	Map.MapId = MapId;
	Map.Region = Region;
	Map.Centre = Centre;
	Map.RadiusCm = FMath::Clamp(RadiusCm, 0.f, MaxRadiusCm);
	Map.PlaceName = PlaceName.Left(MaxStringLen);
	Map.SurveyedAtHours = FMath::Max(0.0, NowHours);
	Map.SurveyorName = SurveyorName.Left(MaxStringLen);

	const int32 TopLevel = FMath::Max(2, Rules.MaxSkillLevel);
	Map.SurveyorSkill = FMath::Clamp(Skill, 1, TopLevel);
	const float Alpha = static_cast<float>(Map.SurveyorSkill - 1) / static_cast<float>(TopLevel - 1);
	const int32 Capacity = FMath::Clamp(FMath::RoundToInt(FMath::Lerp(static_cast<float>(Rules.EntriesAtLowSkill), static_cast<float>(Rules.EntriesAtTopSkill), Alpha)), 1, MaxEntriesHard);
	const float MaxError = FMath::Max(0.f, FMath::Lerp(Rules.PositionErrorAtLowSkill, Rules.PositionErrorAtTopSkill, Alpha));

	// Active features in reach, nearest first; ties by key so it replays.
	TArray<const FDASurveyFeature*> InReach;
	for (const FDASurveyFeature& Feature : World)
	{
		if (Feature.bActive && Feature.Kind != EDASurveyFeatureKind::None && FVector2D::Distance(Feature.Location, Centre) <= Map.RadiusCm)
		{
			InReach.Add(&Feature);
		}
	}
	InReach.Sort([&Centre](const FDASurveyFeature& A, const FDASurveyFeature& B)
	{
		const double DistA = FVector2D::DistSquared(A.Location, Centre);
		const double DistB = FVector2D::DistSquared(B.Location, Centre);
		if (DistA != DistB)
		{
			return DistA < DistB;
		}
		return A.FeatureKey.Compare(B.FeatureKey) < 0;
	});

	const uint32 MapHash = SurveyMix(static_cast<uint32>(Rules.Seed), static_cast<uint32>(MapId & 0xFFFFFFFF) ^ static_cast<uint32>(MapId >> 32));
	for (int32 Index = 0; Index < InReach.Num() && Map.Entries.Num() < Capacity; ++Index)
	{
		const FDASurveyFeature& Feature = *InReach[Index];
		const uint32 FeatureHash = SurveyMix(MapHash, FCrc::StrCrc32(*Feature.FeatureKey.ToString()));
		const float Angle = Unit(SurveyMix(FeatureHash, 1u)) * 2.f * UE_PI;
		const float Distance = Unit(SurveyMix(FeatureHash, 2u)) * MaxError;

		FDASurveyEntry& Entry = Map.Entries.AddDefaulted_GetRef();
		Entry.Kind = Feature.Kind;
		Entry.Detail = Feature.Detail;
		Entry.Location = Feature.Location + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * Distance;
		Entry.ErrorCm = MaxError;
		Entry.FeatureKey = Feature.FeatureKey;
	}
	return Map;
}

float FDASurveyMapLibrary::GetReliability(EDASurveyFeatureKind Kind, double AgeHours, const FDASurveyMapRules& Rules)
{
	float HalfLife = Rules.OreHalfLifeWorldHours;
	switch (Kind)
	{
	case EDASurveyFeatureKind::SaltDeposit: HalfLife = Rules.SaltHalfLifeWorldHours; break;
	case EDASurveyFeatureKind::HerbPatch: HalfLife = Rules.HerbHalfLifeWorldHours; break;
	case EDASurveyFeatureKind::Ford: HalfLife = Rules.FordHalfLifeWorldHours; break;
	case EDASurveyFeatureKind::RootrotOutbreak: HalfLife = Rules.RootrotHalfLifeWorldHours; break;
	case EDASurveyFeatureKind::SafeCamp: HalfLife = Rules.CampHalfLifeWorldHours; break;
	case EDASurveyFeatureKind::Spring: HalfLife = Rules.SpringHalfLifeWorldHours; break;
	default: break;
	}
	const double Age = FMath::Max(0.0, AgeHours);
	return static_cast<float>(FMath::Clamp(FMath::Pow(0.5, Age / FMath::Max(1.0, static_cast<double>(HalfLife))), 0.0, 1.0));
}

void FDASurveyMapLibrary::Read(const FDASurveyMap& Map, double NowHours, const FDASurveyMapRules& Rules, TArray<FDASurveyReading>& OutReadings)
{
	OutReadings.Reset(Map.Entries.Num());
	const double Age = FMath::Max(0.0, NowHours - Map.SurveyedAtHours);
	for (const FDASurveyEntry& Entry : Map.Entries)
	{
		FDASurveyReading& Reading = OutReadings.AddDefaulted_GetRef();
		Reading.Kind = Entry.Kind;
		Reading.Detail = Entry.Detail;
		Reading.Location = Entry.Location;
		Reading.ErrorCm = Entry.ErrorCm;
		Reading.AgeHours = Age;
		Reading.Reliability = GetReliability(Entry.Kind, Age, Rules);
	}
	const FVector2D Centre = Map.Centre;
	OutReadings.StableSort([&Centre](const FDASurveyReading& A, const FDASurveyReading& B)
	{
		return FVector2D::DistSquared(A.Location, Centre) < FVector2D::DistSquared(B.Location, Centre);
	});
}

int32 FDASurveyMapLibrary::CountStillTrue(const FDASurveyMap& Map, TConstArrayView<FDASurveyFeature> World)
{
	int32 Count = 0;
	for (const FDASurveyEntry& Entry : Map.Entries)
	{
		for (const FDASurveyFeature& Feature : World)
		{
			if (Feature.bActive && Feature.FeatureKey == Entry.FeatureKey && Feature.Kind == Entry.Kind)
			{
				++Count;
				break;
			}
		}
	}
	return Count;
}

FString FDASurveyMapLibrary::KindName(EDASurveyFeatureKind Kind, FName Detail)
{
	switch (Kind)
	{
	case EDASurveyFeatureKind::OreVein: return Detail.IsNone() ? FString(TEXT("Ore vein")) : FString::Printf(TEXT("%s vein"), *Detail.ToString());
	case EDASurveyFeatureKind::SaltDeposit: return TEXT("Salt deposit");
	case EDASurveyFeatureKind::HerbPatch: return TEXT("Herb patch");
	case EDASurveyFeatureKind::Ford: return TEXT("Ford");
	case EDASurveyFeatureKind::RootrotOutbreak: return TEXT("Rootrot");
	case EDASurveyFeatureKind::SafeCamp: return TEXT("Camp spot");
	case EDASurveyFeatureKind::Spring: return TEXT("Spring");
	default: return TEXT("Mark");
	}
}

FString FDASurveyMapLibrary::FormatReading(const FDASurveyReading& Reading, const FDASurveyMap& Map)
{
	// +X is north and +Y is east, as on the world map.
	const FVector2D Offset = Reading.Location - Map.Centre;
	const double Metres = Offset.Size() / 100.0;
	static const TCHAR* const Points[] = {TEXT("north"), TEXT("north-east"), TEXT("east"), TEXT("south-east"), TEXT("south"), TEXT("south-west"), TEXT("west"), TEXT("north-west")};
	double Degrees = FMath::RadiansToDegrees(FMath::Atan2(Offset.Y, Offset.X));
	if (Degrees < 0.0)
	{
		Degrees += 360.0;
	}
	const int32 Point = FMath::RoundToInt(Degrees / 45.0) % 8;

	FString Where;
	if (Metres < 50.0)
	{
		Where = FString::Printf(TEXT("right by %s"), *Map.PlaceName);
	}
	else if (Metres < 1000.0)
	{
		Where = FString::Printf(TEXT("about %d m %s of %s"), FMath::RoundToInt32(Metres / 10.0) * 10, Points[Point], *Map.PlaceName);
	}
	else
	{
		Where = FString::Printf(TEXT("about %.1f km %s of %s"), Metres / 1000.0, Points[Point], *Map.PlaceName);
	}

	const TCHAR* Trust = Reading.Reliability >= 0.75f ? TEXT("likely still there")
		: (Reading.Reliability >= 0.4f ? TEXT("may have changed") : TEXT("probably out of date"));
	return FString::Printf(TEXT("%s %s (%s)"), *KindName(Reading.Kind, Reading.Detail), *Where, Trust);
}

// ---- Holdings ----

int32 FDASurveyMapLibrary::NumMaps(FName HolderKey) const
{
	const TArray<FDASurveyMap>* Found = Holdings.Find(HolderKey);
	return Found ? Found->Num() : 0;
}

bool FDASurveyMapLibrary::AddMap(FName HolderKey, const FDASurveyMap& Map, const FDASurveyMapRules& Rules)
{
	if (HolderKey.IsNone() || Map.MapId <= 0 || NumMaps(HolderKey) >= FMath::Max(1, Rules.MaxMapsPerHolder))
	{
		return false;
	}
	TArray<FDASurveyMap>& Held = Holdings.FindOrAdd(HolderKey);
	if (Held.ContainsByPredicate([&Map](const FDASurveyMap& Existing) { return Existing.MapId == Map.MapId; }))
	{
		return false;
	}
	Held.Add(Map);
	NextMapId = FMath::Max(NextMapId, Map.MapId + 1);
	return true;
}

bool FDASurveyMapLibrary::RemoveMap(FName HolderKey, int64 MapId)
{
	TArray<FDASurveyMap>* Held = Holdings.Find(HolderKey);
	if (!Held || Held->RemoveAll([MapId](const FDASurveyMap& Existing) { return Existing.MapId == MapId; }) == 0)
	{
		return false;
	}
	if (Held->IsEmpty())
	{
		Holdings.Remove(HolderKey);
	}
	return true;
}

bool FDASurveyMapLibrary::HandOver(FName FromKey, FName ToKey, int64 MapId, const FDASurveyMapRules& Rules)
{
	TArray<FDASurveyMap>* From = Holdings.Find(FromKey);
	if (!From || FromKey == ToKey || ToKey.IsNone() || NumMaps(ToKey) >= FMath::Max(1, Rules.MaxMapsPerHolder))
	{
		return false;
	}
	const int32 Index = From->IndexOfByPredicate([MapId](const FDASurveyMap& Existing) { return Existing.MapId == MapId; });
	if (Index == INDEX_NONE)
	{
		return false;
	}
	const FDASurveyMap Moving = (*From)[Index];
	From->RemoveAt(Index);
	Holdings.FindOrAdd(ToKey).Add(Moving);
	return true;
}

FDASurveyReconcileStats FDASurveyMapLibrary::Reconcile(TConstArrayView<FDASurveyHolderCount> Holders, double NowHours, const FDASurveyMapRules& Rules)
{
	FDASurveyReconcileStats Stats;
	const int32 Cap = FMath::Max(1, Rules.MaxMapsPerHolder);

	// Pass 1: everyone who lost maps lets go of the newest contents first, so a gain in pass 2 can find them.
	for (const FDASurveyHolderCount& Holder : Holders)
	{
		TArray<FDASurveyMap>* Held = Holdings.Find(Holder.HolderKey);
		const int32 Keep = FMath::Clamp(Holder.HeldMaps, 0, Cap);
		while (Held && Held->Num() > Keep)
		{
			FLooseMap& Lost = Loose.AddDefaulted_GetRef();
			Lost.Region = Holder.Region;
			Lost.LostAtHours = NowHours;
			Lost.Map = Held->Pop();
			++Stats.Loosened;
		}
		if (Held && Held->IsEmpty())
		{
			Holdings.Remove(Holder.HolderKey);
		}
	}

	// Pass 2: everyone who gained maps takes contents lost in the same region, most recently lost first.
	for (const FDASurveyHolderCount& Holder : Holders)
	{
		if (Holder.HolderKey.IsNone())
		{
			continue;
		}
		int32 Have = NumMaps(Holder.HolderKey);
		const int32 Want = FMath::Clamp(Holder.HeldMaps, 0, Cap);
		while (Have < Want)
		{
			int32 Best = INDEX_NONE;
			for (int32 Index = 0; Index < Loose.Num(); ++Index)
			{
				if (Loose[Index].Region == Holder.Region && (Best == INDEX_NONE || Loose[Index].LostAtHours >= Loose[Best].LostAtHours))
				{
					Best = Index;
				}
			}
			if (Best == INDEX_NONE)
			{
				Stats.Blank += Want - Have;
				break;
			}
			Holdings.FindOrAdd(Holder.HolderKey).Add(Loose[Best].Map);
			Loose.RemoveAt(Best);
			++Have;
			++Stats.Claimed;
		}
	}

	// Contents nobody picked up in time are gone, and the pool never grows without bound.
	const double Hold = FMath::Max(0.0, static_cast<double>(Rules.LooseHoldWorldHours));
	Stats.Expired += Loose.RemoveAll([NowHours, Hold](const FLooseMap& Waiting) { return NowHours - Waiting.LostAtHours > Hold; });
	const int32 MaxLoose = FMath::Max(1, Rules.MaxLooseMaps);
	if (Loose.Num() > MaxLoose)
	{
		Loose.StableSort([](const FLooseMap& A, const FLooseMap& B) { return A.LostAtHours > B.LostAtHours; });
		Stats.Expired += Loose.Num() - MaxLoose;
		Loose.SetNum(MaxLoose);
	}
	return Stats;
}

// ---- Saving ----

bool FDASurveyMapLibrary::WriteHolder(FName HolderKey, FDASaveWriter& Writer) const
{
	const TArray<FDASurveyMap>* Held = Holdings.Find(HolderKey);
	if (!Held || Held->IsEmpty())
	{
		return false;
	}
	Writer.WriteI32(Held->Num());
	for (const FDASurveyMap& Map : *Held)
	{
		DASurveyMapsPrivate::WriteMap(Writer, Map);
	}
	return true;
}

bool FDASurveyMapLibrary::ReadHolder(FName HolderKey, FDASaveReader& Reader, FString& OutError)
{
	using namespace DASurveyMapsPrivate;
	int32 Count = 0;
	if (HolderKey.IsNone() || !Reader.ReadCount(Count, MinMapBytes) || Count > 512)
	{
		OutError = TEXT("survey maps: bad count");
		return false;
	}
	TArray<FDASurveyMap> Loaded;
	Loaded.Reserve(Count);
	int64 MaxId = 0;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FDASurveyMap Map;
		if (!ReadMap(Reader, Map))
		{
			OutError = TEXT("survey maps: bad map");
			return false;
		}
		MaxId = FMath::Max(MaxId, Map.MapId);
		Loaded.Add(MoveTemp(Map));
	}
	if (Loaded.IsEmpty())
	{
		Holdings.Remove(HolderKey);
	}
	else
	{
		Holdings.Add(HolderKey, MoveTemp(Loaded));
	}
	NextMapId = FMath::Max(NextMapId, MaxId + 1);
	return true;
}

void FDASurveyMapLibrary::WriteWorld(FDASaveWriter& Writer) const
{
	Writer.WriteI64(NextMapId);
	Writer.WriteI32(Loose.Num());
	for (const FLooseMap& Waiting : Loose)
	{
		Writer.WriteName(Waiting.Region);
		DASurveyMapsPrivate::WriteSurveyHours(Writer, Waiting.LostAtHours);
		DASurveyMapsPrivate::WriteMap(Writer, Waiting.Map);
	}
}

bool FDASurveyMapLibrary::ReadWorld(FDASaveReader& Reader, FString& OutError)
{
	using namespace DASurveyMapsPrivate;
	int64 SavedNext = 0;
	int32 Count = 0;
	if (!Reader.ReadI64(SavedNext) || SavedNext < 1 || !Reader.ReadCount(Count, 4 + 8 + MinMapBytes) || Count > MaxSavedMaps)
	{
		OutError = TEXT("survey world: bad header");
		return false;
	}
	TArray<FLooseMap> Loaded;
	Loaded.Reserve(Count);
	int64 MaxId = 0;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FLooseMap Waiting;
		if (!Reader.ReadName(Waiting.Region) || !ReadSurveyHours(Reader, Waiting.LostAtHours) || !ReadMap(Reader, Waiting.Map))
		{
			OutError = TEXT("survey world: bad loose map");
			return false;
		}
		MaxId = FMath::Max(MaxId, Waiting.Map.MapId);
		Loaded.Add(MoveTemp(Waiting));
	}
	Loose = MoveTemp(Loaded);
	NextMapId = FMath::Max3<int64>(NextMapId, SavedNext, MaxId + 1);
	return true;
}

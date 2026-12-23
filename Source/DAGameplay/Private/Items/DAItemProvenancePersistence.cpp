// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Items/DAItemProvenancePersistence.h"
#include "Items/DAItemProvenance.h"
#include "Persistence/DASaveCodec.h"

void DAItemProvenancePersistence::Write(FDASaveWriter& Writer, const FDAItemProvenance& Provenance)
{
	Writer.WriteU32(Provenance.InstanceId.A);
	Writer.WriteU32(Provenance.InstanceId.B);
	Writer.WriteU32(Provenance.InstanceId.C);
	Writer.WriteU32(Provenance.InstanceId.D);
	Writer.WriteString(Provenance.MakerName);
	Writer.WriteString(Provenance.MakerKey);
	Writer.WriteName(Provenance.Origin);
	Writer.WriteU8(static_cast<uint8>(Provenance.Quality));
	Writer.WriteBool(Provenance.bRated);
	Writer.WriteI64(Provenance.CraftedAtUnixSeconds);

	// The newest ones, should there ever be more than a reader accepts.
	const int32 First = FMath::Max(0, Provenance.History.Num() - FDAItemProvenanceRules::MaxHistory);
	Writer.WriteU8(static_cast<uint8>(Provenance.History.Num() - First));
	for (int32 Index = First; Index < Provenance.History.Num(); ++Index)
	{
		const FDAProvenanceEvent& Event = Provenance.History[Index];
		Writer.WriteU8(static_cast<uint8>(Event.Kind));
		Writer.WriteString(Event.ActorName);
		Writer.WriteString(Event.SubjectName);
		Writer.WriteName(Event.Where);
		Writer.WriteI64(Event.AtUnixSeconds);
	}
}

bool DAItemProvenancePersistence::Read(FDASaveReader& Reader, FDAItemProvenance& Out)
{
	FDAItemProvenance Loaded;
	uint8 Quality = 0;
	uint8 NumEvents = 0;
	if (!Reader.ReadU32(Loaded.InstanceId.A) || !Reader.ReadU32(Loaded.InstanceId.B) || !Reader.ReadU32(Loaded.InstanceId.C)
		|| !Reader.ReadU32(Loaded.InstanceId.D) || !Reader.ReadString(Loaded.MakerName) || !Reader.ReadString(Loaded.MakerKey)
		|| !Reader.ReadName(Loaded.Origin) || !Reader.ReadU8(Quality) || !Reader.ReadBool(Loaded.bRated)
		|| !Reader.ReadI64(Loaded.CraftedAtUnixSeconds) || !Reader.ReadU8(NumEvents))
	{
		return false;
	}
	if (!Loaded.IsSet() || Quality > static_cast<uint8>(EDACraftQualityTier::Masterwork) || NumEvents > FDAItemProvenanceRules::MaxHistory)
	{
		return false;
	}
	Loaded.Quality = static_cast<EDACraftQualityTier>(Quality);
	for (int32 Index = 0; Index < NumEvents; ++Index)
	{
		FDAProvenanceEvent& Event = Loaded.History.AddDefaulted_GetRef();
		uint8 Kind = 0;
		if (!Reader.ReadU8(Kind) || !Reader.ReadString(Event.ActorName) || !Reader.ReadString(Event.SubjectName)
			|| !Reader.ReadName(Event.Where) || !Reader.ReadI64(Event.AtUnixSeconds)
			|| Kind == static_cast<uint8>(EDAProvenanceEventKind::None) || Kind > static_cast<uint8>(EDAProvenanceEventKind::CarriedAtSiege))
		{
			return false;
		}
		Event.Kind = static_cast<EDAProvenanceEventKind>(Kind);
	}
	FDAItemProvenanceRules::Sanitize(Loaded);
	Out = MoveTemp(Loaded);
	return true;
}

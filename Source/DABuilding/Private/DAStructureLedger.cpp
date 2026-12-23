// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAStructureLedger.h"
#include "DAPartList.h"

namespace DAStructureLedgerPrivate
{
	constexpr double TileSize = 6400.0;
	/** Plots may touch; closer than this is not an overlap. */
	constexpr double Slack = 1.0;

	bool IsBillSound(const TArray<FDAItemAmount>& Bill)
	{
		if (Bill.Num() > FDAStructureLedger::MaxBillLines)
		{
			return false;
		}
		TSet<FName> Items;
		for (const FDAItemAmount& Line : Bill)
		{
			bool bTwice = false;
			Items.Add(Line.GetItemId(), &bTwice);
			if (bTwice || Line.GetItemId().IsNone() || Line.Count <= 0 || Line.Count > FDAStructureLedger::MaxBillCount)
			{
				return false;
			}
		}
		return true;
	}

	int32 CountOf(const TArray<FDAItemAmount>& Items, FName Item)
	{
		const FDAItemAmount* Line = Items.FindByPredicate([Item](const FDAItemAmount& Entry) { return Entry.GetItemId() == Item; });
		return Line ? Line->Count : 0;
	}

	void AddTo(TArray<FDAItemAmount>& Items, FName Item, int32 Count)
	{
		if (FDAItemAmount* Line = Items.FindByPredicate([Item](const FDAItemAmount& Entry) { return Entry.GetItemId() == Item; }))
		{
			Line->Count += Count;
		}
		else
		{
			Items.Emplace(Item, Count);
		}
	}
}

int32 FDAStructureLimits::GetMaxParts(FName Purpose) const
{
	const int32* Found = MaxPartsByPurpose.Find(Purpose);
	return Found ? *Found : MaxPartsPerStructure;
}

FDAFootprint::FDAFootprint(const FTransform& Transform, const FVector2D& InHalfExtent)
	: Middle(Transform.GetLocation().X, Transform.GetLocation().Y)
	, HalfExtent(InHalfExtent)
	, YawDegrees(Transform.Rotator().Yaw)
{
}

bool FDAFootprint::Overlaps(const FDAFootprint& Other) const
{
	const FVector2D Between = Other.Middle - Middle;
	if (Between.Size() >= GetRadius() + Other.GetRadius())
	{
		return false;
	}
	const double YawA = FMath::DegreesToRadians(YawDegrees);
	const double YawB = FMath::DegreesToRadians(Other.YawDegrees);
	const FVector2D AxisA(FMath::Cos(YawA), FMath::Sin(YawA));
	const FVector2D AxisB(FMath::Cos(YawB), FMath::Sin(YawB));
	const FVector2D Axes[] = { AxisA, FVector2D(-AxisA.Y, AxisA.X), AxisB, FVector2D(-AxisB.Y, AxisB.X) };

	// Two turned rectangles are apart if some side of either one separates them.
	for (const FVector2D& Axis : Axes)
	{
		const double ReachA = HalfExtent.X * FMath::Abs(Axis.X * Axes[0].X + Axis.Y * Axes[0].Y)
			+ HalfExtent.Y * FMath::Abs(Axis.X * Axes[1].X + Axis.Y * Axes[1].Y);
		const double ReachB = Other.HalfExtent.X * FMath::Abs(Axis.X * Axes[2].X + Axis.Y * Axes[2].Y)
			+ Other.HalfExtent.Y * FMath::Abs(Axis.X * Axes[3].X + Axis.Y * Axes[3].Y);
		if (FMath::Abs(Between.X * Axis.X + Between.Y * Axis.Y) + DAStructureLedgerPrivate::Slack >= ReachA + ReachB)
		{
			return false;
		}
	}
	return true;
}

bool FDAStructureLedger::IsSound(const FDAStructureRequest& Request)
{
	const FVector Location = Request.Transform.GetLocation();
	const double Yaw = Request.Transform.Rotator().Yaw;
	const auto InWorld = [](double Value) { return FMath::IsFinite(Value) && FMath::Abs(Value) <= MaxCoordinate; };
	return !Request.CallerKey.IsNone()
		&& !Request.Purpose.IsNone()
		&& Request.OwnerKind <= EDAStructureOwnerKind::Player
		&& Request.OwnerKey.Len() <= MaxOwnerKeyLength
		&& (Request.OwnerKind == EDAStructureOwnerKind::None) == Request.OwnerKey.IsEmpty()
		&& InWorld(Location.X) && InWorld(Location.Y) && InWorld(Location.Z) && FMath::IsFinite(Yaw)
		&& FMath::IsFinite(Request.PlotHalfExtent.X) && FMath::IsFinite(Request.PlotHalfExtent.Y)
		&& Request.PlotHalfExtent.X > 0.0 && Request.PlotHalfExtent.Y > 0.0
		// Something that nobody may change could otherwise never be finished.
		&& (!Request.bProtected || Request.bStartStanding)
		&& DAStructureLedgerPrivate::IsBillSound(Request.Bill);
}

bool FDAStructureLedger::IsMoveAllowed(EDAStructureState From, EDAStructureState To, float Progress)
{
	const bool bComplete = Progress >= 1.f;
	switch (From)
	{
	case EDAStructureState::Building:
		// Finishing is progress's job, not a caller's.
		return To == EDAStructureState::Derelict;
	case EDAStructureState::Standing:
		return To == EDAStructureState::Derelict;
	case EDAStructureState::Derelict:
		return To == EDAStructureState::Ruined
			|| (To == EDAStructureState::Standing && bComplete)
			|| (To == EDAStructureState::Building && !bComplete);
	default:
		return false;
	}
}

EDAStructureResult FDAStructureLedger::RequestStructure(const FDAStructureRequest& Request, double Now, FDAStructureId& OutId)
{
	OutId = FDAStructureId();
	if (const FDAStructureId* Known = ByKey.Find(Request.CallerKey))
	{
		OutId = *Known;
		return EDAStructureResult::AlreadyExists;
	}
	if (!IsSound(Request) || FMath::Max(Request.PlotHalfExtent.X, Request.PlotHalfExtent.Y) > Limits.MaxPlotHalfExtent
		|| FMath::Min(Request.PlotHalfExtent.X, Request.PlotHalfExtent.Y) < Limits.MinPlotHalfExtent)
	{
		return EDAStructureResult::BadRequest;
	}
	if (Records.Num() >= Limits.MaxStructures)
	{
		return EDAStructureResult::LimitReached;
	}
	if (!IsFootprintClear(FDAFootprint(Request.Transform, Request.PlotHalfExtent)))
	{
		return EDAStructureResult::NotClear;
	}

	FDAStructureRecord Record;
	Record.View.Id = FDAStructureId(NextId++);
	Record.View.Request = Request;
	Record.View.Request.Transform = FTransform(FRotator(0.0, Request.Transform.Rotator().Yaw, 0.0), Request.Transform.GetLocation());
	Record.View.StakedAt = Now;
	Record.View.StateChangedAt = Now;
	if (Request.bStartStanding)
	{
		Record.View.State = EDAStructureState::Standing;
		Record.View.Progress = 1.f;
	}
	OutId = Record.View.Id;
	Index(Record);
	Records.Add(OutId, MoveTemp(Record));
	return EDAStructureResult::Ok;
}

EDAStructureResult FDAStructureLedger::FindForChange(FDAStructureId Id, FDAStructureRecord*& OutRecord)
{
	OutRecord = Records.Find(Id);
	if (!OutRecord)
	{
		return EDAStructureResult::UnknownStructure;
	}
	return OutRecord->View.Request.bProtected ? EDAStructureResult::Protected : EDAStructureResult::Ok;
}

void FDAStructureLedger::MoveTo(FDAStructureRecord& Record, EDAStructureState NewState, double Now)
{
	if (Record.View.State != NewState)
	{
		Record.View.State = NewState;
		Record.View.StateChangedAt = Now;
	}
}

void FDAStructureLedger::ApplyProgress(FDAStructureRecord& Record, float NewProgress, double Now)
{
	Record.View.Progress = FMath::Max(Record.View.Progress, FMath::Min(NewProgress, 1.f));
	if (Record.View.Progress >= 1.f)
	{
		MoveTo(Record, EDAStructureState::Standing, Now);
	}
	else if (Record.View.Progress > 0.f)
	{
		MoveTo(Record, EDAStructureState::Building, Now);
	}
}

EDAStructureResult FDAStructureLedger::SetProgress(FDAStructureId Id, float NewProgress, double Now)
{
	FDAStructureRecord* Record = nullptr;
	if (const EDAStructureResult Result = FindForChange(Id, Record); Result != EDAStructureResult::Ok)
	{
		return Result;
	}
	if (!FMath::IsFinite(NewProgress) || Record->View.Request.Bill.Num() > 0)
	{
		return EDAStructureResult::BadRequest;
	}
	if (Record->View.State != EDAStructureState::Staked && Record->View.State != EDAStructureState::Building)
	{
		return EDAStructureResult::BadStateChange;
	}
	ApplyProgress(*Record, NewProgress, Now);
	return EDAStructureResult::Ok;
}

EDAStructureResult FDAStructureLedger::DeliverMaterials(FDAStructureId Id, const TArray<FDAItemAmount>& Offered, double Now,
	TArray<FDAItemAmount>& OutAccepted)
{
	using namespace DAStructureLedgerPrivate;
	OutAccepted.Reset();
	FDAStructureRecord* Record = nullptr;
	if (const EDAStructureResult Result = FindForChange(Id, Record); Result != EDAStructureResult::Ok)
	{
		return Result;
	}
	FDAStructureView& View = Record->View;
	if (View.Request.Bill.Num() == 0)
	{
		return EDAStructureResult::BadRequest;
	}
	if (View.State != EDAStructureState::Staked && View.State != EDAStructureState::Building)
	{
		return EDAStructureResult::BadStateChange;
	}
	for (const FDAItemAmount& Offer : Offered)
	{
		if (Offer.Count <= 0)
		{
			return EDAStructureResult::BadRequest;
		}
	}

	for (const FDAItemAmount& Offer : Offered)
	{
		const FName Item = Offer.GetItemId();
		const int32 Take = FMath::Min(Offer.Count, CountOf(View.Request.Bill, Item) - CountOf(View.Delivered, Item));
		if (Take > 0)
		{
			AddTo(View.Delivered, Item, Take);
			AddTo(OutAccepted, Item, Take);
		}
	}

	int64 Needed = 0;
	int64 Have = 0;
	for (const FDAItemAmount& Line : View.Request.Bill)
	{
		Needed += Line.Count;
		Have += CountOf(View.Delivered, Line.GetItemId());
	}
	// Exactly 1 only when every last item is in, whatever the rounding.
	ApplyProgress(*Record, Have >= Needed ? 1.f : FMath::Min(static_cast<float>(static_cast<double>(Have) / static_cast<double>(Needed)), 0.9999f), Now);
	return EDAStructureResult::Ok;
}

EDAStructureResult FDAStructureLedger::SetState(FDAStructureId Id, EDAStructureState NewState, double Now)
{
	FDAStructureRecord* Record = nullptr;
	if (const EDAStructureResult Result = FindForChange(Id, Record); Result != EDAStructureResult::Ok)
	{
		return Result;
	}
	if (Record->View.State == NewState)
	{
		return EDAStructureResult::Ok;
	}
	if (!IsMoveAllowed(Record->View.State, NewState, Record->View.Progress))
	{
		return EDAStructureResult::BadStateChange;
	}
	MoveTo(*Record, NewState, Now);
	return EDAStructureResult::Ok;
}

EDAStructureResult FDAStructureLedger::ChangeIntegrity(FDAStructureId Id, float Delta, double Now)
{
	FDAStructureRecord* Record = nullptr;
	if (const EDAStructureResult Result = FindForChange(Id, Record); Result != EDAStructureResult::Ok)
	{
		return Result;
	}
	if (!FMath::IsFinite(Delta))
	{
		return EDAStructureResult::BadRequest;
	}
	if (Record->View.State == EDAStructureState::Staked || Record->View.State == EDAStructureState::Ruined)
	{
		return EDAStructureResult::BadStateChange;
	}
	Record->View.Integrity = FMath::Clamp(Record->View.Integrity + Delta, 0.f, 100.f);
	if (Record->View.Integrity <= 0.f)
	{
		MoveTo(*Record, EDAStructureState::Ruined, Now);
	}
	return EDAStructureResult::Ok;
}

EDAStructureResult FDAStructureLedger::SetOwner(FDAStructureId Id, EDAStructureOwnerKind OwnerKind, const FString& OwnerKey)
{
	FDAStructureRecord* Record = nullptr;
	if (const EDAStructureResult Result = FindForChange(Id, Record); Result != EDAStructureResult::Ok)
	{
		return Result;
	}
	if (OwnerKind > EDAStructureOwnerKind::Player || OwnerKey.Len() > MaxOwnerKeyLength
		|| (OwnerKind == EDAStructureOwnerKind::None) != OwnerKey.IsEmpty())
	{
		return EDAStructureResult::BadRequest;
	}
	Record->View.Request.OwnerKind = OwnerKind;
	Record->View.Request.OwnerKey = OwnerKey;
	return EDAStructureResult::Ok;
}

EDAStructureResult FDAStructureLedger::Clear(FDAStructureId Id)
{
	FDAStructureRecord* Record = nullptr;
	if (const EDAStructureResult Result = FindForChange(Id, Record); Result != EDAStructureResult::Ok)
	{
		return Result;
	}
	if (Record->View.State != EDAStructureState::Ruined && Record->View.State != EDAStructureState::Staked)
	{
		return EDAStructureResult::BadStateChange;
	}
	Unindex(*Record);
	Records.Remove(Id);
	return EDAStructureResult::Ok;
}

EDAStructureResult FDAStructureLedger::SetParts(FDAStructureId Id, const TArray<FDAStructurePart>& Parts, FString* OutReason)
{
	FDAStructureRecord* Record = nullptr;
	if (const EDAStructureResult Result = FindForChange(Id, Record); Result != EDAStructureResult::Ok)
	{
		return Result;
	}
	if (Record->View.State != EDAStructureState::Staked)
	{
		return EDAStructureResult::BadStateChange;
	}
	if (Parts.Num() > GetPieceLimit(*Record)
		|| NumParts - Record->Parts.Num() + Parts.Num() > Limits.MaxPartsOnServer)
	{
		return EDAStructureResult::LimitReached;
	}
	if (!FDAStructureParts::Validate(Parts, Record->View.Request.PlotHalfExtent, PartRules, OutReason))
	{
		return EDAStructureResult::BadRequest;
	}
	NumParts += Parts.Num() - Record->Parts.Num();
	Record->Parts = Parts;
	FDAStructureParts::SortByBuildOrder(Record->Parts);
	return EDAStructureResult::Ok;
}

int32 FDAStructureLedger::GetPieceLimit(const FDAStructureRecord& Record) const
{
	return FMath::Min(Limits.GetMaxParts(Record.View.Request.Purpose), FDAPartList::MaxPieces);
}

EDAStructureResult FDAStructureLedger::AddPart(FDAStructureId Id, const FDAStructurePart& NewPart, double Now, EDAPartProblem* OutProblem)
{
	FDAStructureRecord* Record = nullptr;
	if (const EDAStructureResult Result = FindForChange(Id, Record); Result != EDAStructureResult::Ok)
	{
		return Result;
	}
	FDAStructureView& View = Record->View;
	// A staked structure with pieces is a plan someone else is raising, and a standing one without is a whole house.
	const bool bEmptyPlot = View.State == EDAStructureState::Staked && Record->Parts.Num() == 0;
	const bool bHasPieces = View.State == EDAStructureState::Standing && Record->Parts.Num() > 0;
	if ((!bEmptyPlot && !bHasPieces) || View.Request.Bill.Num() > 0)
	{
		return EDAStructureResult::BadStateChange;
	}
	if (Record->Parts.Num() >= GetPieceLimit(*Record) || NumParts >= Limits.MaxPartsOnServer)
	{
		return EDAStructureResult::LimitReached;
	}
	const EDAPartProblem Problem = FDAStructureParts::CheckAdd(Record->Parts, NewPart, View.Request.PlotHalfExtent, PartRules);
	if (OutProblem)
	{
		*OutProblem = Problem;
	}
	if (Problem != EDAPartProblem::None)
	{
		return EDAStructureResult::BadRequest;
	}

	if (Record->Parts.Num() > 0 && Record->Parts.Last().BuildOrder == MAX_uint16)
	{
		// Years of rebuilding used the numbers up. They only matter relative to each other.
		for (int32 Index = 0; Index < Record->Parts.Num(); ++Index)
		{
			Record->Parts[Index].BuildOrder = static_cast<uint16>(Index);
		}
	}
	const uint16 Order = Record->Parts.Num() > 0 ? static_cast<uint16>(Record->Parts.Last().BuildOrder + 1) : 0;
	Record->Parts.Add(NewPart);
	Record->Parts.Last().BuildOrder = Order;
	++NumParts;
	ApplyProgress(*Record, 1.f, Now);
	return EDAStructureResult::Ok;
}

EDAStructureResult FDAStructureLedger::RemovePart(FDAStructureId Id, uint32 PackedPart, double Now, EDAPartProblem* OutProblem)
{
	FDAStructureRecord* Record = nullptr;
	if (const EDAStructureResult Result = FindForChange(Id, Record); Result != EDAStructureResult::Ok)
	{
		return Result;
	}
	if (Record->View.State != EDAStructureState::Standing || Record->View.Request.Bill.Num() > 0)
	{
		return EDAStructureResult::BadStateChange;
	}
	const int32 Index = Record->Parts.IndexOfByPredicate([PackedPart](const FDAStructurePart& Part) { return FDAPartList::Pack(Part) == PackedPart; });
	const EDAPartProblem Problem = FDAStructureParts::CheckRemove(Record->Parts, Index, PartRules);
	if (OutProblem)
	{
		*OutProblem = Problem;
	}
	if (Problem != EDAPartProblem::None)
	{
		return EDAStructureResult::BadRequest;
	}

	// The last piece takes its place and number, so two entries change for clients instead of everything behind it. The
	// order no longer matters once a structure stands.
	const uint16 Order = Record->Parts[Index].BuildOrder;
	Record->Parts.RemoveAtSwap(Index);
	if (Record->Parts.IsValidIndex(Index))
	{
		Record->Parts[Index].BuildOrder = Order;
	}
	--NumParts;
	if (Record->Parts.Num() == 0)
	{
		Record->View.Progress = 0.f;
		Record->View.Integrity = 100.f;
		MoveTo(*Record, EDAStructureState::Staked, Now);
	}
	return EDAStructureResult::Ok;
}

EDAStructureResult FDAStructureLedger::SetUpkeepPaidUntil(FDAStructureId Id, int64 PaidUntil)
{
	FDAStructureRecord* Record = nullptr;
	if (const EDAStructureResult Result = FindForChange(Id, Record); Result != EDAStructureResult::Ok)
	{
		return Result;
	}
	if (PaidUntil < 0)
	{
		return EDAStructureResult::BadRequest;
	}
	Record->View.UpkeepPaidUntil = PaidUntil;
	return EDAStructureResult::Ok;
}

void FDAStructureLedger::AdvanceUpkeepClock(int64 Now, int64 MaxGap)
{
	const int64 Gap = Now - UpkeepClock;
	if (UpkeepClock > 0 && Gap > MaxGap)
	{
		for (TPair<FDAStructureId, FDAStructureRecord>& Pair : Records)
		{
			int64& PaidUntil = Pair.Value.View.UpkeepPaidUntil;
			PaidUntil += PaidUntil > 0 ? Gap : 0;
		}
	}
	UpkeepClock = Now;
}

const FDAStructureRecord* FDAStructureLedger::FindByKey(FName CallerKey) const
{
	const FDAStructureId* Id = ByKey.Find(CallerKey);
	return Id ? Records.Find(*Id) : nullptr;
}

void FDAStructureLedger::GetInRegion(FName Region, TArray<const FDAStructureRecord*>& OutRecords) const
{
	OutRecords.Reset();
	if (const TArray<FDAStructureId>* Ids = ByRegion.Find(Region))
	{
		for (const FDAStructureId& Id : *Ids)
		{
			OutRecords.Add(Records.Find(Id));
		}
	}
	OutRecords.Sort([](const FDAStructureRecord& A, const FDAStructureRecord& B) { return A.View.Id.Value < B.View.Id.Value; });
}

void FDAStructureLedger::GetAll(TArray<const FDAStructureRecord*>& OutRecords) const
{
	OutRecords.Reset(Records.Num());
	for (const TPair<FDAStructureId, FDAStructureRecord>& Pair : Records)
	{
		OutRecords.Add(&Pair.Value);
	}
	OutRecords.Sort([](const FDAStructureRecord& A, const FDAStructureRecord& B) { return A.View.Id.Value < B.View.Id.Value; });
}

bool FDAStructureLedger::IsFootprintClear(const FDAFootprint& Footprint, FName* OutBlocker) const
{
	FName Blocker;
	for (const TPair<FName, FDAFootprint>& Pair : KeepClear)
	{
		if (Pair.Value.Overlaps(Footprint))
		{
			Blocker = Pair.Key;
			break;
		}
	}
	if (Blocker.IsNone())
	{
		ForEachTile(Footprint, [this, &Footprint, &Blocker](const FIntPoint& Tile)
		{
			const TArray<FDAStructureId>* Ids = Blocker.IsNone() ? ByTile.Find(Tile) : nullptr;
			if (!Ids)
			{
				return;
			}
			for (const FDAStructureId& Id : *Ids)
			{
				const FDAStructureRequest& Other = Records.FindChecked(Id).View.Request;
				if (FDAFootprint(Other.Transform, Other.PlotHalfExtent).Overlaps(Footprint))
				{
					Blocker = Other.CallerKey;
					return;
				}
			}
		});
	}
	if (OutBlocker)
	{
		*OutBlocker = Blocker;
	}
	return Blocker.IsNone();
}

void FDAStructureLedger::ForEachTile(const FDAFootprint& Footprint, TFunctionRef<void(const FIntPoint&)> Visit)
{
	using namespace DAStructureLedgerPrivate;
	const double Radius = Footprint.GetRadius();
	const int32 MinX = FMath::FloorToInt32((Footprint.Middle.X - Radius) / TileSize);
	const int32 MaxX = FMath::FloorToInt32((Footprint.Middle.X + Radius) / TileSize);
	const int32 MinY = FMath::FloorToInt32((Footprint.Middle.Y - Radius) / TileSize);
	const int32 MaxY = FMath::FloorToInt32((Footprint.Middle.Y + Radius) / TileSize);
	for (int32 X = MinX; X <= MaxX; ++X)
	{
		for (int32 Y = MinY; Y <= MaxY; ++Y)
		{
			Visit(FIntPoint(X, Y));
		}
	}
}

void FDAStructureLedger::Index(const FDAStructureRecord& Record)
{
	const FDAStructureRequest& Request = Record.View.Request;
	const FDAStructureId Id = Record.View.Id;
	ByKey.Add(Request.CallerKey, Id);
	if (!Request.Region.IsNone())
	{
		ByRegion.FindOrAdd(Request.Region).Add(Id);
	}
	ForEachTile(FDAFootprint(Request.Transform, Request.PlotHalfExtent), [this, Id](const FIntPoint& Tile) { ByTile.FindOrAdd(Tile).Add(Id); });
	NumParts += Record.Parts.Num();
}

void FDAStructureLedger::Unindex(const FDAStructureRecord& Record)
{
	const FDAStructureRequest& Request = Record.View.Request;
	const FDAStructureId Id = Record.View.Id;
	ByKey.Remove(Request.CallerKey);
	if (TArray<FDAStructureId>* Ids = ByRegion.Find(Request.Region))
	{
		Ids->Remove(Id);
	}
	ForEachTile(FDAFootprint(Request.Transform, Request.PlotHalfExtent), [this, Id](const FIntPoint& Tile)
	{
		if (TArray<FDAStructureId>* Ids = ByTile.Find(Tile))
		{
			Ids->Remove(Id);
		}
	});
	NumParts -= Record.Parts.Num();
}

void FDAStructureLedger::Restore(TArray<FDAStructureRecord>&& InRecords, int64 InNextId, int64 InUpkeepClock)
{
	Records.Reset();
	ByKey.Reset();
	ByRegion.Reset();
	ByTile.Reset();
	NumParts = 0;
	NextId = InNextId;
	UpkeepClock = InUpkeepClock;
	for (FDAStructureRecord& Record : InRecords)
	{
		Index(Record);
		const FDAStructureId Id = Record.View.Id;
		FDAStructureParts::SortByBuildOrder(Record.Parts);
		Records.Add(Id, MoveTemp(Record));
	}
	InRecords.Reset();
}

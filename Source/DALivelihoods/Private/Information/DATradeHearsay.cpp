// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Information/DATradeHearsay.h"
#include "Market/DARegionalMarket.h"
#include "Misc/Crc.h"
#include "Persistence/DASaveCodec.h"

namespace DATradeHearsayPrivate
{
	constexpr double TimeEpsilon = 1.0e-6;
	constexpr int64 MaxPrice = FDARegionalMarket::HardMaxUnitPrice;

	/** A hash that is the same on every run (FName hashes are not: they follow the name table). */
	uint32 StableHash(FName Name)
	{
		return FCrc::StrCrc32(*Name.ToString().ToLower());
	}

	uint32 Mix(uint32 A, uint32 B)
	{
		// Murmur-style finaliser over a combine, so neighbouring inputs give unrelated outputs.
		uint32 H = A ^ (B + 0x9E3779B9u + (A << 6) + (A >> 2));
		H ^= H >> 16;
		H *= 0x85EBCA6Bu;
		H ^= H >> 13;
		H *= 0xC2B2AE35u;
		H ^= H >> 16;
		return H;
	}

	bool NameLess(FName A, FName B)
	{
		return A.Compare(B) < 0;
	}

	bool PacketLess(const FDAHearsayPacket& A, const FDAHearsayPacket& B)
	{
		if (A.ArrivesAtHours != B.ArrivesAtHours)
		{
			return A.ArrivesAtHours < B.ArrivesAtHours;
		}
		if (A.ToRegion != B.ToRegion)
		{
			return NameLess(A.ToRegion, B.ToRegion);
		}
		if (A.Entry.SourceRegion != B.Entry.SourceRegion)
		{
			return NameLess(A.Entry.SourceRegion, B.Entry.SourceRegion);
		}
		if (A.Entry.ItemId != B.Entry.ItemId)
		{
			return NameLess(A.Entry.ItemId, B.Entry.ItemId);
		}
		if (A.Entry.Hops != B.Entry.Hops)
		{
			return A.Entry.Hops < B.Entry.Hops;
		}
		return NameLess(A.FromRegion, B.FromRegion);
	}

	void WriteHours(FDASaveWriter& W, double Value)
	{
		uint64 Bits = 0;
		FMemory::Memcpy(&Bits, &Value, sizeof(Bits));
		W.WriteU64(Bits);
	}

	bool ReadHours(FDASaveReader& R, double& Out)
	{
		uint64 Bits = 0;
		if (!R.ReadU64(Bits))
		{
			return false;
		}
		FMemory::Memcpy(&Out, &Bits, sizeof(Out));
		return FMath::IsFinite(Out) && Out >= 0.0;
	}

	void WriteEntry(FDASaveWriter& W, const FDAHearsayEntry& E)
	{
		W.WriteName(E.SourceRegion);
		W.WriteName(E.ItemId);
		W.WriteI64(E.Price);
		W.WriteU8(static_cast<uint8>(E.Basis));
		WriteHours(W, E.ObservedAtHours);
		WriteHours(W, E.HeardAtHours);
		W.WriteI32(E.Hops);
	}

	bool ReadEntry(FDASaveReader& R, FDAHearsayEntry& E)
	{
		uint8 Basis = 0;
		if (!R.ReadName(E.SourceRegion) || !R.ReadName(E.ItemId) || !R.ReadI64(E.Price) || !R.ReadU8(Basis)
			|| !ReadHours(R, E.ObservedAtHours) || !ReadHours(R, E.HeardAtHours) || !R.ReadI32(E.Hops))
		{
			return false;
		}
		if (E.SourceRegion.IsNone() || E.ItemId.IsNone() || E.Price <= 0 || E.Price > MaxPrice
			|| Basis > static_cast<uint8>(EDAPriceBasis::Offered) || E.Hops < 1 || E.Hops > 64
			|| E.HeardAtHours + TimeEpsilon < E.ObservedAtHours)
		{
			return false;
		}
		E.Basis = static_cast<EDAPriceBasis>(Basis);
		return true;
	}

	/** Bytes one saved entry takes at least: two names (length prefix each), price, basis, two times, hops. */
	constexpr int32 MinEntryBytes = 4 + 4 + 8 + 1 + 8 + 8 + 4;
}

// ---- Snapshot ----

FDAMarketSnapshot FDAMarketSnapshot::Take(const FDARegionalMarket& Market, double NowHours, int32 MaxItems, int32 Rotation)
{
	FDAMarketSnapshot Snapshot;
	Snapshot.Region = Market.GetRegionId();
	Snapshot.TakenAtHours = NowHours;
	if (MaxItems <= 0)
	{
		return Snapshot;
	}

	// Every listed item with a price, in ID order (GetListings pages in ID order).
	TArray<FDAPriceNote> Priced;
	for (int32 Offset = 0;; Offset += FDARegionalMarket::MaxListingsPerQuery)
	{
		const TArray<FDAMarketListing> Page = Market.GetListings(Offset, FDARegionalMarket::MaxListingsPerQuery);
		for (const FDAMarketListing& Listing : Page)
		{
			FDAPriceNote Note;
			Note.ItemId = Listing.ItemId;
			if (Listing.LastTradePrice > 0)
			{
				Note.Price = Listing.LastTradePrice;
				Note.Basis = EDAPriceBasis::LastTrade;
			}
			else if (Listing.BestAsk > 0)
			{
				Note.Price = Listing.BestAsk;
				Note.Basis = EDAPriceBasis::Asking;
			}
			else if (Listing.BestBid > 0)
			{
				Note.Price = Listing.BestBid;
				Note.Basis = EDAPriceBasis::Offered;
			}
			if (Note.Price > 0 && !Note.ItemId.IsNone())
			{
				Priced.Add(Note);
			}
		}
		if (Page.Num() < FDARegionalMarket::MaxListingsPerQuery)
		{
			break;
		}
	}

	const int32 Num = Priced.Num();
	if (Num == 0)
	{
		return Snapshot;
	}
	const int32 Take = FMath::Min(MaxItems, Num);
	const int64 Start = (static_cast<int64>(FMath::Max(0, Rotation)) * MaxItems) % Num;
	for (int32 Index = 0; Index < Take; ++Index)
	{
		Snapshot.Notes.Add(Priced[static_cast<int32>((Start + Index) % Num)]);
	}
	return Snapshot;
}

// ---- Routes ----

void FDATradeHearsayNetwork::SetRoutes(TConstArrayView<FDATradeRoute> Routes)
{
	Legs.Reset();
	auto AddLeg = [this](FName From, FName To, double Hours)
	{
		TArray<TPair<FName, double>>& Out = Legs.FindOrAdd(From);
		for (TPair<FName, double>& Existing : Out)
		{
			if (Existing.Key == To)
			{
				Existing.Value = FMath::Min(Existing.Value, Hours);
				return;
			}
		}
		Out.Emplace(To, Hours);
	};
	for (const FDATradeRoute& Route : Routes)
	{
		if (Route.FromRegion.IsNone() || Route.ToRegion.IsNone() || Route.FromRegion == Route.ToRegion)
		{
			continue;
		}
		const double Hours = FMath::Max(0.1, static_cast<double>(Route.TravelWorldHours));
		AddLeg(Route.FromRegion, Route.ToRegion, Hours);
		if (Route.bBothWays)
		{
			AddLeg(Route.ToRegion, Route.FromRegion, Hours);
		}
	}
	for (TPair<FName, TArray<TPair<FName, double>>>& Pair : Legs)
	{
		Pair.Value.Sort([](const TPair<FName, double>& A, const TPair<FName, double>& B) { return DATradeHearsayPrivate::NameLess(A.Key, B.Key); });
	}
}

TArray<TPair<FName, double>> FDATradeHearsayNetwork::GetNeighbours(FName Region) const
{
	const TArray<TPair<FName, double>>* Found = Legs.Find(Region);
	return Found ? *Found : TArray<TPair<FName, double>>();
}

int32 FDATradeHearsayNetwork::NumRoutes() const
{
	int32 Count = 0;
	for (const TPair<FName, TArray<TPair<FName, double>>>& Pair : Legs)
	{
		Count += Pair.Value.Num();
	}
	return Count;
}

// ---- Sending news ----

bool FDATradeHearsayNetwork::Enqueue(const FDAHearsayPacket& Packet, const FDATradeHearsayRules& Rules)
{
	if (InTransit.Num() >= FMath::Max(16, Rules.MaxInTransit))
	{
		return false;
	}
	InTransit.Add(Packet);
	return true;
}

int32 FDATradeHearsayNetwork::Dispatch(const FDAMarketSnapshot& Snapshot, const FDATradeHearsayRules& Rules)
{
	const TArray<TPair<FName, double>>* Out = Legs.Find(Snapshot.Region);
	if (!Out || Snapshot.Region.IsNone())
	{
		return 0;
	}
	int32 Sent = 0;
	for (const TPair<FName, double>& Leg : *Out)
	{
		for (const FDAPriceNote& Note : Snapshot.Notes)
		{
			if (Note.ItemId.IsNone() || Note.Price <= 0)
			{
				continue;
			}
			FDAHearsayPacket Packet;
			Packet.ToRegion = Leg.Key;
			Packet.FromRegion = Snapshot.Region;
			Packet.ArrivesAtHours = Snapshot.TakenAtHours + Leg.Value;
			Packet.Entry.SourceRegion = Snapshot.Region;
			Packet.Entry.ItemId = Note.ItemId;
			Packet.Entry.Price = FMath::Min(Note.Price, DATradeHearsayPrivate::MaxPrice);
			Packet.Entry.Basis = Note.Basis;
			Packet.Entry.ObservedAtHours = Snapshot.TakenAtHours;
			Packet.Entry.HeardAtHours = Packet.ArrivesAtHours;
			Packet.Entry.Hops = 1;
			if (Enqueue(Packet, Rules))
			{
				++Sent;
			}
		}
	}
	return Sent;
}

int32 FDATradeHearsayNetwork::CarryByTraveller(const FDAMarketSnapshot& Snapshot, FName ToRegion, double NowHours, const FDATradeHearsayRules& Rules)
{
	if (Snapshot.Region.IsNone() || ToRegion.IsNone() || Snapshot.Region == ToRegion)
	{
		return 0;
	}
	int32 Queued = 0;
	for (const FDAPriceNote& Note : Snapshot.Notes)
	{
		if (Note.ItemId.IsNone() || Note.Price <= 0)
		{
			continue;
		}
		FDAHearsayPacket Packet;
		Packet.ToRegion = ToRegion;
		Packet.FromRegion = Snapshot.Region;
		Packet.ArrivesAtHours = FMath::Max(NowHours, Snapshot.TakenAtHours);
		Packet.Entry.SourceRegion = Snapshot.Region;
		Packet.Entry.ItemId = Note.ItemId;
		Packet.Entry.Price = FMath::Min(Note.Price, DATradeHearsayPrivate::MaxPrice);
		Packet.Entry.Basis = Note.Basis;
		Packet.Entry.ObservedAtHours = Snapshot.TakenAtHours;
		Packet.Entry.HeardAtHours = Packet.ArrivesAtHours;
		Packet.Entry.Hops = 1;
		if (Enqueue(Packet, Rules))
		{
			++Queued;
		}
	}
	return Queued;
}

// ---- Delivery ----

bool FDATradeHearsayNetwork::Merge(FName Region, const FDAHearsayEntry& Entry, const FDATradeHearsayRules& Rules)
{
	using namespace DATradeHearsayPrivate;
	if (Region.IsNone() || Entry.SourceRegion == Region)
	{
		// Nobody needs a rumour about the market they are standing in.
		return false;
	}
	TArray<FDAHearsayEntry>& Board = Boards.FindOrAdd(Region);
	for (FDAHearsayEntry& Existing : Board)
	{
		if (Existing.SourceRegion == Entry.SourceRegion && Existing.ItemId == Entry.ItemId)
		{
			const bool bNewer = Entry.ObservedAtHours > Existing.ObservedAtHours + TimeEpsilon;
			const bool bSameButCloser = FMath::Abs(Entry.ObservedAtHours - Existing.ObservedAtHours) <= TimeEpsilon && Entry.Hops < Existing.Hops;
			if (!bNewer && !bSameButCloser)
			{
				return false;
			}
			Existing = Entry;
			return true;
		}
	}
	Board.Add(Entry);
	const int32 Cap = FMath::Max(1, Rules.MaxEntriesPerRegion);
	if (Board.Num() > Cap)
	{
		// Forget the oldest word first; ties by source then item, so it replays.
		Board.Sort([](const FDAHearsayEntry& A, const FDAHearsayEntry& B)
		{
			if (A.ObservedAtHours != B.ObservedAtHours)
			{
				return A.ObservedAtHours > B.ObservedAtHours;
			}
			if (A.SourceRegion != B.SourceRegion)
			{
				return NameLess(A.SourceRegion, B.SourceRegion);
			}
			return NameLess(A.ItemId, B.ItemId);
		});
		const bool bKeptNew = Board.IndexOfByPredicate([&Entry](const FDAHearsayEntry& E)
		{
			return E.SourceRegion == Entry.SourceRegion && E.ItemId == Entry.ItemId;
		}) < Cap;
		Board.SetNum(Cap);
		return bKeptNew;
	}
	return true;
}

void FDATradeHearsayNetwork::Forward(FName AtRegion, FName CameFrom, const FDAHearsayEntry& Entry, double ArrivedAt,
	const FDATradeHearsayRules& Rules, FDAHearsayAdvanceStats& Stats)
{
	if (Entry.Hops >= FMath::Max(1, Rules.MaxHops))
	{
		return;
	}
	const TArray<TPair<FName, double>>* Out = Legs.Find(AtRegion);
	if (!Out)
	{
		return;
	}
	const int32 NewHops = Entry.Hops + 1;
	const int64 Retold = RetellPrice(Entry.Price, Entry, NewHops, Rules);
	for (const TPair<FName, double>& Leg : *Out)
	{
		if (Leg.Key == CameFrom || Leg.Key == Entry.SourceRegion)
		{
			continue;
		}
		FDAHearsayPacket Packet;
		Packet.ToRegion = Leg.Key;
		Packet.FromRegion = AtRegion;
		Packet.ArrivesAtHours = ArrivedAt + FMath::Max(0.0, static_cast<double>(Rules.RelayDelayWorldHours)) + Leg.Value;
		Packet.Entry = Entry;
		Packet.Entry.Price = Retold;
		Packet.Entry.Hops = NewHops;
		Packet.Entry.HeardAtHours = Packet.ArrivesAtHours;
		if (Enqueue(Packet, Rules))
		{
			++Stats.Forwarded;
		}
		else
		{
			++Stats.Dropped;
		}
	}
}

FDAHearsayAdvanceStats FDATradeHearsayNetwork::Advance(double NowHours, const FDATradeHearsayRules& Rules)
{
	using namespace DATradeHearsayPrivate;
	FDAHearsayAdvanceStats Stats;
	const double ForgetAfter = FMath::Max(1.0, static_cast<double>(Rules.ForgetAfterWorldHours));

	// Deliver in a fixed order until nothing more is due. Forwarded news can itself be due (short roads, a long gap since
	// the last Advance), which is why this loops; every pass raises Hops, so it ends within MaxHops passes.
	for (int32 Pass = 0; Pass < 64; ++Pass)
	{
		TArray<FDAHearsayPacket> Due;
		for (int32 Index = InTransit.Num() - 1; Index >= 0; --Index)
		{
			if (InTransit[Index].ArrivesAtHours <= NowHours + TimeEpsilon)
			{
				Due.Add(InTransit[Index]);
				InTransit.RemoveAtSwap(Index, 1, EAllowShrinking::No);
			}
		}
		if (Due.IsEmpty())
		{
			break;
		}
		Due.Sort(&PacketLess);
		for (const FDAHearsayPacket& Packet : Due)
		{
			++Stats.Delivered;
			if (NowHours - Packet.Entry.ObservedAtHours > ForgetAfter)
			{
				++Stats.Forgotten;
				continue;
			}
			if (Merge(Packet.ToRegion, Packet.Entry, Rules))
			{
				++Stats.Learned;
				Forward(Packet.ToRegion, Packet.FromRegion, Packet.Entry, Packet.ArrivesAtHours, Rules, Stats);
			}
			else
			{
				++Stats.Ignored;
			}
		}
	}

	// Forget old word everywhere, and news on the road that will be too old to repeat by the time it lands.
	for (TPair<FName, TArray<FDAHearsayEntry>>& Pair : Boards)
	{
		Stats.Forgotten += Pair.Value.RemoveAll([NowHours, ForgetAfter](const FDAHearsayEntry& E)
		{
			return NowHours - E.ObservedAtHours > ForgetAfter;
		});
	}
	for (auto It = Boards.CreateIterator(); It; ++It)
	{
		if (It.Value().IsEmpty())
		{
			It.RemoveCurrent();
		}
	}
	Stats.Forgotten += InTransit.RemoveAll([ForgetAfter](const FDAHearsayPacket& P)
	{
		return P.ArrivesAtHours - P.Entry.ObservedAtHours > ForgetAfter;
	});
	return Stats;
}

// ---- Asking ----

void FDATradeHearsayNetwork::Query(FName Region, double NowHours, const FDATradeHearsayRules& Rules, TArray<FDAHearsayReport>& OutReports,
	FName ItemFilter, int32 MaxReports) const
{
	using namespace DATradeHearsayPrivate;
	OutReports.Reset();
	const TArray<FDAHearsayEntry>* Board = Boards.Find(Region);
	if (!Board)
	{
		return;
	}
	const double ForgetAfter = FMath::Max(1.0, static_cast<double>(Rules.ForgetAfterWorldHours));
	for (const FDAHearsayEntry& Entry : *Board)
	{
		// Only what has actually arrived by now, and is not past remembering.
		if (Entry.HeardAtHours > NowHours + TimeEpsilon || NowHours - Entry.ObservedAtHours > ForgetAfter)
		{
			continue;
		}
		if (!ItemFilter.IsNone() && Entry.ItemId != ItemFilter)
		{
			continue;
		}
		FDAHearsayReport& Report = OutReports.AddDefaulted_GetRef();
		Report.SourceRegion = Entry.SourceRegion;
		Report.ItemId = Entry.ItemId;
		Report.Price = Entry.Price;
		Report.Basis = Entry.Basis;
		Report.AgeHours = FMath::Max(0.0, NowHours - Entry.ObservedAtHours);
		Report.Hops = Entry.Hops;
		Report.Freshness = GetFreshness(Report.AgeHours, Rules);
	}
	OutReports.Sort([](const FDAHearsayReport& A, const FDAHearsayReport& B)
	{
		if (A.AgeHours != B.AgeHours)
		{
			return A.AgeHours < B.AgeHours;
		}
		if (A.SourceRegion != B.SourceRegion)
		{
			return NameLess(A.SourceRegion, B.SourceRegion);
		}
		return NameLess(A.ItemId, B.ItemId);
	});
	if (MaxReports > 0 && OutReports.Num() > MaxReports)
	{
		OutReports.SetNum(MaxReports);
	}
}

int32 FDATradeHearsayNetwork::NumEntries(FName Region) const
{
	const TArray<FDAHearsayEntry>* Board = Boards.Find(Region);
	return Board ? Board->Num() : 0;
}

// ---- Words ----

int64 FDATradeHearsayNetwork::RetellPrice(int64 Price, const FDAHearsayEntry& Entry, int32 NewHops, const FDATradeHearsayRules& Rules)
{
	using namespace DATradeHearsayPrivate;
	const int64 Clean = FMath::Clamp<int64>(Price, 1, MaxPrice);
	const int32 Blur = FMath::Clamp(Rules.BlurBasisPointsPerHop, 0, 5000);
	if (Blur == 0)
	{
		return Clean;
	}
	uint32 H = Mix(static_cast<uint32>(Rules.Seed), StableHash(Entry.SourceRegion));
	H = Mix(H, StableHash(Entry.ItemId));
	H = Mix(H, static_cast<uint32>(FMath::FloorToInt64(Entry.ObservedAtHours * 60.0) & 0xFFFFFFFF));
	H = Mix(H, static_cast<uint32>(NewHops));
	// -10000..10000 of the blur.
	const int64 Swing = static_cast<int64>(H % 20001u) - 10000;
	const int64 Delta = (Clean * Blur / 10000) * Swing / 10000;
	return RoundForSpeech(FMath::Clamp<int64>(Clean + Delta, 1, MaxPrice));
}

int64 FDATradeHearsayNetwork::RoundForSpeech(int64 Price)
{
	const int64 P = FMath::Max<int64>(1, Price);
	int64 Step = 1;
	if (P >= 10000)
	{
		Step = 100;
	}
	else if (P >= 1000)
	{
		Step = 10;
	}
	else if (P >= 100)
	{
		Step = 5;
	}
	const int64 Rounded = ((P + Step / 2) / Step) * Step;
	return FMath::Clamp<int64>(Rounded, 1, DATradeHearsayPrivate::MaxPrice);
}

EDAHearsayFreshness FDATradeHearsayNetwork::GetFreshness(double AgeHours, const FDATradeHearsayRules& Rules)
{
	if (AgeHours <= Rules.FreshWorldHours)
	{
		return EDAHearsayFreshness::Fresh;
	}
	return AgeHours <= Rules.StaleWorldHours ? EDAHearsayFreshness::Recent : EDAHearsayFreshness::Stale;
}

FString FDATradeHearsayNetwork::FormatReport(const FDAHearsayReport& Report, const FString& RegionName, const FString& ItemName)
{
	FString When;
	if (Report.AgeHours < 1.0)
	{
		When = TEXT("Within the hour");
	}
	else if (Report.AgeHours < 36.0)
	{
		const int32 Hours = FMath::Max(1, FMath::RoundToInt(Report.AgeHours));
		When = Hours == 1 ? FString(TEXT("An hour back")) : FString::Printf(TEXT("%d hours back"), Hours);
	}
	else
	{
		const int32 Days = FMath::Max(2, FMath::RoundToInt(Report.AgeHours / 24.0));
		When = FString::Printf(TEXT("%d days back"), Days);
	}

	FString What;
	switch (Report.Basis)
	{
	case EDAPriceBasis::Asking: What = FString::Printf(TEXT("sellers were asking %lld coin for %s"), Report.Price, *ItemName); break;
	case EDAPriceBasis::Offered: What = FString::Printf(TEXT("buyers were offering %lld coin for %s"), Report.Price, *ItemName); break;
	default: What = FString::Printf(TEXT("%s fetched %lld coin"), *ItemName, Report.Price); break;
	}

	const TCHAR* Hedge = Report.Hops <= 1 ? TEXT("") : (Report.Hops == 2 ? TEXT(", or so I was told") : TEXT(", if the tale is true"));
	return FString::Printf(TEXT("%s, %s at %s%s."), *When, *What, *RegionName, Hedge);
}

FString FDATradeHearsayNetwork::PrettyRegionName(FName RegionId)
{
	FString Raw = RegionId.ToString();
	Raw.RemoveFromStart(TEXT("MarketRegion_"));
	FString Out;
	for (int32 Index = 0; Index < Raw.Len(); ++Index)
	{
		const TCHAR C = Raw[Index];
		if (C == TCHAR('_'))
		{
			Out.AppendChar(TCHAR(' '));
			continue;
		}
		if (Index > 0 && FChar::IsUpper(C) && FChar::IsLower(Raw[Index - 1]))
		{
			Out.AppendChar(TCHAR(' '));
		}
		Out.AppendChar(C);
	}
	return Out;
}

// ---- Saving ----

void FDATradeHearsayNetwork::Write(FDASaveWriter& Writer) const
{
	using namespace DATradeHearsayPrivate;
	TArray<FName> Regions;
	Boards.GetKeys(Regions);
	Regions.Sort(&NameLess);
	Writer.WriteI32(Regions.Num());
	for (const FName Region : Regions)
	{
		TArray<FDAHearsayEntry> Sorted = Boards[Region];
		Sorted.Sort([](const FDAHearsayEntry& A, const FDAHearsayEntry& B)
		{
			if (A.SourceRegion != B.SourceRegion)
			{
				return NameLess(A.SourceRegion, B.SourceRegion);
			}
			return NameLess(A.ItemId, B.ItemId);
		});
		Writer.WriteName(Region);
		Writer.WriteI32(Sorted.Num());
		for (const FDAHearsayEntry& Entry : Sorted)
		{
			WriteEntry(Writer, Entry);
		}
	}
	TArray<FDAHearsayPacket> Packets = InTransit;
	Packets.Sort(&PacketLess);
	Writer.WriteI32(Packets.Num());
	for (const FDAHearsayPacket& Packet : Packets)
	{
		Writer.WriteName(Packet.ToRegion);
		Writer.WriteName(Packet.FromRegion);
		WriteHours(Writer, Packet.ArrivesAtHours);
		WriteEntry(Writer, Packet.Entry);
	}
}

bool FDATradeHearsayNetwork::Read(FDASaveReader& Reader, FString& OutError)
{
	using namespace DATradeHearsayPrivate;
	TMap<FName, TArray<FDAHearsayEntry>> LoadedBoards;
	TArray<FDAHearsayPacket> LoadedPackets;
	int32 TotalEntries = 0;

	int32 NumRegions = 0;
	if (!Reader.ReadCount(NumRegions, 8) || NumRegions > MaxSavedRegions)
	{
		OutError = TEXT("hearsay: bad region count");
		return false;
	}
	for (int32 RegionIndex = 0; RegionIndex < NumRegions; ++RegionIndex)
	{
		FName Region;
		int32 NumEntriesHere = 0;
		if (!Reader.ReadName(Region) || Region.IsNone() || LoadedBoards.Contains(Region) || !Reader.ReadCount(NumEntriesHere, MinEntryBytes))
		{
			OutError = TEXT("hearsay: bad region");
			return false;
		}
		TotalEntries += NumEntriesHere;
		if (TotalEntries > MaxSavedEntries)
		{
			OutError = TEXT("hearsay: too many entries");
			return false;
		}
		TArray<FDAHearsayEntry>& Board = LoadedBoards.Add(Region);
		Board.Reserve(NumEntriesHere);
		for (int32 EntryIndex = 0; EntryIndex < NumEntriesHere; ++EntryIndex)
		{
			FDAHearsayEntry Entry;
			if (!ReadEntry(Reader, Entry) || Entry.SourceRegion == Region)
			{
				OutError = TEXT("hearsay: bad entry");
				return false;
			}
			const bool bDuplicate = Board.ContainsByPredicate([&Entry](const FDAHearsayEntry& E)
			{
				return E.SourceRegion == Entry.SourceRegion && E.ItemId == Entry.ItemId;
			});
			if (bDuplicate)
			{
				OutError = TEXT("hearsay: duplicate entry");
				return false;
			}
			Board.Add(Entry);
		}
	}

	int32 NumPackets = 0;
	if (!Reader.ReadCount(NumPackets, 8 + 8 + MinEntryBytes) || NumPackets > MaxSavedEntries)
	{
		OutError = TEXT("hearsay: bad packet count");
		return false;
	}
	LoadedPackets.Reserve(NumPackets);
	for (int32 Index = 0; Index < NumPackets; ++Index)
	{
		FDAHearsayPacket Packet;
		if (!Reader.ReadName(Packet.ToRegion) || !Reader.ReadName(Packet.FromRegion) || !ReadHours(Reader, Packet.ArrivesAtHours)
			|| !ReadEntry(Reader, Packet.Entry) || Packet.ToRegion.IsNone() || Packet.ToRegion == Packet.Entry.SourceRegion)
		{
			OutError = TEXT("hearsay: bad packet");
			return false;
		}
		LoadedPackets.Add(Packet);
	}

	Boards = MoveTemp(LoadedBoards);
	InTransit = MoveTemp(LoadedPackets);
	return true;
}

void FDATradeHearsayNetwork::ClampToNow(double NowHours)
{
	const double Now = FMath::Max(0.0, NowHours);
	for (TPair<FName, TArray<FDAHearsayEntry>>& Pair : Boards)
	{
		for (FDAHearsayEntry& Entry : Pair.Value)
		{
			Entry.ObservedAtHours = FMath::Min(Entry.ObservedAtHours, Now);
			Entry.HeardAtHours = FMath::Min(Entry.HeardAtHours, Now);
		}
	}
	for (FDAHearsayPacket& Packet : InTransit)
	{
		// News still on the road keeps its remaining trip, measured from the new now.
		const double Remaining = FMath::Max(0.0, Packet.ArrivesAtHours - Packet.Entry.ObservedAtHours);
		if (Packet.Entry.ObservedAtHours > Now)
		{
			Packet.Entry.ObservedAtHours = Now;
			Packet.ArrivesAtHours = Now + Remaining;
			Packet.Entry.HeardAtHours = Packet.ArrivesAtHours;
		}
	}
}

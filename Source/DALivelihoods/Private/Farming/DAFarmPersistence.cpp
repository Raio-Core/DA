// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Farming/DAFarmPersistence.h"
#include "Persistence/DASaveCodec.h"

namespace DAFarmPersistencePrivate
{
	bool Fail(FString& OutError, const TCHAR* Reason)
	{
		OutError = Reason;
		return false;
	}

	bool Finite01(float V) { return FMath::IsFinite(V) && V >= 0.f && V <= 1.f; }
	bool FiniteNonNeg(float V) { return FMath::IsFinite(V) && V >= 0.f; }

	void WriteVector(FDASaveWriter& W, const FVector& V)
	{
		W.WriteFloat(static_cast<float>(V.X));
		W.WriteFloat(static_cast<float>(V.Y));
		W.WriteFloat(static_cast<float>(V.Z));
	}

	bool ReadVector(FDASaveReader& R, FVector& Out)
	{
		float X = 0.f, Y = 0.f, Z = 0.f;
		if (!R.ReadFloat(X) || !R.ReadFloat(Y) || !R.ReadFloat(Z) || !FMath::IsFinite(X) || !FMath::IsFinite(Y) || !FMath::IsFinite(Z))
		{
			return false;
		}
		Out = FVector(X, Y, Z);
		return true;
	}
}

void DAFarmPersistence::Write(const TArray<FDAFarmPlot>& Plots, const TArray<FDAAnimalPen>& Pens, TArray<uint8>& OutData)
{
	using namespace DAFarmPersistencePrivate;
	FDASaveWriter W;
	W.WriteI32(Plots.Num());
	for (const FDAFarmPlot& P : Plots)
	{
		W.WriteName(P.Key);
		W.WriteU8(static_cast<uint8>(P.Ownership));
		W.WriteName(P.Region);
		WriteVector(W, P.Location);
		W.WriteI64(P.Owner.Value);
		W.WriteName(P.CropId);
		W.WriteU8(static_cast<uint8>(P.State));
		W.WriteFloat(P.Growth);
		W.WriteFloat(P.Care);
		W.WriteFloat(P.CareSum);
		W.WriteFloat(P.CareSamples);
		W.WriteFloat(P.RipeHours);
	}
	W.WriteI32(Pens.Num());
	for (const FDAAnimalPen& P : Pens)
	{
		W.WriteName(P.Key);
		W.WriteU8(static_cast<uint8>(P.Ownership));
		W.WriteName(P.Region);
		WriteVector(W, P.Location);
		W.WriteI64(P.Owner.Value);
		W.WriteI32(P.Capacity);
		W.WriteFloat(P.Feed);
		W.WriteFloat(P.BreedHours);
		W.WriteI32(P.Animals.Num());
		for (const FDAFarmAnimal& A : P.Animals)
		{
			W.WriteName(A.Kind);
			W.WriteFloat(A.AgeSimHours);
			W.WriteFloat(A.ProduceHours);
			W.WriteFloat(A.StarvingHours);
		}
		W.WriteI32(P.Stored.Num());
		for (const FDAItemAmount& S : P.Stored)
		{
			W.WriteName(S.GetItemId());
			W.WriteI32(S.Count);
		}
	}
	OutData = W.GetBuffer();
}

bool DAFarmPersistence::Read(uint32 SavedVersion, const TArray<uint8>& Data, TArray<FDAFarmPlot>& OutPlots, TArray<FDAAnimalPen>& OutPens, FString& OutError)
{
	using namespace DAFarmPersistencePrivate;
	if (SavedVersion != SectionVersion)
	{
		return Fail(OutError, TEXT("farm section is from an unknown version"));
	}
	FDASaveReader R(Data);
	TArray<FDAFarmPlot> Plots;
	TArray<FDAAnimalPen> Pens;
	TSet<FName> Keys;

	int32 NumPlots = 0;
	if (!R.ReadI32(NumPlots) || NumPlots < 0 || NumPlots > MaxSites)
	{
		return Fail(OutError, TEXT("farm section has a bad plot count"));
	}
	for (int32 i = 0; i < NumPlots; ++i)
	{
		FDAFarmPlot P;
		uint8 Ownership = 0, State = 0;
		int64 Owner = 0;
		if (!R.ReadName(P.Key) || !R.ReadU8(Ownership) || !R.ReadName(P.Region) || !ReadVector(R, P.Location) || !R.ReadI64(Owner)
			|| !R.ReadName(P.CropId) || !R.ReadU8(State) || !R.ReadFloat(P.Growth) || !R.ReadFloat(P.Care) || !R.ReadFloat(P.CareSum)
			|| !R.ReadFloat(P.CareSamples) || !R.ReadFloat(P.RipeHours))
		{
			return Fail(OutError, TEXT("farm section is too short (plot)"));
		}
		if (P.Key.IsNone() || Keys.Contains(P.Key) || Ownership > static_cast<uint8>(EDAFarmOwnership::Household)
			|| State > static_cast<uint8>(EDACropState::Ripe) || Owner < 0 || !Finite01(P.Growth) || !Finite01(P.Care)
			|| !FiniteNonNeg(P.CareSum) || !FiniteNonNeg(P.CareSamples) || !FiniteNonNeg(P.RipeHours))
		{
			return Fail(OutError, TEXT("farm section has a bad plot"));
		}
		Keys.Add(P.Key);
		P.Ownership = static_cast<EDAFarmOwnership>(Ownership);
		P.State = static_cast<EDACropState>(State);
		P.Owner = FDANpcId(Owner);
		Plots.Add(MoveTemp(P));
	}

	int32 NumPens = 0;
	if (!R.ReadI32(NumPens) || NumPens < 0 || NumPens > MaxSites)
	{
		return Fail(OutError, TEXT("farm section has a bad pen count"));
	}
	for (int32 i = 0; i < NumPens; ++i)
	{
		FDAAnimalPen P;
		uint8 Ownership = 0;
		int64 Owner = 0;
		int32 NumAnimals = 0;
		if (!R.ReadName(P.Key) || !R.ReadU8(Ownership) || !R.ReadName(P.Region) || !ReadVector(R, P.Location) || !R.ReadI64(Owner)
			|| !R.ReadI32(P.Capacity) || !R.ReadFloat(P.Feed) || !R.ReadFloat(P.BreedHours) || !R.ReadI32(NumAnimals))
		{
			return Fail(OutError, TEXT("farm section is too short (pen)"));
		}
		if (P.Key.IsNone() || Keys.Contains(P.Key) || Ownership > static_cast<uint8>(EDAFarmOwnership::Household) || Owner < 0
			|| P.Capacity < 1 || P.Capacity > MaxAnimalsPerPen || !FiniteNonNeg(P.Feed) || !FiniteNonNeg(P.BreedHours)
			|| NumAnimals < 0 || NumAnimals > MaxAnimalsPerPen)
		{
			return Fail(OutError, TEXT("farm section has a bad pen"));
		}
		Keys.Add(P.Key);
		P.Ownership = static_cast<EDAFarmOwnership>(Ownership);
		P.Owner = FDANpcId(Owner);
		for (int32 a = 0; a < NumAnimals; ++a)
		{
			FDAFarmAnimal A;
			if (!R.ReadName(A.Kind) || !R.ReadFloat(A.AgeSimHours) || !R.ReadFloat(A.ProduceHours) || !R.ReadFloat(A.StarvingHours))
			{
				return Fail(OutError, TEXT("farm section is too short (animal)"));
			}
			if (A.Kind.IsNone() || !FiniteNonNeg(A.AgeSimHours) || !FiniteNonNeg(A.ProduceHours) || !FiniteNonNeg(A.StarvingHours))
			{
				return Fail(OutError, TEXT("farm section has a bad animal"));
			}
			P.Animals.Add(A);
		}
		// A designer may lower a pen marker's capacity after a save was made. Keep the oldest animals that fit rather
		// than refusing the whole farm section (which would reset every field and pen on every restart).
		if (P.Animals.Num() > P.Capacity)
		{
			P.Animals.SetNum(P.Capacity);
		}
		int32 NumStored = 0;
		if (!R.ReadI32(NumStored) || NumStored < 0 || NumStored > 64)
		{
			return Fail(OutError, TEXT("farm section has a bad produce count"));
		}
		for (int32 s = 0; s < NumStored; ++s)
		{
			FName Item;
			int32 Count = 0;
			if (!R.ReadName(Item) || !R.ReadI32(Count) || Item.IsNone() || Count <= 0 || Count > 100000)
			{
				return Fail(OutError, TEXT("farm section has bad produce"));
			}
			P.Stored.Emplace(Item, Count);
		}
		Pens.Add(MoveTemp(P));
	}
	if (!R.IsAtEnd())
	{
		return Fail(OutError, TEXT("farm section has extra bytes"));
	}
	OutPlots = MoveTemp(Plots);
	OutPens = MoveTemp(Pens);
	return true;
}

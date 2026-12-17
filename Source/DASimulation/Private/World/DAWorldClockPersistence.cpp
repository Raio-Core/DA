// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "World/DAWorldClockPersistence.h"
#include "Persistence/DASaveCodec.h"

namespace DAWorldClockPersistencePrivate
{
	/** The codec has no double, so values travel as their exact 64 bits. */
	uint64 ToBits(double Value)
	{
		uint64 Bits = 0;
		FMemory::Memcpy(&Bits, &Value, sizeof(Bits));
		return Bits;
	}

	double FromBits(uint64 Bits)
	{
		double Value = 0.0;
		FMemory::Memcpy(&Value, &Bits, sizeof(Value));
		return Value;
	}

	bool Fail(FString& OutError, const TCHAR* Reason)
	{
		OutError = Reason;
		return false;
	}
}

void DAWorldClockPersistence::Write(const FDAWorldClockSave& Clock, TArray<uint8>& OutData)
{
	using namespace DAWorldClockPersistencePrivate;
	FDASaveWriter W;
	W.WriteU64(ToBits(Clock.WorldSeconds));
	W.WriteU64(ToBits(Clock.SkyDayFraction));
	OutData = W.GetBuffer();
}

bool DAWorldClockPersistence::Read(uint32 SavedVersion, const TArray<uint8>& Data, FDAWorldClockSave& OutClock, FString& OutError)
{
	using namespace DAWorldClockPersistencePrivate;
	if (SavedVersion != SectionVersion)
	{
		return Fail(OutError, TEXT("world clock section is from an unknown version"));
	}

	FDASaveReader R(Data);
	uint64 SecondsBits = 0;
	uint64 FractionBits = 0;
	if (!R.ReadU64(SecondsBits) || !R.ReadU64(FractionBits))
	{
		return Fail(OutError, TEXT("world clock section is too short"));
	}

	if (!R.IsAtEnd())
	{
		return Fail(OutError, TEXT("world clock section has extra bytes"));
	}

	const double Seconds = FromBits(SecondsBits);
	const double Fraction = FromBits(FractionBits);
	if (!FMath::IsFinite(Seconds) || Seconds < 0.0)
	{
		return Fail(OutError, TEXT("world clock seconds are negative or not a number"));
	}
	if (!FMath::IsFinite(Fraction) || Fraction < 0.0 || Fraction >= 1.0)
	{
		return Fail(OutError, TEXT("sky day fraction is outside 0..1"));
	}

	OutClock.WorldSeconds = Seconds;
	OutClock.SkyDayFraction = Fraction;
	return true;
}

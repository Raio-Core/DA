// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"

/**
 * Small deterministic random generator (SplitMix64) for the simulation. Same seed, same numbers, on every
 * platform and compiler, which FRandomStream's float paths don't promise. Plain C++, no state beyond 64 bits.
 *
 * The simulation never uses one long stream: each decision seeds its own generator from stable values
 * (world seed, tick number, NPC ID), so changing how many NPCs act in a tick doesn't change what any of them roll.
 */
struct FDASimRandom
{
	explicit FDASimRandom(uint64 InSeed) : State(InSeed) {}

	/** Seeds from several values. Order matters. */
	static uint64 Seed(uint64 A, uint64 B, uint64 C = 0, uint64 D = 0)
	{
		return Mix(Mix(Mix(Mix(A) ^ B) ^ C) ^ D);
	}

	/** SplitMix64 finalizer. */
	static uint64 Mix(uint64 X)
	{
		X += 0x9E3779B97F4A7C15ull;
		X = (X ^ (X >> 30)) * 0xBF58476D1CE4E5B9ull;
		X = (X ^ (X >> 27)) * 0x94D049BB133111EBull;
		return X ^ (X >> 31);
	}

	uint64 Next()
	{
		State += 0x9E3779B97F4A7C15ull;
		uint64 X = State;
		X = (X ^ (X >> 30)) * 0xBF58476D1CE4E5B9ull;
		X = (X ^ (X >> 27)) * 0x94D049BB133111EBull;
		return X ^ (X >> 31);
	}

	/** Uniform in [0, 1). 53 bits, exact in a double. */
	double Unit() { return static_cast<double>(Next() >> 11) * (1.0 / 9007199254740992.0); }

	/** True with probability P (0 never, 1 always). */
	bool Chance(double P) { return Unit() < P; }

	/** Uniform in [Min, Max). */
	double Range(double Min, double Max) { return Min + (Max - Min) * Unit(); }

	/** Uniform integer in [0, Num). Num must be > 0. */
	int32 Index(int32 Num) { return Num > 0 ? static_cast<int32>(Next() % static_cast<uint64>(Num)) : 0; }

private:
	uint64 State = 0;
};

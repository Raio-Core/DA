// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"

/**
 * Holds players who log in before the world is ready to load them, in login order.
 * On a listen server and in Play In Editor the host logs in before the world begins play, which is when most systems
 * register what they save. Plain data, so tests need no world. PlayerType is a weak pointer in the game.
 */
template <typename PlayerType>
class TDALoginGate
{
public:
	/** True if the player must wait for Open. False once the gate is open: load them now. */
	bool Hold(const PlayerType& Player)
	{
		if (bOpen)
		{
			return false;
		}
		Waiting.AddUnique(Player);
		return true;
	}

	/** A player who left while waiting. True if they were waiting. */
	bool Forget(const PlayerType& Player)
	{
		return Waiting.Remove(Player) > 0;
	}

	/** Opens the gate for good and returns who was waiting, first login first. */
	[[nodiscard]] TArray<PlayerType> Open()
	{
		bOpen = true;
		TArray<PlayerType> Ready = MoveTemp(Waiting);
		Waiting.Reset();
		return Ready;
	}

private:
	TArray<PlayerType> Waiting;
	bool bOpen = false;
};

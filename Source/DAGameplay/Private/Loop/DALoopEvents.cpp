// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Loop/DALoopEvents.h"

FDALoopClientEvents::FOnOpen& FDALoopClientEvents::OnOpenStation()
{
	static FOnOpen Event;
	return Event;
}

FDALoopClientEvents::FOnOpen& FDALoopClientEvents::OnOpenMerchant()
{
	static FOnOpen Event;
	return Event;
}

FDALoopClientEvents::FOnOpen& FDALoopClientEvents::OnOpenLoot()
{
	static FOnOpen Event;
	return Event;
}

FDALoopClientEvents::FOnOpen& FDALoopClientEvents::OnOpenBank()
{
	static FOnOpen Event;
	return Event;
}

FDALoopServerEvents::FOnPlayerSold& FDALoopServerEvents::OnPlayerSold()
{
	static FOnPlayerSold Event;
	return Event;
}

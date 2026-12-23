// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "DAGraphicsSubsystem.generated.h"

/** A graphics card the player can choose. Index is the number r.GraphicsAdapter takes. */
struct DAUI_API FDAGraphicsCard
{
	int32 Index = INDEX_NONE;
	FString Name;
};

/**
 * Applies the saved graphics choices when the game starts, and picks a preset for the computer the very first time
 * (UDAGraphicsPresets). Does nothing in the editor, whose own quality settings stay as they are until someone presses
 * Apply on the settings screen, and nothing where nothing is drawn (dedicated server, tests without graphics).
 */
UCLASS()
class DAUI_API UDAGraphicsSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** Real graphics cards in this computer, best first. Empty on anything but Windows. */
	static TArray<FDAGraphicsCard> ListCards();

	/**
	 * Remembers which card to use from the next start on; Index INDEX_NONE lets the engine choose. The engine reads this
	 * before any game code runs, so it goes into the player's own Engine.ini. Does nothing and returns false in the editor.
	 */
	static bool ChooseCard(const FDAGraphicsCard& Card);
};

// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DADialogue.h"
#include "DAQuestTypes.h"
#include "Hire/DAHireRules.h"

/**
 * Words and small decisions for the dialogue, quest log, job board and hireling screens, as pure functions so they can
 * be tested without a world. Nothing here decides gameplay: the server already did, this only says it.
 */
namespace DAUIQuestLogic
{
	/** "Active", "Ready to turn in", ... */
	DAUI_API FText QuestStatus(EDAQuestStatus Status);

	/** What went wrong (or right) with a quest request, in a sentence. */
	DAUI_API FText QuestResult(EDAQuestResult Result);

	/** True for results that are good news (Ok, an escort setting off or arriving), for the colour of the message. */
	DAUI_API bool IsGoodResult(EDAQuestResult Result);

	/** True for results about walking an NPC. They can come at any time, so the HUD says them whatever screen is open. */
	DAUI_API bool IsEscortResult(EDAQuestResult Result);

	/** What to do next in an escort: "Talk to Edda to set off", "Lead Edda to the Great Marsh"... Empty for other quests. */
	DAUI_API FText EscortStep(const FDAQuestView& Quest);

	/** The escort the HUD should guide: one on the road first, else the first accepted one. Null if there is none to walk. */
	DAUI_API const FDAQuestView* PickEscort(const TArray<FDAQuestView>& Quests);

	/** Where the player should head: the destination while the NPC follows, else the NPC. NpcLocation is their body here, if any. */
	DAUI_API FVector EscortTarget(const FDAQuestView& Quest, const FVector* NpcLocation);

	/** Degrees clockwise from where the player looks (ViewYaw) to Target: 0 ahead, 90 right, -90 left. -180..180. */
	DAUI_API float ArrowDegrees(const FVector& From, const FVector& Target, float ViewYaw);

	/** "240 m", "1.3 km". */
	DAUI_API FText Distance(double Centimetres);

	/** What went wrong (or right) with a hire request, in a sentence. */
	DAUI_API FText HireResult(EDAHireResult Result);

	DAUI_API FText HireTask(EDAHireTask Task);

	/** "3 / 5" for a quest with a count, empty when Required is 0. */
	DAUI_API FText Progress(int32 Done, int32 Required);

	/** Progress as 0..1 for a bar. Finished quests show full whatever the count says. */
	DAUI_API float ProgressFraction(int32 Done, int32 Required, EDAQuestStatus Status);

	/** "2 days 4 hours", "5 hours", "under an hour", "expired". Hours are world (sim) hours. */
	DAUI_API FText TimeLeft(float Hours);

	/** True if the player can press Turn in for this quest (the server still checks). */
	DAUI_API bool CanTurnIn(const FDAQuestView& Quest);

	/** True if the quest is still in the log and can be given up. */
	DAUI_API bool CanAbandon(const FDAQuestView& Quest);

	/**
	 * The quest each line offers, or 0. The builder adds one Quest line per offered quest, in the same order as
	 * OfferedQuestIds, so the n-th Quest line belongs to the n-th ID. Returns one entry per line.
	 */
	DAUI_API TArray<int64> QuestIdsPerLine(const FDADialogueResult& Dialogue);

	/** Text colour for a line of dialogue on the umber background. */
	DAUI_API FLinearColor TopicColor(EDADialogueTopic Topic);

	/** Hire length the player can pick, in world days. */
	constexpr int32 MinHireDays = 1;
	constexpr int32 MaxHireDays = 14;
	DAUI_API int32 ClampHireDays(int32 Days);

	/** Wage times days, saturating instead of overflowing. Negative inputs give 0. */
	DAUI_API int64 HireTotal(int64 DailyWage, int32 Days);

	/** Order for the quest log: ready to turn in first, then active, then the rest; ties by soonest expiry. */
	DAUI_API void SortLog(TArray<FDAQuestView>& Quests);
}

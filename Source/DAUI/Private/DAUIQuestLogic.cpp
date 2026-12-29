// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUIQuestLogic.h"

#define LOCTEXT_NAMESPACE "DAUIQuestLogic"

namespace DAUIQuestLogic
{
	FText QuestStatus(EDAQuestStatus Status)
	{
		switch (Status)
		{
		case EDAQuestStatus::Offered:        return LOCTEXT("StatusOffered", "Offered");
		case EDAQuestStatus::Active:         return LOCTEXT("StatusActive", "Active");
		case EDAQuestStatus::ReadyToTurnIn:  return LOCTEXT("StatusReady", "Ready to turn in");
		case EDAQuestStatus::Completed:      return LOCTEXT("StatusCompleted", "Completed");
		case EDAQuestStatus::Failed:         return LOCTEXT("StatusFailed", "Failed");
		case EDAQuestStatus::Expired:        return LOCTEXT("StatusExpired", "Expired");
		}
		return FText::GetEmpty();
	}

	FText QuestResult(EDAQuestResult Result)
	{
		switch (Result)
		{
		case EDAQuestResult::Ok:               return LOCTEXT("QOk", "Done.");
		case EDAQuestResult::UnknownQuest:     return LOCTEXT("QUnknown", "That work is no longer on offer.");
		case EDAQuestResult::AlreadyTaken:     return LOCTEXT("QTaken", "Someone has already taken that work.");
		case EDAQuestResult::TooManyActive:    return LOCTEXT("QTooMany", "You already carry as much work as you can. Finish or give up a task first.");
		case EDAQuestResult::NotReady:         return LOCTEXT("QNotReady", "That task is not finished yet.");
		case EDAQuestResult::MissingItems:     return LOCTEXT("QMissing", "You do not have everything that was asked for.");
		case EDAQuestResult::GiverUnavailable: return LOCTEXT("QGiver", "The one who asked can no longer take it.");
		case EDAQuestResult::CannotPayReward:  return LOCTEXT("QPay", "Your purse cannot hold the reward.");
		case EDAQuestResult::Expired:          return LOCTEXT("QExpired", "Too late: the work has expired.");
		case EDAQuestResult::TooFrequent:      return LOCTEXT("QFrequent", "Slow down a moment.");
		case EDAQuestResult::NoAuthority:      return LOCTEXT("QAuthority", "That cannot be done here.");
		case EDAQuestResult::NoSimulation:     return LOCTEXT("QNoSim", "No one lives here to ask.");
		case EDAQuestResult::TooFarFromGiver:  return LOCTEXT("QTooFar", "Go back to the one who asked first.");
		case EDAQuestResult::EscortStarted:    return LOCTEXT("QEscortStarted", "They are following you. Lead the way, and stay close.");
		case EDAQuestResult::EscortUnavailable: return LOCTEXT("QEscortBusy", "They can't set off now. You can only walk one person at a time.");
		case EDAQuestResult::TooFarFromEscort: return LOCTEXT("QEscortFar", "Stand with them to set off.");
		case EDAQuestResult::EscortStopped:    return LOCTEXT("QEscortStopped", "You lost them. Find them and talk to them to go on.");
		case EDAQuestResult::EscortArrived:    return LOCTEXT("QEscortArrived", "They made it there safely, and pay what they promised.");
		case EDAQuestResult::NotTrusted:       return LOCTEXT("QNotTrusted", "They won't trust you with this. Help them first, and they may.");
		}
		return FText::GetEmpty();
	}

	bool IsGoodResult(EDAQuestResult Result)
	{
		return Result == EDAQuestResult::Ok || Result == EDAQuestResult::EscortStarted || Result == EDAQuestResult::EscortArrived;
	}

	bool IsEscortResult(EDAQuestResult Result)
	{
		switch (Result)
		{
		case EDAQuestResult::EscortStarted:
		case EDAQuestResult::EscortUnavailable:
		case EDAQuestResult::TooFarFromEscort:
		case EDAQuestResult::EscortStopped:
		case EDAQuestResult::EscortArrived:
			return true;
		default:
			return false;
		}
	}

	FText EscortStep(const FDAQuestView& Quest)
	{
		if (Quest.Kind != EDAQuestKind::Escort)
		{
			return FText::GetEmpty();
		}
		const FText Who = FText::FromString(Quest.GiverName);
		if (Quest.Status == EDAQuestStatus::ReadyToTurnIn)
		{
			return LOCTEXT("EscortPaid", "Arrived. Make room in your purse, then turn it in (L)");
		}
		switch (Quest.EscortStage)
		{
		case EDAEscortStage::Following:
			return FText::Format(LOCTEXT("EscortLead", "Lead {0} to {1}"), Who, FText::FromString(Quest.DestinationName));
		case EDAEscortStage::Waiting:
			return FText::Format(LOCTEXT("EscortWait", "{0} is waiting. Go back for them"), Who);
		case EDAEscortStage::NotStarted:
		default:
			return FText::Format(LOCTEXT("EscortTalk", "Talk to {0} to set off"), Who);
		}
	}

	const FDAQuestView* PickEscort(const TArray<FDAQuestView>& Quests)
	{
		const FDAQuestView* Best = nullptr;
		for (const FDAQuestView& Quest : Quests)
		{
			if (Quest.Kind != EDAQuestKind::Escort || Quest.Status != EDAQuestStatus::Active)
			{
				continue;
			}
			if (Quest.EscortStage != EDAEscortStage::NotStarted)
			{
				return &Quest;
			}
			if (!Best)
			{
				Best = &Quest;
			}
		}
		return Best;
	}

	FVector EscortTarget(const FDAQuestView& Quest, const FVector* NpcLocation)
	{
		if (Quest.EscortStage == EDAEscortStage::Following)
		{
			return Quest.DestinationLocation;
		}
		return NpcLocation ? *NpcLocation : Quest.EscortedLocation;
	}

	float ArrowDegrees(const FVector& From, const FVector& Target, float ViewYaw)
	{
		const FVector2D Way(Target.X - From.X, Target.Y - From.Y);
		if (Way.IsNearlyZero())
		{
			return 0.f;
		}
		const double Yaw = FMath::RadiansToDegrees(FMath::Atan2(Way.Y, Way.X));
		return static_cast<float>(FMath::UnwindDegrees(Yaw - static_cast<double>(ViewYaw)));
	}

	FText Distance(double Centimetres)
	{
		const double Metres = FMath::Max(0.0, Centimetres) / 100.0;
		if (Metres < 1000.0)
		{
			return FText::Format(LOCTEXT("Metres", "{0} m"), FText::AsNumber(FMath::RoundToInt32(Metres)));
		}
		FNumberFormattingOptions OneDecimal;
		OneDecimal.MinimumFractionalDigits = 1;
		OneDecimal.MaximumFractionalDigits = 1;
		return FText::Format(LOCTEXT("Kilometres", "{0} km"), FText::AsNumber(Metres / 1000.0, &OneDecimal));
	}

	FText HireResult(EDAHireResult Result)
	{
		switch (Result)
		{
		case EDAHireResult::Ok:                return LOCTEXT("HOk", "Agreed.");
		case EDAHireResult::UnknownNpc:        return LOCTEXT("HUnknown", "They are not here.");
		case EDAHireResult::NotAlive:          return LOCTEXT("HDead", "They are dead.");
		case EDAHireResult::NotForHire:        return LOCTEXT("HNotForHire", "That is not work they do.");
		case EDAHireResult::AlreadyHired:      return LOCTEXT("HAlready", "They are already working for someone.");
		case EDAHireResult::TooManyHirelings:  return LOCTEXT("HTooMany", "You cannot keep any more hirelings.");
		case EDAHireResult::Refused:           return LOCTEXT("HRefused", "They remember what you did, and will not work for you.");
		case EDAHireResult::CannotAfford:      return LOCTEXT("HAfford", "You cannot afford their wage.");
		case EDAHireResult::OutOfRange:        return LOCTEXT("HRange", "You are too far away.");
		case EDAHireResult::BadTerms:          return LOCTEXT("HTerms", "They will not agree to those terms.");
		case EDAHireResult::UnknownContract:   return LOCTEXT("HContract", "That agreement no longer stands.");
		case EDAHireResult::NothingToCollect:  return LOCTEXT("HNothing", "Nothing has piled up yet.");
		case EDAHireResult::NoRoom:            return LOCTEXT("HRoom", "Your bags are too full to take it.");
		case EDAHireResult::TooFrequent:       return LOCTEXT("HFrequent", "Slow down a moment.");
		case EDAHireResult::Disabled:          return LOCTEXT("HDisabled", "No one is hiring out right now.");
		}
		return FText::GetEmpty();
	}

	FText HireTask(EDAHireTask Task)
	{
		switch (Task)
		{
		case EDAHireTask::Labour: return LOCTEXT("TaskLabour", "Labour");
		case EDAHireTask::Guard:  return LOCTEXT("TaskGuard", "Guard");
		}
		return FText::GetEmpty();
	}

	FText Progress(int32 Done, int32 Required)
	{
		if (Required <= 0)
		{
			return FText::GetEmpty();
		}
		return FText::Format(LOCTEXT("Progress", "{0} / {1}"), FText::AsNumber(FMath::Clamp(Done, 0, Required)), FText::AsNumber(Required));
	}

	float ProgressFraction(int32 Done, int32 Required, EDAQuestStatus Status)
	{
		if (Status == EDAQuestStatus::ReadyToTurnIn || Status == EDAQuestStatus::Completed)
		{
			return 1.f;
		}
		if (Required <= 0)
		{
			return 0.f;
		}
		return FMath::Clamp(static_cast<float>(Done) / static_cast<float>(Required), 0.f, 1.f);
	}

	FText TimeLeft(float Hours)
	{
		if (!(Hours > 0.f)) // also catches NaN
		{
			return LOCTEXT("TimeExpired", "expired");
		}
		if (Hours < 1.f)
		{
			return LOCTEXT("TimeUnderHour", "under an hour");
		}
		const int32 Whole = FMath::FloorToInt(Hours);
		const int32 Days = Whole / 24;
		const int32 Rest = Whole % 24;
		if (Days == 0)
		{
			return FText::Format(LOCTEXT("TimeHours", "{0} {0}|plural(one=hour,other=hours)"), Rest);
		}
		if (Rest == 0)
		{
			return FText::Format(LOCTEXT("TimeDays", "{0} {0}|plural(one=day,other=days)"), Days);
		}
		return FText::Format(LOCTEXT("TimeDaysHours", "{0} {0}|plural(one=day,other=days) {1} {1}|plural(one=hour,other=hours)"), Days, Rest);
	}

	bool CanTurnIn(const FDAQuestView& Quest)
	{
		// Deliver quests finish at the giver, so they can be offered as soon as they are active; the server checks the bags.
		return Quest.Status == EDAQuestStatus::ReadyToTurnIn
			|| (Quest.Status == EDAQuestStatus::Active && Quest.Kind == EDAQuestKind::Deliver);
	}

	bool CanAbandon(const FDAQuestView& Quest)
	{
		return Quest.Status == EDAQuestStatus::Active || Quest.Status == EDAQuestStatus::ReadyToTurnIn;
	}

	TArray<int64> QuestIdsPerLine(const FDADialogueResult& Dialogue)
	{
		TArray<int64> Out;
		Out.Reserve(Dialogue.Lines.Num());
		int32 NextOffer = 0;
		for (const FDADialogueLine& Line : Dialogue.Lines)
		{
			if (Line.Topic == EDADialogueTopic::Quest && Dialogue.OfferedQuestIds.IsValidIndex(NextOffer))
			{
				Out.Add(Dialogue.OfferedQuestIds[NextOffer++]);
			}
			else
			{
				Out.Add(0);
			}
		}
		return Out;
	}

	FLinearColor TopicColor(EDADialogueTopic Topic)
	{
		switch (Topic)
		{
		case EDADialogueTopic::Accusation: return FLinearColor(0.88f, 0.36f, 0.28f);
		case EDADialogueTopic::Thanks:     return FLinearColor(0.70f, 0.82f, 0.50f);
		case EDADialogueTopic::Need:       return FLinearColor(0.78f, 0.70f, 0.58f);
		case EDADialogueTopic::Memory:     return FLinearColor(0.80f, 0.75f, 0.64f);
		case EDADialogueTopic::Quest:      return FLinearColor(0.92f, 0.76f, 0.38f);
		case EDADialogueTopic::Greeting:
		default:                           return FLinearColor(0.93f, 0.88f, 0.76f);
		}
	}

	int32 ClampHireDays(int32 Days)
	{
		return FMath::Clamp(Days, MinHireDays, MaxHireDays);
	}

	int64 HireTotal(int64 DailyWage, int32 Days)
	{
		if (DailyWage <= 0 || Days <= 0)
		{
			return 0;
		}
		if (DailyWage > MAX_int64 / Days)
		{
			return MAX_int64;
		}
		return DailyWage * Days;
	}

	void SortLog(TArray<FDAQuestView>& Quests)
	{
		auto Rank = [](EDAQuestStatus Status)
		{
			switch (Status)
			{
			case EDAQuestStatus::ReadyToTurnIn: return 0;
			case EDAQuestStatus::Active:        return 1;
			default:                            return 2;
			}
		};
		Quests.StableSort([&Rank](const FDAQuestView& A, const FDAQuestView& B)
		{
			const int32 RA = Rank(A.Status);
			const int32 RB = Rank(B.Status);
			if (RA != RB)
			{
				return RA < RB;
			}
			return A.SimHoursLeft < B.SimHoursLeft;
		});
	}
}

#undef LOCTEXT_NAMESPACE

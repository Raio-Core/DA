// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUIDeathReplayLogic.h"
#include "Algo/BinarySearch.h"

#define LOCTEXT_NAMESPACE "DAUIDeathReplay"

namespace
{
	FText WeaponName(EDAWeaponKind Kind)
	{
		switch (Kind)
		{
		case EDAWeaponKind::Unarmed: return LOCTEXT("Fists", "Fists");
		case EDAWeaponKind::Dagger: return LOCTEXT("Dagger", "Dagger");
		case EDAWeaponKind::Sword: return LOCTEXT("Sword", "Sword");
		case EDAWeaponKind::Axe: return LOCTEXT("Axe", "Axe");
		case EDAWeaponKind::Spear: return LOCTEXT("Spear", "Spear");
		case EDAWeaponKind::Bow: return LOCTEXT("Bow", "Bow");
		case EDAWeaponKind::Staff: return LOCTEXT("Staff", "Staff");
		}
		return FText::GetEmpty();
	}

	FText ArmourName(EDAArmourClass Armour)
	{
		switch (Armour)
		{
		case EDAArmourClass::None: return LOCTEXT("Bare", "no armour");
		case EDAArmourClass::Cloth: return LOCTEXT("Cloth", "your cloth");
		case EDAArmourClass::Leather: return LOCTEXT("Leather", "your leather");
		case EDAArmourClass::Mail: return LOCTEXT("Mail", "your mail");
		case EDAArmourClass::Plate: return LOCTEXT("Plate", "your plate");
		}
		return FText::GetEmpty();
	}

	bool Reached(const FDAReplayHit& Hit)
	{
		return Hit.GetOutcome() != EDACombatHitOutcome::Avoided && Hit.GetOutcome() != EDACombatHitOutcome::Parried;
	}
}

bool DAUIDeathReplayLogic::IsWanted(EDADeathReplayChoice Choice, bool bKilledByPlayer)
{
	return Choice == EDADeathReplayChoice::Always || (Choice == EDADeathReplayChoice::AgainstEnemies && !bKilledByPlayer);
}

FText DAUIDeathReplayLogic::ChoiceName(EDADeathReplayChoice Choice)
{
	switch (Choice)
	{
	case EDADeathReplayChoice::AgainstEnemies: return LOCTEXT("ChoiceEnemies", "Killed by enemies");
	case EDADeathReplayChoice::Always: return LOCTEXT("ChoiceAlways", "Always");
	default: return LOCTEXT("ChoiceOff", "Off");
	}
}

float DAUIDeathReplayLogic::StartSeconds(const FDADeathReplay& Replay, float LeadSeconds)
{
	return Replay.Hits.IsEmpty() ? 0.f : FMath::Max(0.f, Replay.Hits[0].TimeMs / 1000.f - LeadSeconds);
}

bool DAUIDeathReplayLogic::StepAt(const FDAReplayBody& Body, float Seconds, FVector2D& OutPlace, float& OutYaw, EDAReplayPose& OutPose)
{
	const float Ms = Seconds * 1000.f;
	const int32 Next = Algo::UpperBoundBy(Body.Steps, Ms, [](const FDAReplayStep& Step) { return static_cast<float>(Step.TimeMs); });
	if (Next == 0)
	{
		return false;
	}
	const FDAReplayStep& A = Body.Steps[Next - 1];
	const FDAReplayStep& B = Body.Steps[FMath::Min(Next, Body.Steps.Num() - 1)];
	const float Alpha = B.TimeMs > A.TimeMs ? (Ms - A.TimeMs) / (B.TimeMs - A.TimeMs) : 0.f;
	OutPlace = FMath::Lerp(FVector2D(A.X, A.Y), FVector2D(B.X, B.Y), static_cast<double>(Alpha));
	const float YawA = static_cast<float>(FRotator::DecompressAxisFromByte(A.Yaw));
	const float YawB = static_cast<float>(FRotator::DecompressAxisFromByte(B.Yaw));
	OutYaw = YawA + FMath::FindDeltaAngleDegrees(YawA, YawB) * Alpha;
	OutPose = A.Pose;
	return true;
}

double DAUIDeathReplayLogic::ViewRadius(const FDADeathReplay& Replay, float FromSeconds, double MaxRadius)
{
	constexpr double MinRadius = 300.0;
	constexpr double Margin = 1.15;
	double Furthest = 0.0;
	auto Include = [&Furthest](double X, double Y) { Furthest = FMath::Max3(Furthest, FMath::Abs(X), FMath::Abs(Y)); };
	for (const FDAReplayBody& Body : Replay.Bodies)
	{
		for (const FDAReplayStep& Step : Body.Steps)
		{
			if (Step.TimeMs >= FromSeconds * 1000.f)
			{
				Include(Step.X, Step.Y);
			}
		}
	}
	for (const FDAReplayHit& Hit : Replay.Hits)
	{
		Include(Hit.From.X, Hit.From.Y);
	}
	return FMath::Clamp(Furthest * Margin, MinRadius, FMath::Max(MinRadius, MaxRadius));
}

FVector2D DAUIDeathReplayLogic::ToPlan(const FVector2D& Offset, double Radius, double Size)
{
	const double Scale = Size * 0.5 / FMath::Max(1.0, Radius);
	FVector2D Local(Offset.Y * Scale, -Offset.X * Scale);
	// Too far off: slide straight in to the edge, so the direction stays true.
	const double Reach = FMath::Max(FMath::Abs(Local.X), FMath::Abs(Local.Y));
	if (Reach > Size * 0.5)
	{
		Local *= Size * 0.5 / Reach;
	}
	return Local + FVector2D(Size * 0.5, Size * 0.5);
}

FText DAUIDeathReplayLogic::Blow(const FDAReplayHit& Hit)
{
	FText Move = !Hit.AttackName.IsEmpty() ? Hit.AttackName : Hit.bHasWeapon ? WeaponName(Hit.Weapon) : LOCTEXT("SomeBlow", "A blow");
	if (Hit.bHeavy)
	{
		Move = FText::Format(LOCTEXT("Heavy", "{0} (heavy)"), Move);
	}
	const FText Who = Hit.AttackerName.IsEmpty() ? LOCTEXT("Unseen", "someone unseen") : Hit.AttackerName;
	return FText::Format(LOCTEXT("Blow", "{0} from {1}"), Move, Who);
}

FText DAUIDeathReplayLogic::OutcomeName(const FDAReplayHit& Hit)
{
	switch (Hit.GetOutcome())
	{
	case EDACombatHitOutcome::Avoided: return LOCTEXT("Dodged", "dodged");
	case EDACombatHitOutcome::Parried: return LOCTEXT("Parried", "parried");
	case EDACombatHitOutcome::Blocked: return LOCTEXT("Blocked", "blocked");
	case EDACombatHitOutcome::GuardBroken: return LOCTEXT("GuardBroken", "broke your guard");
	case EDACombatHitOutcome::PostureBroken: return LOCTEXT("PostureBroken", "broke your posture");
	default: break;
	}
	if (Hit.bCritical)
	{
		return Hit.bPastGuardArc ? LOCTEXT("CriticalSide", "critical, from the side or behind") : LOCTEXT("Critical", "critical");
	}
	return Hit.bPastGuardArc ? LOCTEXT("LandedSide", "landed, from the side or behind") : LOCTEXT("Landed", "landed");
}

FText DAUIDeathReplayLogic::Maths(const FDAReplayHit& Hit)
{
	if (!Reached(Hit))
	{
		return FText::GetEmpty();
	}
	TArray<FText> Parts;
	if (Hit.Maths.Base > 0.f)
	{
		Parts.Add(FText::AsNumber(FMath::RoundToInt(Hit.Maths.Base)));
	}
	FNumberFormattingOptions Format;
	Format.SetMaximumFractionalDigits(2);
	auto Step = [&Parts, &Format](float Multiplier, const FText& Why)
	{
		if (!FMath::IsNearlyEqual(Multiplier, 1.f, 0.005f))
		{
			Parts.Add(FText::Format(LOCTEXT("Step", "x{0} {1}"), FText::AsNumber(Multiplier, &Format), Why));
		}
	};
	Step(Hit.Maths.Stance, Hit.Maths.Stance < 1.f ? LOCTEXT("StepGuard", "your guard") : LOCTEXT("StepReeling", "caught reeling"));
	Step(Hit.Maths.Roll, LOCTEXT("StepRoll", "attack roll"));
	Step(Hit.Maths.Critical, LOCTEXT("StepCritical", "critical"));
	Step(Hit.Maths.Armour, ArmourName(Hit.Armour));
	Step(Hit.Maths.Rules, LOCTEXT("StepRules", "season rules"));
	Step(Hit.Maths.Reduction, LOCTEXT("StepReduction", "your damage reduction"));

	const FText Total = FText::AsNumber(FMath::Max(1, FMath::RoundToInt(Hit.Damage)));
	if (Hit.Maths.Base <= 0.f && Parts.IsEmpty())
	{
		return FText::Format(LOCTEXT("OnlyTotal", "{0} damage"), Total);
	}
	// Another player's strength isn't told, so their sum starts with what came at you: "?".
	const FText Sum = FText::Join(FText::FromString(TEXT(" ")), Parts);
	return Hit.Maths.Base > 0.f ? FText::Format(LOCTEXT("Sum", "{0} = {1}"), Sum, Total)
		: FText::Format(LOCTEXT("SumUnknown", "? {0} = {1}"), Sum, Total);
}

FText DAUIDeathReplayLogic::Cost(const FDAReplayHit& Hit)
{
	TArray<FText> Parts;
	auto Change = [&Parts](const FText& What, float Before, float After)
	{
		const int32 From = FMath::CeilToInt(Before);
		const int32 To = FMath::CeilToInt(After);
		if (From != To)
		{
			Parts.Add(FText::Format(LOCTEXT("Change", "{0} {1} to {2}"), What, FText::AsNumber(From), FText::AsNumber(To)));
		}
	};
	if (Hit.Absorbed >= 0.5f)
	{
		Parts.Add(FText::Format(LOCTEXT("Absorbed", "{0} absorbed"), FText::AsNumber(FMath::RoundToInt(Hit.Absorbed))));
	}
	Change(LOCTEXT("Health", "health"), Hit.HealthBefore, Hit.HealthAfter);
	Change(LOCTEXT("Stamina", "stamina"), Hit.StaminaBefore, Hit.StaminaAfter);
	return FText::Join(LOCTEXT("Comma", ", "), Parts);
}

FText DAUIDeathReplayLogic::Lesson(const FDADeathReplay& Replay)
{
	int32 Landed = 0;
	bool bDefended = false;
	bool bExhausted = false;
	for (const FDAReplayHit& Hit : Replay.Hits)
	{
		const EDACombatHitOutcome Outcome = Hit.GetOutcome();
		bDefended |= !Reached(Hit) || Outcome == EDACombatHitOutcome::Blocked || Outcome == EDACombatHitOutcome::GuardBroken;
		bExhausted |= Outcome == EDACombatHitOutcome::GuardBroken && Hit.StaminaAfter < 1.f;
		if (Reached(Hit))
		{
			++Landed;
		}
	}
	// Two of the same enemy share a name, so count bodies: the first is the dead player.
	const int32 Foes = Replay.Bodies.Num() - 1;
	if (Landed == 0)
	{
		return FText::GetEmpty();
	}
	const FDAReplayHit& Last = Replay.Hits.Last();
	if (bExhausted)
	{
		return LOCTEXT("LessonStamina", "Your stamina ran out and your guard went with it. Dodge or step back before it is gone.");
	}
	if (Reached(Last) && Last.Maths.Stance > 1.f)
	{
		return LOCTEXT("LessonReeling", "The last blow caught you reeling and hit harder for it. Every blow you take wears your posture down.");
	}
	if (Reached(Last) && Last.bPastGuardArc)
	{
		return LOCTEXT("LessonSide", "The last blow came from outside your guard. Keep them in front of you.");
	}
	if (!bDefended && Landed >= 2)
	{
		return LOCTEXT("LessonNoDefence", "You never blocked, parried or dodged. Any of the three would have bought you time.");
	}
	if (Foes >= 3)
	{
		return FText::Format(LOCTEXT("LessonOutnumbered", "{0} of them were on you at once. Draw them off one at a time."), FText::AsNumber(Foes));
	}
	if (Reached(Last) && Last.Maths.Armour > 1.02f)
	{
		return FText::Format(LOCTEXT("LessonArmour", "That weapon does extra harm against {0}. Other armour would have stopped more of it."), ArmourName(Last.Armour));
	}
	return FText::GetEmpty();
}

FText DAUIDeathReplayLogic::DeathwardLine(EDAReplayDeathward Deathward)
{
	switch (Deathward)
	{
	case EDAReplayDeathward::Held: return LOCTEXT("WardHeld", "Your deathward held.");
	case EDAReplayDeathward::Failed: return LOCTEXT("WardFailed", "Your deathward failed.");
	default: return FText::GetEmpty();
	}
}

#undef LOCTEXT_NAMESPACE

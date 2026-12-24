// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Enemies/DAEnemyCombatWeight.h"
#include "Enemies/DAEnemyDefinition.h"

const TArray<FName>& DAEnemyCombatWeight::GetHeavyAttackNames()
{
	// Every one of these has a windup of 0.8s or more, so a heavy hit is always the easiest one to see coming.
	static const TArray<FName> Names = {
		TEXT("Ground Slam"), TEXT("Rear and Slam"), TEXT("Anvil Slam"), TEXT("Upheaval"), TEXT("Thorn Ring"), TEXT("Burn It Standing"),
		TEXT("Burst"), TEXT("Root Grasp"), TEXT("Charge"), TEXT("Tendril Charge"), TEXT("Runner Strike"), TEXT("Rush"), TEXT("Firebreak"),
		TEXT("Overhead"), TEXT("Heavy Swing"), TEXT("Whirlwind"), TEXT("Captain's Whirl"),
	};
	return Names;
}

float DAEnemyCombatWeight::GetPresetPosture(FName Id)
{
	// Bosses take several clean parries or a long run of heavy hits to break; the Knot is a tree and barely rocks.
	static const TMap<FName, float> Posture = {
		{TEXT("Boss_Warlord"), 300.f},
		{TEXT("Boss_SealEater"), 300.f},
		{TEXT("Boss_PyreWarden"), 320.f},
		{TEXT("Boss_BarrowWight"), 340.f},
		{TEXT("Boss_HillReturned"), 360.f},
		{TEXT("Boss_GraftKnot"), 450.f},
		// Elites: a little more than the 100 every other enemy has.
		{TEXT("Enemy_Brute"), 160.f},
		{TEXT("Animal_Bear"), 180.f},
		{TEXT("Enemy_Rootrot_Bear"), 200.f},
		{TEXT("Enemy_Rootrot_Rejoined"), 220.f},
		{TEXT("Enemy_Deserter_IronholdClans"), 150.f},
		{TEXT("Enemy_Barrow_Warrior"), 130.f},
	};
	const float* Found = Posture.Find(Id);
	return Found ? *Found : -1.f;
}

void DAEnemyCombatWeight::Apply(UDAEnemyDefinition& Def, FName Id)
{
	const float Posture = GetPresetPosture(Id);
	if (Posture >= 0.f)
	{
		Def.MaxPosture = Posture;
	}
	const TArray<FName>& Heavy = GetHeavyAttackNames();
	for (FDAEnemyAttack& Attack : Def.Attacks)
	{
		Attack.bHeavy = Heavy.Contains(Attack.Name);
	}
}

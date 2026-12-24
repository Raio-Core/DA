// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Enemies/DAEnemyDamageTypes.h"
#include "Enemies/DAEnemyDefinition.h"

namespace DAEnemyDamageTypesPrivate
{
	struct FAttackTypes
	{
		FName Attack;
		EDADamageType Primary = EDADamageType::Blunt;
		EDADamageType Minor = EDADamageType::Pierce;
		float MinorShare = 0.f;
	};

	/** Share of a rootsick creature's ordinary attacks that is rot. */
	constexpr float RootrotMinorShare = 0.25f;

	const TArray<FAttackTypes>& Table()
	{
		using T = EDADamageType;
		static const TArray<FAttackTypes> Types = {
			// Edges
			{TEXT("Cut"), T::Slash, T::Pierce, 0.2f},
			{TEXT("Slash"), T::Slash, T::Pierce, 0.2f},
			{TEXT("Gut Cut"), T::Slash, T::Pierce, 0.4f},
			{TEXT("Knife"), T::Slash, T::Pierce, 0.4f},
			{TEXT("Swing"), T::Slash, T::Blunt, 0.3f},
			{TEXT("Sweep"), T::Slash, T::Blunt, 0.3f},
			{TEXT("Hack"), T::Slash, T::Blunt, 0.3f},
			{TEXT("Overhead"), T::Slash, T::Blunt, 0.4f},
			{TEXT("Cleave"), T::Slash, T::Blunt, 0.3f},
			{TEXT("Clan Axe"), T::Slash, T::Blunt, 0.3f},
			{TEXT("Grave Cleave"), T::Slash, T::Cold, 0.25f},
			{TEXT("Whirlwind"), T::Slash, T::Blunt, 0.3f},
			{TEXT("Captain's Whirl"), T::Slash, T::Blunt, 0.2f},
			// Claws
			{TEXT("Claw"), T::Slash, T::Pierce, 0.3f},
			{TEXT("Rake"), T::Slash, T::Pierce, 0.3f},
			{TEXT("Scratch"), T::Slash, T::Pierce, 0.3f},
			{TEXT("Maul"), T::Slash, T::Blunt, 0.4f},
			{TEXT("Pounce"), T::Slash, T::Blunt, 0.4f},
			// Points and teeth
			{TEXT("Stab"), T::Pierce, T::Slash, 0.2f},
			{TEXT("Thrust"), T::Pierce, T::Slash, 0.15f},
			{TEXT("Loose"), T::Pierce, T::Slash, 0.1f},
			{TEXT("Bolt"), T::Pierce, T::Blunt, 0.1f},
			{TEXT("Call the Crossbows"), T::Pierce, T::Blunt, 0.1f},
			{TEXT("Pick Strike"), T::Pierce, T::Blunt, 0.15f},
			{TEXT("Gaff"), T::Pierce, T::Slash, 0.2f},
			{TEXT("Bite"), T::Pierce, T::Slash, 0.3f},
			{TEXT("Snap"), T::Pierce, T::Slash, 0.3f},
			{TEXT("Lunge"), T::Pierce, T::Slash, 0.3f},
			{TEXT("Leap"), T::Pierce, T::Slash, 0.3f},
			{TEXT("Gore"), T::Pierce, T::Blunt, 0.4f},
			{TEXT("Antler Rake"), T::Pierce, T::Blunt, 0.3f},
			{TEXT("Thorn Sweep"), T::Pierce, T::Slash, 0.3f},
			{TEXT("Thorn Ring"), T::Pierce, T::Slash, 0.3f},
			{TEXT("Runner Strike"), T::Pierce, T::Blunt, 0.3f},
			// Weight
			{TEXT("Charge"), T::Blunt, T::Pierce, 0.3f},
			{TEXT("Tendril Charge"), T::Blunt, T::Pierce, 0.3f},
			{TEXT("Rush"), T::Blunt, T::Pierce, 0.3f},
			{TEXT("Kick"), T::Blunt},
			{TEXT("Stamp"), T::Blunt},
			{TEXT("Rear and Slam"), T::Blunt, T::Slash, 0.2f},
			{TEXT("Ground Slam"), T::Blunt},
			{TEXT("Heavy Swing"), T::Blunt},
			{TEXT("Hammer Blow"), T::Blunt},
			{TEXT("Anvil Slam"), T::Blunt},
			{TEXT("Butt Stroke"), T::Blunt},
			{TEXT("Cudgel"), T::Blunt},
			{TEXT("Club"), T::Blunt},
			{TEXT("Sling Stone"), T::Blunt},
			{TEXT("Shield Bash"), T::Blunt},
			{TEXT("Scourge"), T::Blunt, T::Slash, 0.3f},
			{TEXT("Root Fist"), T::Blunt},
			{TEXT("Tendril Lash"), T::Blunt},
			{TEXT("Lash"), T::Blunt},
			{TEXT("Root Lash"), T::Blunt},
			{TEXT("Root Grasp"), T::Blunt},
			{TEXT("Snare"), T::Blunt},
			{TEXT("Upheaval"), T::Blunt},
			// Fire
			{TEXT("Censer Ring"), T::Blunt, T::Fire, 0.4f},
			{TEXT("Torch Sweep"), T::Fire, T::Blunt, 0.4f},
			{TEXT("Firebreak"), T::Fire},
			{TEXT("Burn It Standing"), T::Fire},
			// The cold of the barrows
			{TEXT("Barrow Howl"), T::Cold},
			{TEXT("Cold Grasp"), T::Cold},
			{TEXT("Barrow Wail"), T::Cold},
			// Grey water
			{TEXT("Grey Retch"), T::Rot},
			{TEXT("Grey Cough"), T::Rot},
			{TEXT("Grey Flood"), T::Rot, T::Blunt, 0.3f},
			{TEXT("Burst"), T::Rot, T::Blunt, 0.4f},
		};
		return Types;
	}

	const FAttackTypes* Find(FName AttackName)
	{
		return Table().FindByPredicate([AttackName](const FAttackTypes& Row) { return Row.Attack == AttackName; });
	}
}

bool DAEnemyDamageTypes::Knows(FName AttackName)
{
	return DAEnemyDamageTypesPrivate::Find(AttackName) != nullptr;
}

void DAEnemyDamageTypes::Apply(UDAEnemyDefinition& Def)
{
	for (FDAEnemyAttack& Attack : Def.Attacks)
	{
		if (const DAEnemyDamageTypesPrivate::FAttackTypes* Found = DAEnemyDamageTypesPrivate::Find(Attack.Name))
		{
			Attack.DamageType = Found->Primary;
			Attack.MinorDamageType = Found->Minor;
			Attack.MinorDamageShare = Found->MinorShare;
		}
		if (Def.bRootrotTouched && Attack.DamageType != EDADamageType::Rot)
		{
			Attack.MinorDamageType = EDADamageType::Rot;
			Attack.MinorDamageShare = DAEnemyDamageTypesPrivate::RootrotMinorShare;
		}
	}
}

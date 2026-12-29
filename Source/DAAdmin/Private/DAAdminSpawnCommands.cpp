// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Spawning and game-state commands: enemies and animals, NPCs, clearing an area, faction standing and quest boards.

#include "Battles/DABattleSubsystem.h"
#include "Battles/DABattleTypes.h"
#include "Components/CapsuleComponent.h"
#include "DAAdminCommands.h"
#include "DAAdminComponent.h"
#include "DAAdminSettings.h"
#include "DAAdminSubsystem.h"
#include "DAAttributeSet.h"
#include "DALivelihoodPersistence.h"
#include "DANpcArchetypePresets.h"
#include "DANpcSimulationSubsystem.h"
#include "DANpcTypes.h"
#include "DAPlayerState.h"
#include "DAQuestSubsystem.h"
#include "DAQuestTypes.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Enemies/DAEnemyCharacter.h"
#include "Enemies/DAEnemyDefinition.h"
#include "Enemies/DAEnemyPresets.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"

namespace DAAdminBuiltins
{
	static const FName CatSpawning(TEXT("Spawning"));
	static const FName CatFactions(TEXT("Factions"));
	static const FName CatQuests(TEXT("Quests"));

	// ---- Helpers (local copies; the ones in DAAdminBuiltins.cpp are file-static) ----

	static APlayerController* SpawnFindPlayer(UWorld* World, const FString& Name, FString& OutError)
	{
		const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
		APlayerController* Partial = nullptr;
		int32 PartialCount = 0;
		if (GameState)
		{
			for (APlayerState* PS : GameState->PlayerArray)
			{
				APlayerController* PC = PS ? PS->GetPlayerController() : nullptr;
				if (!PC)
				{
					continue;
				}
				if (PS->GetPlayerName().Equals(Name, ESearchCase::IgnoreCase))
				{
					return PC;
				}
				if (PS->GetPlayerName().Contains(Name, ESearchCase::IgnoreCase))
				{
					Partial = PC;
					++PartialCount;
				}
			}
		}
		if (PartialCount == 1)
		{
			return Partial;
		}
		OutError = PartialCount == 0
			? FString::Printf(TEXT("No player called \"%s\"."), *Name)
			: FString::Printf(TEXT("\"%s\" matches %d players; type more of the name."), *Name, PartialCount);
		return nullptr;
	}

	static APlayerController* SpawnResolvePlayer(const FDAAdminContext& Ctx, const FString& Word, FString& OutError)
	{
		if (Word.IsEmpty() || Word.Equals(TEXT("me"), ESearchCase::IgnoreCase))
		{
			if (!Ctx.Caller)
			{
				OutError = TEXT("Name a player; the server console has no body.");
			}
			return Ctx.Caller;
		}
		return SpawnFindPlayer(Ctx.World, Word, OutError);
	}

	/** Ground point the caller looks at, or a spot in front of them if the look misses. False with no caller. */
	static bool SpawnPoint(const FDAAdminContext& Ctx, FVector& OutPoint)
	{
		if (!Ctx.Caller || !Ctx.World)
		{
			return false;
		}
		FVector Start;
		FRotator Rotation;
		Ctx.Caller->GetPlayerViewPoint(Start, Rotation);
		FCollisionQueryParams Params(SCENE_QUERY_STAT(DAAdminSpawn), false);
		if (APawn* Pawn = Ctx.Caller->GetPawn())
		{
			Params.AddIgnoredActor(Pawn);
		}
		FHitResult Hit;
		const FVector End = Start + Rotation.Vector() * GetDefault<UDAAdminSettings>()->TargetTraceDistance;
		if (Ctx.World->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params))
		{
			OutPoint = Hit.ImpactPoint;
			return true;
		}
		const APawn* Pawn = Ctx.Caller->GetPawn();
		if (!Pawn)
		{
			return false;
		}
		OutPoint = Pawn->GetActorLocation() + FVector(Rotation.Vector().X, Rotation.Vector().Y, 0.0).GetSafeNormal() * 400.0;
		return true;
	}

	/** Drops a point onto whatever is below it (up to 50 m), so scattered spawns sit on slopes. */
	static FVector OntoGround(UWorld* World, const FVector& Point)
	{
		FHitResult Hit;
		const FVector Start = Point + FVector(0.0, 0.0, 500.0);
		const FVector End = Point - FVector(0.0, 0.0, 5000.0);
		FCollisionQueryParams Params(SCENE_QUERY_STAT(DAAdminGround), false);
		return World->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params) ? Hit.ImpactPoint : Point;
	}

	/** Even spread on a sunflower spiral: the first is at the centre, each next one a little further out. */
	static FVector ScatterOffset(int32 Index, double Spacing)
	{
		if (Index == 0)
		{
			return FVector::ZeroVector;
		}
		const double Angle = Index * 2.39996323; // golden angle in radians
		const double Radius = Spacing * FMath::Sqrt(static_cast<double>(Index));
		return FVector(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius, 0.0);
	}

	static int64 CountArg(const FDAAdminContext& Ctx, int32 Index)
	{
		int64 Count = 1;
		Ctx.Args.GetInt(Index, Count);
		return Count;
	}

	static FDAAdminResult BadCount()
	{
		return FDAAdminResult::Fail(FString::Printf(TEXT("Count must be 1 to %d (Project Settings > DarkAge Admin > Max Spawn Count)."),
			GetDefault<UDAAdminSettings>()->MaxSpawnCount));
	}

	static TArray<ADAEnemyCharacter*> EnemiesWithin(UWorld* World, const FVector& Centre, double RadiusCm)
	{
		TArray<ADAEnemyCharacter*> Out;
		const double RadiusSq = RadiusCm * RadiusCm;
		for (TActorIterator<ADAEnemyCharacter> It(World); It; ++It)
		{
			if (IsValid(*It) && FVector::DistSquared(It->GetActorLocation(), Centre) <= RadiusSq)
			{
				Out.Add(*It);
			}
		}
		return Out;
	}

	/** "faction_embercrown", "embercrown" or "ember" all find Faction_EmberCrown. */
	static bool FindFaction(const FString& Word, FName& OutFaction, FString& OutError)
	{
		FName Partial;
		int32 PartialCount = 0;
		for (const FName Faction : DANpcArchetypePresets::GetFactions())
		{
			const FString Name = Faction.ToString();
			const FString Short = Name.Replace(TEXT("Faction_"), TEXT(""));
			if (Name.Equals(Word, ESearchCase::IgnoreCase) || Short.Equals(Word, ESearchCase::IgnoreCase))
			{
				OutFaction = Faction;
				return true;
			}
			if (Short.Contains(Word, ESearchCase::IgnoreCase))
			{
				Partial = Faction;
				++PartialCount;
			}
		}
		if (PartialCount == 1)
		{
			OutFaction = Partial;
			return true;
		}
		OutError = PartialCount == 0
			? FString::Printf(TEXT("No faction matches \"%s\". \"da factions\" lists them."), *Word)
			: FString::Printf(TEXT("\"%s\" matches %d factions; type more."), *Word, PartialCount);
		return false;
	}

	static FString QuestEnum(EDAQuestKind Kind) { return StaticEnum<EDAQuestKind>()->GetNameStringByValue(static_cast<int64>(Kind)); }
	static FString QuestEnum(EDAQuestResult Result) { return StaticEnum<EDAQuestResult>()->GetNameStringByValue(static_cast<int64>(Result)); }

	// ---- Enemies and animals ----

	static void RegisterEnemies(FDAAdminRegistry& R)
	{
		R.Register({TEXT("enemies"), {TEXT("animals")}, TEXT("[filter]"),
			TEXT("Lists the enemy and animal IDs \"da spawn\" knows (built-in presets; DAEnemy assets with other IDs also work)."),
			CatSpawning, EDAAdminRole::Developer, false,
			[](FDAAdminContext& Ctx)
			{
				const FString Filter = Ctx.Args.Get(0);
				FString Out;
				int32 Count = 0;
				for (const FName Id : DAEnemyPresets::GetAllIds())
				{
					if (Filter.IsEmpty() || Id.ToString().Contains(Filter, ESearchCase::IgnoreCase))
					{
						Out += TEXT(" ") + Id.ToString();
						++Count;
					}
				}
				return Count > 0 ? FDAAdminResult::Ok(FString::Printf(TEXT("%d:%s"), Count, *Out)) : FDAAdminResult::Fail(TEXT("No IDs match."));
			}});

		R.Register({TEXT("spawn"), {TEXT("summonenemy")}, TEXT("<enemy id> [count]"),
			TEXT("Spawns enemies or animals where you are looking (Enemy_Wolf, Animal_Deer, ...). \"da enemies\" lists IDs."),
			CatSpawning, EDAAdminRole::Developer, true,
			[](FDAAdminContext& Ctx)
			{
				const FString Word = Ctx.Args.Get(0);
				FName Id(*Word);
				const UDAEnemyDefinition* Definition = Word.IsEmpty() ? nullptr : DAEnemyPresets::FindDefinition(Id);
				if (!Definition)
				{
					// Let people leave off the prefix: "wolf" -> Enemy_Wolf or Animal_Wolf.
					for (const FName Known : DAEnemyPresets::GetAllIds())
					{
						const FString Name = Known.ToString();
						if (Name.EndsWith(TEXT("_") + Word, ESearchCase::IgnoreCase))
						{
							Id = Known;
							Definition = DAEnemyPresets::FindDefinition(Known);
							break;
						}
					}
				}
				if (!Definition)
				{
					return FDAAdminResult::Fail(FString::Printf(TEXT("No enemy or animal \"%s\". \"da enemies\" lists IDs."), *Word));
				}
				const FString Problem = Definition->Validate();
				if (!Problem.IsEmpty())
				{
					return FDAAdminResult::Fail(FString::Printf(TEXT("%s is not valid: %s"), *Id.ToString(), *Problem));
				}

				const int64 Count = CountArg(Ctx, 1);
				if (Count < 1 || Count > GetDefault<UDAAdminSettings>()->MaxSpawnCount)
				{
					return BadCount();
				}
				FVector Centre;
				if (!SpawnPoint(Ctx, Centre))
				{
					return FDAAdminResult::Fail(TEXT("Nowhere to spawn (look at the ground)."));
				}

				UClass* ActorClass = Definition->ActorClass.IsNull() ? nullptr : Definition->ActorClass.LoadSynchronous();
				if (!ActorClass)
				{
					ActorClass = ADAEnemyCharacter::StaticClass();
				}
				double HalfHeight = 90.0;
				if (const ACharacter* Default = Cast<ACharacter>(ActorClass->GetDefaultObject()))
				{
					HalfHeight = Default->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
				}

				UDAAdminSubsystem* Admin = UDAAdminSubsystem::Get(Ctx.World);
				if (Admin)
				{
					Admin->KeepAlive(const_cast<UDAEnemyDefinition*>(Definition));
				}

				const FRotator Facing(0.0, Ctx.Caller->GetControlRotation().Yaw + 180.0, 0.0); // face the admin
				int32 Spawned = 0;
				for (int32 i = 0; i < Count; ++i)
				{
					const FVector Location = OntoGround(Ctx.World, Centre + ScatterOffset(i, 180.0)) + FVector(0.0, 0.0, HalfHeight + 5.0);
					const FTransform Transform(Facing, Location);
					ADAEnemyCharacter* Enemy = Ctx.World->SpawnActorDeferred<ADAEnemyCharacter>(ActorClass, Transform, nullptr, nullptr,
						ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
					if (!Enemy)
					{
						continue;
					}
					Enemy->InitFromDefinition(Definition, NAME_None, Location, FMath::Rand() ^ (static_cast<uint64>(i) << 32));
					Enemy->FinishSpawning(Transform);
					if (Admin)
					{
						Admin->TrackSpawned(Enemy);
					}
					++Spawned;
				}
				return Spawned > 0
					? FDAAdminResult::Ok(FString::Printf(TEXT("Spawned %d x %s. \"da despawn spawned\" clears them."), Spawned, *Id.ToString()))
					: FDAAdminResult::Fail(TEXT("Could not spawn there."));
			}});

		R.Register({TEXT("despawn"), {TEXT("remove")}, TEXT("[target | <radius m> | spawned]"),
			TEXT("Removes enemies and animals without loot: the one you look at, all within a radius, or everything admins spawned."),
			CatSpawning, EDAAdminRole::Developer, false,
			[](FDAAdminContext& Ctx)
			{
				const FString Word = Ctx.Args.Num() > 0 ? Ctx.Args.Get(0) : FString(TEXT("target"));
				if (Word.Equals(TEXT("spawned"), ESearchCase::IgnoreCase) || Word.Equals(TEXT("all"), ESearchCase::IgnoreCase))
				{
					UDAAdminSubsystem* Admin = UDAAdminSubsystem::Get(Ctx.World);
					return FDAAdminResult::Ok(FString::Printf(TEXT("Removed %d admin-spawned actors."), Admin ? Admin->DestroySpawned() : 0));
				}

				const APawn* Pawn = Ctx.Caller ? Ctx.Caller->GetPawn() : nullptr;
				double Metres = 0.0;
				if (Ctx.Args.GetFloat(0, Metres))
				{
					if (!Pawn || Metres <= 0.0)
					{
						return FDAAdminResult::Fail(TEXT("Needs a body and a radius above 0."));
					}
					int32 Count = 0;
					for (ADAEnemyCharacter* Enemy : EnemiesWithin(Ctx.World, Pawn->GetActorLocation(), Metres * 100.0))
					{
						Enemy->Destroy();
						++Count;
					}
					return FDAAdminResult::Ok(FString::Printf(TEXT("Removed %d within %.0f m."), Count, Metres));
				}

				if (!Ctx.Caller)
				{
					return FDAAdminResult::Fail(TEXT("Use a radius or \"spawned\" from the server console."));
				}
				FVector Start;
				FRotator Rotation;
				Ctx.Caller->GetPlayerViewPoint(Start, Rotation);
				FCollisionQueryParams Params(SCENE_QUERY_STAT(DAAdminDespawn), false);
				Params.AddIgnoredActor(Pawn);
				FHitResult Hit;
				const FVector End = Start + Rotation.Vector() * GetDefault<UDAAdminSettings>()->TargetTraceDistance;
				ADAEnemyCharacter* Enemy = Ctx.World->LineTraceSingleByChannel(Hit, Start, End, ECC_Pawn, Params)
					? Cast<ADAEnemyCharacter>(Hit.GetActor()) : nullptr;
				if (!Enemy)
				{
					return FDAAdminResult::Fail(TEXT("You are not looking at an enemy or animal."));
				}
				const FString Name = Enemy->GetDefinitionId().ToString();
				Enemy->Destroy();
				return FDAAdminResult::Ok(FString::Printf(TEXT("Removed %s."), *Name));
			}});

#if DA_WITH_DEV_CHEATS
		R.Register({TEXT("killall"), {}, TEXT("[radius m]"),
			TEXT("Kills every enemy and animal around you; they die normally and drop loot. Developer builds only."),
			CatSpawning, EDAAdminRole::Developer, true,
			[](FDAAdminContext& Ctx)
			{
				const APawn* Pawn = Ctx.Caller->GetPawn();
				if (!Pawn)
				{
					return FDAAdminResult::Fail(TEXT("You have no body."));
				}
				double Metres = GetDefault<UDAAdminSettings>()->DefaultClearRadiusMetres;
				Ctx.Args.GetFloat(0, Metres);
				int32 Count = 0;
				for (ADAEnemyCharacter* Enemy : EnemiesWithin(Ctx.World, Pawn->GetActorLocation(), Metres * 100.0))
				{
					UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Enemy);
					const UDAAttributeSet* Attributes = ASC ? ASC->GetSet<UDAAttributeSet>() : nullptr;
					if (Attributes && Attributes->GetHealth() > 0.f)
					{
						const_cast<UDAAttributeSet*>(Attributes)->ForceOutOfHealth(Ctx.Caller->GetPawn());
						++Count;
					}
				}
				return FDAAdminResult::Ok(FString::Printf(TEXT("Killed %d within %.0f m."), Count, Metres));
			}});
#endif
	}

	// ---- NPCs ----

	static void RegisterNpcs(FDAAdminRegistry& R)
	{
		R.Register({TEXT("npc"), {TEXT("addnpc")}, TEXT("<faction> <role> [count] [region] | <archetype id> [count] [region]"),
			TEXT("Adds living NPCs to the simulation with their home where you look. Roles: Carpenter Smith Tanner Cook Soldier Labourer."),
			CatSpawning, EDAAdminRole::Developer, false,
			[](FDAAdminContext& Ctx)
			{
				UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(Ctx.World);
				if (!Sim || !Sim->IsSimulationRunning())
				{
					return FDAAdminResult::Fail(TEXT("The NPC simulation is not running on this map."));
				}

				// Either a full archetype ID, or faction + role.
				FName Archetype(*Ctx.Args.Get(0));
				int32 Next = 1;
				if (!Sim->FindArchetype(Archetype))
				{
					FName Faction;
					FString Error;
					if (!FindFaction(Ctx.Args.Get(0), Faction, Error))
					{
						return FDAAdminResult::Fail(Error);
					}
					Archetype = DANpcArchetypePresets::MakeId(Faction, FName(*Ctx.Args.Get(1)));
					Next = 2;
					if (!Sim->FindArchetype(Archetype))
					{
						return FDAAdminResult::Fail(FString::Printf(TEXT("No archetype %s. Roles: Carpenter Smith Tanner Cook Soldier Labourer."),
							*Archetype.ToString()));
					}
				}

				int64 Count = 1;
				if (Ctx.Args.GetInt(Next, Count))
				{
					++Next;
				}
				if (Count < 1 || Count > GetDefault<UDAAdminSettings>()->MaxSpawnCount)
				{
					return BadCount();
				}

				FVector Home = FVector::ZeroVector;
				const bool bHasPoint = SpawnPoint(Ctx, Home);
				FName Region = Ctx.Args.IsValidIndex(Next) ? FName(*Ctx.Args.Get(Next)) : NAME_None;
				if (Region.IsNone() && bHasPoint)
				{
					// Borrow the home region of the nearest living NPC, so the newcomer joins that settlement.
					double BestSq = TNumericLimits<double>::Max();
					for (const FDANpcId Id : Sim->GetAliveNpcsNear(Home, GetDefault<UDAAdminSettings>()->NpcRegionSearchRadius))
					{
						FDANpcRecord Record;
						if (Sim->GetNpc(Id, Record) && !Record.HomeRegion.IsNone())
						{
							const double DistSq = FVector::DistSquared(Record.HomeLocation, Home);
							if (DistSq < BestSq)
							{
								BestSq = DistSq;
								Region = Record.HomeRegion;
							}
						}
					}
				}
				if (Region.IsNone())
				{
					return FDAAdminResult::Fail(TEXT("No settlement nearby; name a region at the end (e.g. Region_Hollow)."));
				}

				TArray<FString> Names;
				for (int32 i = 0; i < Count; ++i)
				{
					FDANpcSpawnParams Params;
					Params.ArchetypeId = Archetype;
					Params.HomeRegion = Region;
					Params.HomeLocation = bHasPoint ? OntoGround(Ctx.World, Home + ScatterOffset(i, 200.0)) : FVector::ZeroVector;
					const FDANpcId Id = Sim->AddNpc(Params);
					FDANpcRecord Record;
					if (Id.IsValid() && Sim->GetNpc(Id, Record))
					{
						Names.Add(FString::Printf(TEXT("%s (#%lld)"), *Record.DisplayName, Id.Value));
					}
				}
				if (Names.Num() == 0)
				{
					return FDAAdminResult::Fail(TEXT("The simulation refused the new NPCs (see the log)."));
				}
				return FDAAdminResult::Ok(FString::Printf(TEXT("Added %d %s to %s: %s"), Names.Num(), *Archetype.ToString(),
					*Region.ToString(), *FString::Join(Names, TEXT(", "))));
			}});
	}

	// ---- Factions ----

	static void RegisterFactions(FDAAdminRegistry& R)
	{
		R.Register({TEXT("factions"), {}, TEXT(""),
			TEXT("Lists faction IDs."), CatFactions, EDAAdminRole::Moderator, false,
			[](FDAAdminContext& Ctx)
			{
				FString Out;
				for (const FName Faction : DANpcArchetypePresets::GetFactions())
				{
					Out += TEXT(" ") + Faction.ToString();
				}
				return FDAAdminResult::Ok(TEXT("Factions:") + Out);
			}});

		R.Register({TEXT("standing"), {TEXT("rep")}, TEXT("[faction] [value | +n | -n] [player]"),
			TEXT("Shows a player's faction standing (no limit either way), or sets or changes it."), CatFactions, EDAAdminRole::Developer, false,
			[](FDAAdminContext& Ctx)
			{
				UDABattleSubsystem* Battles = UDABattleSubsystem::Get(Ctx.World);
				if (!Battles)
				{
					return FDAAdminResult::Fail(TEXT("No faction ledger in this world."));
				}

				// "da standing" or "da standing <player>": list.
				FString Error;
				FName Faction;
				const bool bHasFaction = Ctx.Args.Num() > 0 && FindFaction(Ctx.Args.Get(0), Faction, Error);
				if (!bHasFaction)
				{
					APlayerController* Target = SpawnResolvePlayer(Ctx, Ctx.Args.Get(0), Error);
					if (!Target || !Target->PlayerState)
					{
						return FDAAdminResult::Fail(Error);
					}
					FString Out = FString::Printf(TEXT("%s's standing:"), *Target->PlayerState->GetPlayerName());
					for (const FName F : DANpcArchetypePresets::GetFactions())
					{
						const float Value = Battles->GetStanding(Target->PlayerState, F);
						if (Value != 0.f)
						{
							Out += FString::Printf(TEXT("\n  %s %+.0f"), *F.ToString(), Value);
						}
					}
					return FDAAdminResult::Ok(Out.EndsWith(TEXT(":")) ? Out + TEXT(" unknown to every faction.") : Out);
				}

				// "da standing <faction> [value] [player]"
				const FString ValueWord = Ctx.Args.Get(1);
				double Number = 0.0;
				const bool bHasValue = Ctx.Args.GetFloat(1, Number);
				APlayerController* Target = SpawnResolvePlayer(Ctx, Ctx.Args.Get(bHasValue ? 2 : 1), Error);
				if (!Target || !Target->PlayerState)
				{
					return FDAAdminResult::Fail(Error);
				}
				const FName Key = DALivelihoodKeys::PlayerKey(Target->PlayerState);
				const float Before = Battles->GetStanding(Target->PlayerState, Faction);
				if (bHasValue)
				{
					const bool bRelative = ValueWord.StartsWith(TEXT("+")) || ValueWord.StartsWith(TEXT("-"));
					// Exactly what was typed: the shrinking gains are for play.
					const float Value = static_cast<float>(bRelative ? Before + Number : Number);
					Battles->GetLedger().SetStanding(Key, Faction, Value);
				}
				const float After = Battles->GetStanding(Target->PlayerState, Faction);
				return FDAAdminResult::Ok(FString::Printf(TEXT("%s with %s: %+.0f%s"), *Target->PlayerState->GetPlayerName(),
					*Faction.ToString(), After, bHasValue ? *FString::Printf(TEXT(" (was %+.0f)"), Before) : TEXT("")));
			}});
	}

	// ---- Quests ----

	static void RegisterQuests(FDAAdminRegistry& R)
	{
		R.Register({TEXT("quests"), {TEXT("board")}, TEXT("[region | refresh]"),
			TEXT("Lists quest boards per region, one region's offers, or refills every board now."), CatQuests, EDAAdminRole::Moderator, false,
			[](FDAAdminContext& Ctx)
			{
				UDAQuestSubsystem* Quests = UDAQuestSubsystem::Get(Ctx.World);
				if (!Quests)
				{
					return FDAAdminResult::Fail(TEXT("No quest system in this world."));
				}
				const FString Word = Ctx.Args.Get(0);
				if (Word.Equals(TEXT("refresh"), ESearchCase::IgnoreCase))
				{
					Quests->Refresh();
					return FDAAdminResult::Ok(TEXT("Quest boards refilled."));
				}
				if (Word.IsEmpty())
				{
					FString Out = FString::Printf(TEXT("%d boards:"), Quests->GetBoards().Num());
					for (const TPair<FName, TArray<FDAQuest>>& Board : Quests->GetBoards())
					{
						Out += FString::Printf(TEXT("\n  %s: %d"), *Board.Key.ToString(), Board.Value.Num());
					}
					return FDAAdminResult::Ok(Out);
				}
				FName Region;
				for (const TPair<FName, TArray<FDAQuest>>& Board : Quests->GetBoards())
				{
					if (Board.Key.ToString().Contains(Word, ESearchCase::IgnoreCase))
					{
						Region = Board.Key;
						break;
					}
				}
				if (Region.IsNone())
				{
					return FDAAdminResult::Fail(FString::Printf(TEXT("No board matches \"%s\"."), *Word));
				}
				const TArray<FDAQuestView> Views = Quests->MakeBoardViews(Region);
				FString Out = FString::Printf(TEXT("%s, %d offers:"), *Region.ToString(), Views.Num());
				for (const FDAQuestView& View : Views)
				{
					Out += FString::Printf(TEXT("\n  #%lld %s: %s (from %s)"), View.QuestId, *QuestEnum(View.Kind), *View.Title, *View.GiverName);
				}
				return FDAAdminResult::Ok(Out);
			}});

		R.Register({TEXT("quest"), {}, TEXT("<accept | abandon> <quest id> [player]"),
			TEXT("Gives a player a quest from a board, or drops one they hold (the giver gets the reward back)."),
			CatQuests, EDAAdminRole::Developer, false,
			[](FDAAdminContext& Ctx)
			{
				UDAQuestSubsystem* Quests = UDAQuestSubsystem::Get(Ctx.World);
				if (!Quests)
				{
					return FDAAdminResult::Fail(TEXT("No quest system in this world."));
				}
				const FString Action = Ctx.Args.Get(0).ToLower();
				int64 QuestId = 0;
				if ((Action != TEXT("accept") && Action != TEXT("abandon")) || !Ctx.Args.GetInt(1, QuestId))
				{
					return FDAAdminResult::Fail(TEXT("Usage: da quest <accept | abandon> <quest id> [player]  (ids from \"da quests <region>\")"));
				}
				FString Error;
				APlayerController* Target = SpawnResolvePlayer(Ctx, Ctx.Args.Get(2), Error);
				ADAPlayerState* PS = Target ? Target->GetPlayerState<ADAPlayerState>() : nullptr;
				if (!PS)
				{
					return FDAAdminResult::Fail(Error.IsEmpty() ? TEXT("That player has no quest log.") : Error);
				}
				const EDAQuestResult Result = Action == TEXT("accept") ? Quests->Accept(PS, QuestId) : Quests->Abandon(PS, QuestId);
				return Result == EDAQuestResult::Ok
					? FDAAdminResult::Ok(FString::Printf(TEXT("Quest #%lld %s for %s."), QuestId,
						Action == TEXT("accept") ? TEXT("accepted") : TEXT("abandoned"), *PS->GetPlayerName()))
					: FDAAdminResult::Fail(FString::Printf(TEXT("Quest #%lld: %s"), QuestId, *QuestEnum(Result)));
			}});
	}

	void RegisterSpawning(FDAAdminRegistry& Registry)
	{
		RegisterEnemies(Registry);
		RegisterNpcs(Registry);
		RegisterFactions(Registry);
		RegisterQuests(Registry);
	}
}

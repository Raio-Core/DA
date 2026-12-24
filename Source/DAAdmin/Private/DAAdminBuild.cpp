// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Development helpers: bookmarks (named spots per map), test states (save and restore where you stand, your bag,
// coin, time and weather in one command) and block-out props (place, select, nudge, rotate, scale, duplicate, delete,
// save and load per map). Files live on the server under Saved/DAAdmin/<map>/.

#include "DAAdmin.h"
#include "DAAdminCommands.h"
#include "DAAdminComponent.h"
#include "DAAdminProps.h"
#include "DAAdminSaveTypes.h"
#include "DAAdminSettings.h"
#include "DAAdminSubsystem.h"
#include "DAPlayerState.h"
#include "Components/StaticMeshComponent.h"
#include "Economy/DAWalletComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "Items/DAInventoryComponent.h"
#include "JsonObjectConverter.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "World/DAWorldEnvironment.h"

namespace DAAdminBuiltins
{
	static const FName CatBuild(TEXT("Build"));
	static const FName PropTag(TEXT("DAAdminProp"));

	// ---- Files ----

	template <typename StructType>
	static bool LoadJson(const FString& Path, StructType& Out)
	{
		FString Text;
		return FFileHelper::LoadFileToString(Text, *Path) && FJsonObjectConverter::JsonObjectStringToUStruct(Text, &Out, 0, 0);
	}

	template <typename StructType>
	static bool SaveJson(const FString& Path, const StructType& In)
	{
		FString Text;
		if (!FJsonObjectConverter::UStructToJsonObjectString(In, Text))
		{
			return false;
		}
		IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path), /*Tree*/ true);
		return FFileHelper::SaveStringToFile(Text, *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	}

	static FString MapDir(const FDAAdminContext& Ctx)
	{
		const UDAAdminSubsystem* Admin = UDAAdminSubsystem::Get(Ctx.World);
		return Admin ? Admin->GetMapSaveDir() : FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("DAAdmin"));
	}

	static FString BookmarksPath(const FDAAdminContext& Ctx) { return FPaths::Combine(MapDir(Ctx), TEXT("Bookmarks.json")); }
	static FString PropsPath(const FDAAdminContext& Ctx) { return FPaths::Combine(MapDir(Ctx), TEXT("Props.json")); }
	static FString StatePath(const FString& Name) { return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("DAAdmin"), TEXT("TestStates"), Name + TEXT(".json")); }

	static ADAWorldEnvironment* Env(const FDAAdminContext& Ctx)
	{
		const UDAWorldEnvironmentSubsystem* Sub = Ctx.World ? Ctx.World->GetSubsystem<UDAWorldEnvironmentSubsystem>() : nullptr;
		return Sub ? Sub->GetEnvironment() : nullptr;
	}

	static FString CallerName(const FDAAdminContext& Ctx)
	{
		return UDAAdminSubsystem::GetPlayerName(Ctx.Caller);
	}

	// ---- Props ----

	static FSoftObjectPath ResolveMesh(const FString& Word)
	{
		if (const FSoftObjectPath* Alias = GetDefault<UDAAdminSettings>()->PropAliases.Find(Word.ToLower()))
		{
			return *Alias;
		}
		return Word.StartsWith(TEXT("/")) ? FSoftObjectPath(Word) : FSoftObjectPath();
	}

	static int32 CountProps(UWorld* World)
	{
		int32 Count = 0;
		for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
		{
			Count += It->ActorHasTag(PropTag) ? 1 : 0;
		}
		return Count;
	}

	static AStaticMeshActor* SpawnProp(UWorld* World, UStaticMesh* Mesh, const FTransform& Transform)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AStaticMeshActor* Prop = World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), Transform, Params);
		if (!Prop)
		{
			return nullptr;
		}
		Prop->Tags.Add(PropTag);
		Prop->SetMobility(EComponentMobility::Movable);
		Prop->SetReplicates(true);
		Prop->SetReplicateMovement(true);
		UStaticMeshComponent* MeshComponent = Prop->GetStaticMeshComponent();
		MeshComponent->SetIsReplicated(true); // the mesh itself replicates (OnRep_StaticMesh)
		MeshComponent->SetStaticMesh(Mesh);
		Prop->SetActorScale3D(Transform.GetScale3D());
		return Prop;
	}

	static AActor* RequireSelected(const FDAAdminContext& Ctx, FString& OutError)
	{
		const UDAAdminSubsystem* Admin = UDAAdminSubsystem::Get(Ctx.World);
		AActor* Actor = Admin ? Admin->GetSelected(Ctx.Caller) : nullptr;
		if (!Actor)
		{
			OutError = TEXT("Nothing selected. Place a prop or \"da select\" one you look at.");
		}
		return Actor;
	}

	static FString Describe(const AActor* Actor)
	{
		const FVector L = Actor->GetActorLocation();
		const FRotator R = Actor->GetActorRotation();
		const FVector S = Actor->GetActorScale3D();
		return FString::Printf(TEXT("%s at %.0f %.0f %.0f, rot %.0f/%.0f/%.0f, scale %.2f"), *Actor->GetName(), L.X, L.Y, L.Z,
			R.Yaw, R.Pitch, R.Roll, S.X);
	}

	// ---- Undo: the last placements (a prop, a copy or a whole prefab), newest last ----

	struct FPropPlacement
	{
		TWeakObjectPtr<UWorld> World;
		TArray<TWeakObjectPtr<AActor>> Actors;
	};

	static TArray<FPropPlacement>& PropPlacements()
	{
		static TArray<FPropPlacement> Placements;
		return Placements;
	}

	static void RememberProps(UWorld* World, const TArray<AActor*>& Actors)
	{
		TArray<FPropPlacement>& Placements = PropPlacements();
		FPropPlacement& Entry = Placements.AddDefaulted_GetRef();
		Entry.World = World;
		for (AActor* Actor : Actors)
		{
			Entry.Actors.Add(Actor);
		}
		constexpr int32 MaxUndoSteps = 50;
		if (Placements.Num() > MaxUndoSteps)
		{
			Placements.RemoveAt(0, Placements.Num() - MaxUndoSteps);
		}
	}

	/** Destroys the newest placement in World that still has props standing. Returns how many props went; 0 when there was nothing to undo. */
	static int32 UndoLastProps(const FDAAdminContext& Ctx)
	{
		TArray<FPropPlacement>& Placements = PropPlacements();
		UDAAdminSubsystem* Admin = UDAAdminSubsystem::Get(Ctx.World);
		AActor* Selected = (Admin && Ctx.Caller) ? Admin->GetSelected(Ctx.Caller) : nullptr;
		for (int32 Index = Placements.Num() - 1; Index >= 0; --Index)
		{
			if (Placements[Index].World.Get() != Ctx.World)
			{
				continue;
			}
			const FPropPlacement Entry = Placements[Index];
			Placements.RemoveAt(Index);
			int32 Removed = 0;
			for (const TWeakObjectPtr<AActor>& Weak : Entry.Actors)
			{
				if (AActor* Actor = Weak.Get())
				{
					if (Actor == Selected)
					{
						Admin->SetSelected(Ctx.Caller, nullptr);
					}
					Actor->Destroy();
					++Removed;
				}
			}
			if (Removed > 0)
			{
				return Removed;
			}
		}
		return 0;
	}

	static void RegisterBookmarks(FDAAdminRegistry& R)
	{
		R.Register({TEXT("mark"), {TEXT("bookmark")}, TEXT("<name> [note]"),
			TEXT("Saves where you stand under a name, for this map, shared with all staff."), CatBuild, EDAAdminRole::GameMaster, true,
			[](FDAAdminContext& Ctx)
			{
				const APawn* Pawn = Ctx.Caller->GetPawn();
				const FString Name = DAAdmin::SanitizeName(Ctx.Args.Get(0));
				if (!Pawn || Name.IsEmpty())
				{
					return FDAAdminResult::Fail(TEXT("Usage: da mark <name> [note] (letters, digits, - and _)."));
				}
				FDAAdminBookmarkFile File;
				LoadJson(BookmarksPath(Ctx), File);
				File.Bookmarks.RemoveAll([&Name](const FDAAdminBookmark& B) { return B.Name.Equals(Name, ESearchCase::IgnoreCase); });
				FDAAdminBookmark& Mark = File.Bookmarks.AddDefaulted_GetRef();
				Mark.Name = Name;
				Mark.Location = Pawn->GetActorLocation();
				Mark.Yaw = Ctx.Caller->GetControlRotation().Yaw;
				Mark.Note = Ctx.Args.Rest(1);
				Mark.SavedBy = CallerName(Ctx);
				return SaveJson(BookmarksPath(Ctx), File)
					? FDAAdminResult::Ok(FString::Printf(TEXT("Bookmark \"%s\" saved (%d on this map)."), *Name, File.Bookmarks.Num()))
					: FDAAdminResult::Fail(TEXT("Could not write the bookmarks file."));
			}});

		R.Register({TEXT("marks"), {TEXT("bookmarks")}, TEXT(""),
			TEXT("Lists this map's bookmarks."), CatBuild, EDAAdminRole::GameMaster, false,
			[](FDAAdminContext& Ctx)
			{
				FDAAdminBookmarkFile File;
				LoadJson(BookmarksPath(Ctx), File);
				if (File.Bookmarks.Num() == 0)
				{
					return FDAAdminResult::Ok(TEXT("No bookmarks on this map. \"da mark <name>\" adds one."));
				}
				FString Out = FString::Printf(TEXT("%d bookmarks:"), File.Bookmarks.Num());
				for (const FDAAdminBookmark& B : File.Bookmarks)
				{
					Out += FString::Printf(TEXT("\n  %s  (%.0f %.0f %.0f)%s"), *B.Name, B.Location.X, B.Location.Y, B.Location.Z,
						B.Note.IsEmpty() ? TEXT("") : *(TEXT("  ") + B.Note));
				}
				return FDAAdminResult::Ok(Out);
			}});

		R.Register({TEXT("go"), {TEXT("goto_mark")}, TEXT("<bookmark>"),
			TEXT("Teleports you to a bookmark."), CatBuild, EDAAdminRole::GameMaster, true,
			[](FDAAdminContext& Ctx)
			{
				APawn* Pawn = Ctx.Caller->GetPawn();
				FDAAdminBookmarkFile File;
				LoadJson(BookmarksPath(Ctx), File);
				const FString Word = Ctx.Args.Get(0);
				const FDAAdminBookmark* Found = File.Bookmarks.FindByPredicate([&Word](const FDAAdminBookmark& B) { return B.Name.Equals(Word, ESearchCase::IgnoreCase); });
				if (!Found)
				{
					Found = File.Bookmarks.FindByPredicate([&Word](const FDAAdminBookmark& B) { return !Word.IsEmpty() && B.Name.Contains(Word, ESearchCase::IgnoreCase); });
				}
				if (!Found || !Pawn)
				{
					return FDAAdminResult::Fail(FString::Printf(TEXT("No bookmark \"%s\". \"da marks\" lists them."), *Word));
				}
				Pawn->TeleportTo(Found->Location, FRotator(0.f, Found->Yaw, 0.f), false, true);
				Ctx.Caller->ClientSetRotation(FRotator(0.f, Found->Yaw, 0.f));
				return FDAAdminResult::Ok(FString::Printf(TEXT("At \"%s\"."), *Found->Name));
			}});

		R.Register({TEXT("unmark"), {}, TEXT("<bookmark>"),
			TEXT("Deletes a bookmark."), CatBuild, EDAAdminRole::GameMaster, false,
			[](FDAAdminContext& Ctx)
			{
				FDAAdminBookmarkFile File;
				LoadJson(BookmarksPath(Ctx), File);
				const FString Word = Ctx.Args.Get(0);
				const int32 Removed = File.Bookmarks.RemoveAll([&Word](const FDAAdminBookmark& B) { return B.Name.Equals(Word, ESearchCase::IgnoreCase); });
				if (Removed == 0)
				{
					return FDAAdminResult::Fail(FString::Printf(TEXT("No bookmark \"%s\"."), *Word));
				}
				SaveJson(BookmarksPath(Ctx), File);
				return FDAAdminResult::Ok(FString::Printf(TEXT("Deleted \"%s\"."), *Word));
			}});
	}

	static void RegisterTestStates(FDAAdminRegistry& R)
	{
#if DA_WITH_DEV_CHEATS
		R.Register({TEXT("state"), {TEXT("teststate")}, TEXT("<save | load | list | delete> [name]"),
			TEXT("Saves or restores a test setup: your position, bag, coin, time of day and weather. Load replaces your bag and coin. Developer builds only."),
			CatBuild, EDAAdminRole::Developer, true,
			[](FDAAdminContext& Ctx)
			{
				const FString Action = Ctx.Args.Get(0).ToLower();
				const FString Name = DAAdmin::SanitizeName(Ctx.Args.Get(1));

				if (Action == TEXT("list"))
				{
					TArray<FString> Files;
					IFileManager::Get().FindFiles(Files, *FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("DAAdmin"), TEXT("TestStates"), TEXT("*.json")), true, false);
					if (Files.Num() == 0)
					{
						return FDAAdminResult::Ok(TEXT("No test states. \"da state save <name>\" makes one."));
					}
					FString Out = FString::Printf(TEXT("%d test states:"), Files.Num());
					for (const FString& File : Files)
					{
						Out += TEXT(" ") + FPaths::GetBaseFilename(File);
					}
					return FDAAdminResult::Ok(Out);
				}
				if (Name.IsEmpty())
				{
					return FDAAdminResult::Fail(TEXT("Usage: da state <save | load | list | delete> <name>"));
				}
				if (Action == TEXT("delete"))
				{
					return IFileManager::Get().Delete(*StatePath(Name))
						? FDAAdminResult::Ok(FString::Printf(TEXT("Deleted test state \"%s\"."), *Name))
						: FDAAdminResult::Fail(FString::Printf(TEXT("No test state \"%s\"."), *Name));
				}

				APawn* Pawn = Ctx.Caller->GetPawn();
				ADAPlayerState* PS = Ctx.Caller->GetPlayerState<ADAPlayerState>();
				UDAInventoryComponent* Bag = PS ? PS->GetInventoryComponent() : nullptr;
				UDAWalletComponent* Wallet = PS ? PS->GetWalletComponent() : nullptr;
				ADAWorldEnvironment* World = Env(Ctx);
				if (!Pawn || !Bag || !Wallet)
				{
					return FDAAdminResult::Fail(TEXT("You need a body, a bag and a purse."));
				}

				if (Action == TEXT("save"))
				{
					FDAAdminTestState State;
					State.Name = Name;
					State.Map = UWorld::RemovePIEPrefix(Ctx.World->GetMapName());
					State.SavedAt = FDateTime::UtcNow().ToIso8601();
					State.SavedBy = CallerName(Ctx);
					State.Location = Pawn->GetActorLocation();
					State.Yaw = Ctx.Caller->GetControlRotation().Yaw;
					State.Slots = Bag->GetSlots();
					State.Coins = Wallet->GetCoins();
					if (World)
					{
						State.bHasSky = true;
						State.SkyHour = World->GetSkyState().Hour;
						const TArray<FName> Regions = World->GetWeatherRegions();
						FDAWeatherReport Report;
						if (Regions.Num() > 0 && World->GetWeather(Regions[0], Report))
						{
							State.bHasWeather = true;
							State.Weather = Report.State;
						}
					}
					return SaveJson(StatePath(Name), State)
						? FDAAdminResult::Ok(FString::Printf(TEXT("Test state \"%s\" saved: position, %d bag slots, %lld d, time and weather."),
							*Name, State.Slots.Num(), State.Coins))
						: FDAAdminResult::Fail(TEXT("Could not write the test state."));
				}

				if (Action == TEXT("load"))
				{
					FDAAdminTestState State;
					if (!LoadJson(StatePath(Name), State))
					{
						return FDAAdminResult::Fail(FString::Printf(TEXT("No test state \"%s\"."), *Name));
					}
					FString Notes;
					const FString MapNow = UWorld::RemovePIEPrefix(Ctx.World->GetMapName());
					if (!State.Map.IsEmpty() && State.Map != MapNow)
					{
						Notes += FString::Printf(TEXT(" Saved on %s, you are on %s: position skipped."), *State.Map, *MapNow);
					}
					else
					{
						Pawn->TeleportTo(State.Location, FRotator(0.f, State.Yaw, 0.f), false, true);
						Ctx.Caller->ClientSetRotation(FRotator(0.f, State.Yaw, 0.f));
					}
					// Uses the same restore path as the save system: the whole bag is replaced or nothing changes.
					if (Bag->RestoreFromSave(State.Slots) != EDAInventoryResult::Success)
					{
						Notes += TEXT(" Bag not restored (an item no longer exists or does not fit).");
					}
					Wallet->RestoreFromSave(State.Coins);
					if (World && State.bHasSky)
					{
						World->AdminSetSkyHour(State.SkyHour);
					}
					if (World && State.bHasWeather)
					{
						World->AdminForceWeather(NAME_None, State.Weather, State.WeatherIntensity, GetDefault<UDAAdminSettings>()->DefaultWeatherHours * 3600.0);
					}
					return FDAAdminResult::Ok(FString::Printf(TEXT("Test state \"%s\" loaded.%s"), *Name, *Notes));
				}
				return FDAAdminResult::Fail(TEXT("Usage: da state <save | load | list | delete> <name>"));
			}});
#endif
	}

	static void RegisterProps(FDAAdminRegistry& R)
	{
		R.Register({TEXT("place"), {TEXT("prop")}, TEXT("<cube|sphere|cylinder|cone|plane|/mesh/path> [scale]"),
			TEXT("Places a block-out prop where you look, snapped to the grid, and selects it."), CatBuild, EDAAdminRole::Developer, true,
			[](FDAAdminContext& Ctx)
			{
				const UDAAdminSettings* Settings = GetDefault<UDAAdminSettings>();
				const FSoftObjectPath Path = ResolveMesh(Ctx.Args.Get(0));
				UStaticMesh* Mesh = Path.IsValid() ? Cast<UStaticMesh>(Path.TryLoad()) : nullptr;
				if (!Mesh)
				{
					return FDAAdminResult::Fail(TEXT("Unknown mesh. Use cube, sphere, cylinder, cone, plane (settings: Prop Aliases) or a /Game/... static mesh path."));
				}
				if (CountProps(Ctx.World) >= Settings->MaxProps)
				{
					return FDAAdminResult::Fail(TEXT("Prop limit reached (settings: Max Props)."));
				}
				FVector Start;
				FRotator View;
				Ctx.Caller->GetPlayerViewPoint(Start, View);
				FHitResult Hit;
				FCollisionQueryParams Params(SCENE_QUERY_STAT(DAAdminPlace), false, Ctx.Caller->GetPawn());
				const FVector Point = Ctx.World->LineTraceSingleByChannel(Hit, Start, Start + View.Vector() * Settings->TargetTraceDistance, ECC_Visibility, Params)
					? Hit.ImpactPoint : Start + View.Vector() * 500.0;
				double Scale = 1.0;
				Ctx.Args.GetFloat(1, Scale);
				Scale = FMath::Clamp(Scale, 0.05, 100.0);
				// Sit on the surface: lift by half the mesh's height at this scale.
				const double HalfHeight = Mesh->GetBounds().BoxExtent.Z * Scale;
				const FVector Location = DAAdmin::SnapToGrid(Point, Settings->PlaceGridCm) + FVector(0.0, 0.0, HalfHeight);
				const FRotator Rotation(0.0, DAAdmin::SnapAngle(View.Yaw, Settings->RotationSnapDegrees), 0.0);
				AStaticMeshActor* Prop = SpawnProp(Ctx.World, Mesh, FTransform(Rotation, Location, FVector(Scale)));
				if (!Prop)
				{
					return FDAAdminResult::Fail(TEXT("Could not place it."));
				}
				if (UDAAdminSubsystem* Admin = UDAAdminSubsystem::Get(Ctx.World))
				{
					Admin->SetSelected(Ctx.Caller, Prop);
				}
				RememberProps(Ctx.World, {Prop});
				return FDAAdminResult::Ok(TEXT("Placed and selected ") + Describe(Prop));
			}});

		R.Register({TEXT("select"), {}, TEXT("[target | none]"),
			TEXT("Selects the prop you look at for nudge/rot/scale/dup/del."), CatBuild, EDAAdminRole::Developer, true,
			[](FDAAdminContext& Ctx)
			{
				UDAAdminSubsystem* Admin = UDAAdminSubsystem::Get(Ctx.World);
				if (!Admin)
				{
					return FDAAdminResult::Fail(TEXT("Admin subsystem missing."));
				}
				if (Ctx.Args.Get(0).Equals(TEXT("none"), ESearchCase::IgnoreCase))
				{
					Admin->SetSelected(Ctx.Caller, nullptr);
					return FDAAdminResult::Ok(TEXT("Selection cleared."));
				}
				FVector Start;
				FRotator View;
				Ctx.Caller->GetPlayerViewPoint(Start, View);
				FHitResult Hit;
				FCollisionQueryParams Params(SCENE_QUERY_STAT(DAAdminSelect), false, Ctx.Caller->GetPawn());
				AActor* Actor = Ctx.World->LineTraceSingleByChannel(Hit, Start, Start + View.Vector() * GetDefault<UDAAdminSettings>()->TargetTraceDistance,
					ECC_Visibility, Params) ? Hit.GetActor() : nullptr;
				if (!Actor || !Actor->ActorHasTag(PropTag))
				{
					return FDAAdminResult::Fail(TEXT("Look at a placed prop (level geometry cannot be moved from here)."));
				}
				Admin->SetSelected(Ctx.Caller, Actor);
				return FDAAdminResult::Ok(TEXT("Selected ") + Describe(Actor));
			}});

		R.Register({TEXT("nudge"), {TEXT("move")}, TEXT("<x> <y> <z> [cm, default grid steps]"),
			TEXT("Moves the selected prop. Plain numbers are grid steps; add \"cm\" as a fourth word for centimetres."), CatBuild, EDAAdminRole::Developer, true,
			[](FDAAdminContext& Ctx)
			{
				FString Error;
				AActor* Actor = RequireSelected(Ctx, Error);
				double X = 0, Y = 0, Z = 0;
				if (!Actor || !Ctx.Args.GetFloat(0, X) || !Ctx.Args.GetFloat(1, Y) || !Ctx.Args.GetFloat(2, Z))
				{
					return FDAAdminResult::Fail(Actor ? FString(TEXT("Usage: da nudge <x> <y> <z> [cm]")) : Error);
				}
				const double Grid = GetDefault<UDAAdminSettings>()->PlaceGridCm;
				const double Unit = (Ctx.Args.Get(3).Equals(TEXT("cm"), ESearchCase::IgnoreCase) || Grid <= 0.0) ? 1.0 : Grid;
				Actor->SetActorLocation(Actor->GetActorLocation() + FVector(X, Y, Z) * Unit);
				return FDAAdminResult::Ok(Describe(Actor));
			}});

		R.Register({TEXT("rot"), {TEXT("rotate")}, TEXT("<yaw> [pitch] [roll]"),
			TEXT("Rotates the selected prop by these degrees (snapped to the rotation step)."), CatBuild, EDAAdminRole::Developer, true,
			[](FDAAdminContext& Ctx)
			{
				FString Error;
				AActor* Actor = RequireSelected(Ctx, Error);
				double Yaw = 0, Pitch = 0, Roll = 0;
				if (!Actor || !Ctx.Args.GetFloat(0, Yaw))
				{
					return FDAAdminResult::Fail(Actor ? FString(TEXT("Usage: da rot <yaw> [pitch] [roll]")) : Error);
				}
				Ctx.Args.GetFloat(1, Pitch);
				Ctx.Args.GetFloat(2, Roll);
				const double Step = GetDefault<UDAAdminSettings>()->RotationSnapDegrees;
				const FRotator Now = Actor->GetActorRotation();
				Actor->SetActorRotation(FRotator(DAAdmin::SnapAngle(Now.Pitch + Pitch, Step), DAAdmin::SnapAngle(Now.Yaw + Yaw, Step),
					DAAdmin::SnapAngle(Now.Roll + Roll, Step)));
				return FDAAdminResult::Ok(Describe(Actor));
			}});

		R.Register({TEXT("scale"), {}, TEXT("<factor>"),
			TEXT("Sets the selected prop's uniform scale."), CatBuild, EDAAdminRole::Developer, true,
			[](FDAAdminContext& Ctx)
			{
				FString Error;
				AActor* Actor = RequireSelected(Ctx, Error);
				double Scale = 0.0;
				if (!Actor || !Ctx.Args.GetFloat(0, Scale) || Scale <= 0.0)
				{
					return FDAAdminResult::Fail(Actor ? FString(TEXT("Usage: da scale <factor>")) : Error);
				}
				Actor->SetActorScale3D(FVector(FMath::Clamp(Scale, 0.05, 100.0)));
				return FDAAdminResult::Ok(Describe(Actor));
			}});

		R.Register({TEXT("dup"), {TEXT("duplicate")}, TEXT("[x y z grid steps, default 1 0 0]"),
			TEXT("Copies the selected prop with an offset and selects the copy."), CatBuild, EDAAdminRole::Developer, true,
			[](FDAAdminContext& Ctx)
			{
				FString Error;
				AStaticMeshActor* Source = Cast<AStaticMeshActor>(RequireSelected(Ctx, Error));
				if (!Source)
				{
					return FDAAdminResult::Fail(Error.IsEmpty() ? FString(TEXT("Only props can be duplicated.")) : Error);
				}
				if (CountProps(Ctx.World) >= GetDefault<UDAAdminSettings>()->MaxProps)
				{
					return FDAAdminResult::Fail(TEXT("Prop limit reached (settings: Max Props)."));
				}
				double X = 1, Y = 0, Z = 0;
				Ctx.Args.GetFloat(0, X);
				Ctx.Args.GetFloat(1, Y);
				Ctx.Args.GetFloat(2, Z);
				const double Grid = FMath::Max(1.0, static_cast<double>(GetDefault<UDAAdminSettings>()->PlaceGridCm));
				FTransform Transform = Source->GetActorTransform();
				Transform.AddToTranslation(FVector(X, Y, Z) * Grid);
				AStaticMeshActor* Copy = SpawnProp(Ctx.World, Source->GetStaticMeshComponent()->GetStaticMesh(), Transform);
				if (!Copy)
				{
					return FDAAdminResult::Fail(TEXT("Could not copy it."));
				}
				UDAAdminSubsystem::Get(Ctx.World)->SetSelected(Ctx.Caller, Copy);
				RememberProps(Ctx.World, {Copy});
				return FDAAdminResult::Ok(TEXT("Copied: ") + Describe(Copy));
			}});

		R.Register({TEXT("del"), {TEXT("delete")}, TEXT(""),
			TEXT("Deletes the selected prop."), CatBuild, EDAAdminRole::Developer, true,
			[](FDAAdminContext& Ctx)
			{
				FString Error;
				AActor* Actor = RequireSelected(Ctx, Error);
				if (!Actor)
				{
					return FDAAdminResult::Fail(Error);
				}
				const FString Name = Actor->GetName();
				Actor->Destroy();
				UDAAdminSubsystem::Get(Ctx.World)->SetSelected(Ctx.Caller, nullptr);
				return FDAAdminResult::Ok(FString::Printf(TEXT("Deleted %s."), *Name));
			}});

		R.Register({TEXT("props"), {}, TEXT("<save | load | clear | list | undo>"),
			TEXT("Saves this map's props to Saved/DAAdmin/<map>/Props.json, loads them back, removes them all, counts them, or removes the last placement (a prop, copy or prefab)."),
			CatBuild, EDAAdminRole::Developer, false,
			[](FDAAdminContext& Ctx)
			{
				const FString Action = Ctx.Args.Get(0).ToLower();
				TArray<AStaticMeshActor*> Props;
				for (TActorIterator<AStaticMeshActor> It(Ctx.World); It; ++It)
				{
					if (It->ActorHasTag(PropTag))
					{
						Props.Add(*It);
					}
				}
				if (Action == TEXT("list") || Action.IsEmpty())
				{
					return FDAAdminResult::Ok(FString::Printf(TEXT("%d props on this map. File: %s"), Props.Num(), *PropsPath(Ctx)));
				}
				if (Action == TEXT("undo"))
				{
					const int32 Undone = UndoLastProps(Ctx);
					return Undone > 0
						? FDAAdminResult::Ok(FString::Printf(TEXT("Removed the last placement (%d %s)."), Undone, Undone == 1 ? TEXT("prop") : TEXT("props")))
						: FDAAdminResult::Fail(TEXT("Nothing to undo on this map."));
				}
				if (Action == TEXT("clear"))
				{
					for (AStaticMeshActor* Prop : Props)
					{
						Prop->Destroy();
					}
					return FDAAdminResult::Ok(FString::Printf(TEXT("Removed %d props (the saved file is kept)."), Props.Num()));
				}
				if (Action == TEXT("save"))
				{
					FDAAdminPropFile File;
					for (const AStaticMeshActor* Prop : Props)
					{
						const UStaticMesh* Mesh = Prop->GetStaticMeshComponent()->GetStaticMesh();
						if (!Mesh)
						{
							continue;
						}
						FDAAdminProp& Entry = File.Props.AddDefaulted_GetRef();
						Entry.Mesh = FSoftObjectPath(Mesh);
						Entry.Location = Prop->GetActorLocation();
						Entry.Rotation = Prop->GetActorRotation();
						Entry.Scale = Prop->GetActorScale3D();
					}
					return SaveJson(PropsPath(Ctx), File)
						? FDAAdminResult::Ok(FString::Printf(TEXT("Saved %d props to %s."), File.Props.Num(), *PropsPath(Ctx)))
						: FDAAdminResult::Fail(TEXT("Could not write the props file."));
				}
				if (Action == TEXT("load"))
				{
					FDAAdminPropFile File;
					if (!LoadJson(PropsPath(Ctx), File))
					{
						return FDAAdminResult::Fail(TEXT("No saved props for this map."));
					}
					for (AStaticMeshActor* Prop : Props)
					{
						Prop->Destroy(); // load replaces, so loading twice does not double up
					}
					int32 Loaded = 0;
					const int32 Max = GetDefault<UDAAdminSettings>()->MaxProps;
					for (const FDAAdminProp& Entry : File.Props)
					{
						UStaticMesh* Mesh = Cast<UStaticMesh>(Entry.Mesh.TryLoad());
						if (Mesh && Loaded < Max && SpawnProp(Ctx.World, Mesh, FTransform(Entry.Rotation, Entry.Location, Entry.Scale)))
						{
							++Loaded;
						}
					}
					return FDAAdminResult::Ok(FString::Printf(TEXT("Loaded %d of %d props."), Loaded, File.Props.Num()));
				}
				return FDAAdminResult::Fail(TEXT("Usage: da props <save | load | clear | list | undo>"));
			}});

		R.Register({TEXT("grid"), {}, TEXT(""),
			TEXT("Shows the placement grid and rotation step (change them in Project Settings > DarkAge Admin > Building)."),
			CatBuild, EDAAdminRole::Developer, false,
			[](FDAAdminContext& Ctx)
			{
				const UDAAdminSettings* Settings = GetDefault<UDAAdminSettings>();
				return FDAAdminResult::Ok(FString::Printf(TEXT("Grid %.0f cm, rotation step %.0f degrees, %d props allowed."),
					Settings->PlaceGridCm, Settings->RotationSnapDegrees, Settings->MaxProps));
			}});
	}

	void RegisterBuild(FDAAdminRegistry& Registry)
	{
		RegisterBookmarks(Registry);
		RegisterTestStates(Registry);
		RegisterProps(Registry);
	}
}

UStaticMesh* DAAdminProps::LoadMesh(const FString& AliasOrPath)
{
	const FSoftObjectPath Path = DAAdminBuiltins::ResolveMesh(AliasOrPath);
	return Path.IsValid() ? Cast<UStaticMesh>(Path.TryLoad()) : nullptr;
}

int32 DAAdminProps::Count(UWorld* World)
{
	return World ? DAAdminBuiltins::CountProps(World) : 0;
}

AStaticMeshActor* DAAdminProps::Spawn(UWorld* World, UStaticMesh* Mesh, const FTransform& Transform)
{
	return (World && Mesh) ? DAAdminBuiltins::SpawnProp(World, Mesh, Transform) : nullptr;
}

void DAAdminProps::RememberPlacement(UWorld* World, const TArray<AActor*>& Actors)
{
	DAAdminBuiltins::RememberProps(World, Actors);
}

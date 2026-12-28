// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUIMinimap.h"

#include "Blueprint/WidgetLayoutLibrary.h"
#include "Brushes/SlateColorBrush.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SplineComponent.h"
#include "DAUI.h"
#include "DAUIMapLogic.h"
#include "DAUIMinimapCapture.h"
#include "DAUIMinimapExtraLogic.h"
#include "DAUIMinimapLogic.h"
#include "DAUISettings.h"
#include "DAUISubsystem.h"
#include "DAUITheme.h"
#include "DAUIWidgets.h"
#include "Dom/JsonObject.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Styling/CoreStyle.h"
#include "UObject/EnumProperty.h"
#include "UObject/PrimaryAssetId.h"
#include "World/DAWorldNames.h"

namespace DAUIMinimapNames
{
	/** Region IDs read as the rest of the game names them ("The Great Marsh"); anything else is cleaned as before. */
	FString MarkerLabel(const FString& Raw, const TArray<FString>& Prefixes)
	{
		if (Raw.StartsWith(TEXT("Region_")) || Raw.StartsWith(TEXT("MarketRegion_")))
		{
			return FDAWorldNames::Capitalise(FDAWorldNames::Get().RegionName(FName(*Raw)));
		}
		return DAUIMinimapLogic::CleanLabel(Raw, Prefixes);
	}
}

namespace
{
	/** Road-file sites hide when a fixed marker is already this close (cm). */
	constexpr double SiteDedupeRadiusCm = 6000.0;
	constexpr float ZoomLabelShowSeconds = 1.5f;

	FSlateBrush MakeRoundBrush(const FLinearColor& Fill, const FLinearColor& Outline, float OutlineWidth)
	{
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
		Brush.TintColor = FSlateColor(Fill);
		Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::HalfHeightRadius;
		Brush.OutlineSettings.Color = FSlateColor(Outline);
		Brush.OutlineSettings.Width = OutlineWidth;
		return Brush;
	}

	/** A float or double property on the actor, by name; 0 when missing. */
	float ReadFloatProperty(const AActor& Actor, FName Name)
	{
		if (Name.IsNone())
		{
			return 0.f;
		}
		const FProperty* Property = Actor.GetClass()->FindPropertyByName(Name);
		if (const FFloatProperty* Float = CastField<FFloatProperty>(Property))
		{
			return Float->GetPropertyValue_InContainer(&Actor);
		}
		if (const FDoubleProperty* Double = CastField<FDoubleProperty>(Property))
		{
			return static_cast<float>(Double->GetPropertyValue_InContainer(&Actor));
		}
		return 0.f;
	}

	/** A name, string, text or primary asset id property on the actor, by name; empty when missing. */
	FString ReadLabelProperty(const AActor& Actor, FName Name)
	{
		if (Name.IsNone())
		{
			return FString();
		}
		const FProperty* Property = Actor.GetClass()->FindPropertyByName(Name);
		if (const FNameProperty* NameProp = CastField<FNameProperty>(Property))
		{
			const FName Value = NameProp->GetPropertyValue_InContainer(&Actor);
			return Value.IsNone() ? FString() : Value.ToString();
		}
		if (const FStrProperty* Str = CastField<FStrProperty>(Property))
		{
			return Str->GetPropertyValue_InContainer(&Actor);
		}
		if (const FTextProperty* Text = CastField<FTextProperty>(Property))
		{
			return Text->GetPropertyValue_InContainer(&Actor).ToString();
		}
		if (const FStructProperty* Struct = CastField<FStructProperty>(Property))
		{
			if (Struct->Struct == TBaseStructure<FPrimaryAssetId>::Get())
			{
				const FPrimaryAssetId* Id = Struct->ContainerPtrToValuePtr<FPrimaryAssetId>(&Actor);
				return Id && Id->IsValid() ? Id->PrimaryAssetName.ToString() : FString();
			}
		}
		return FString();
	}

	/**
	 * Calls a no-argument function on Object by name and hands its return value to Read. False when there is no such
	 * function, it takes arguments, or it returns nothing. Used to read actors from modules the UI does not depend on.
	 */
	template <typename TRead>
	bool CallGetter(UObject& Object, FName Name, TRead Read)
	{
		UFunction* Function = Name.IsNone() ? nullptr : Object.FindFunction(Name);
		FProperty* Return = Function ? Function->GetReturnProperty() : nullptr;
		if (!Return || Function->NumParms != 1)
		{
			return false;
		}
		TArray<uint8, TInlineAllocator<64>> Params;
		Params.SetNumZeroed(Function->ParmsSize);
		Function->InitializeStruct(Params.GetData());
		Object.ProcessEvent(Function, Params.GetData());
		Read(*Return, Return->ContainerPtrToValuePtr<void>(Params.GetData()));
		Function->DestroyStruct(Params.GetData());
		return true;
	}

	/** The rule's Dead Flag: a bool property, or a no-argument function returning bool. */
	bool ReadDeadFlag(AActor& Actor, FName Flag)
	{
		if (Flag.IsNone())
		{
			return false;
		}
		if (const FBoolProperty* Bool = CastField<FBoolProperty>(Actor.GetClass()->FindPropertyByName(Flag)))
		{
			return Bool->GetPropertyValue_InContainer(&Actor);
		}
		bool bDead = false;
		CallGetter(Actor, Flag, [&bDead](const FProperty& Return, const void* Value)
		{
			if (const FBoolProperty* Bool = CastField<FBoolProperty>(&Return))
			{
				bDead = Bool->GetPropertyValue(Value);
			}
		});
		return bDead;
	}

	/**
	 * Enemy characters: asks GetDefinition() for the enemy definition and reads its Animal settings (bIsAnimal and
	 * Temperament) by name, so this module needs no link to the encounters module. False for anything else.
	 */
	bool ReadCalmAnimal(AActor& Actor)
	{
		UObject* Definition = nullptr;
		CallGetter(Actor, TEXT("GetDefinition"), [&Definition](const FProperty& Return, const void* Value)
		{
			if (const FObjectPropertyBase* Object = CastField<FObjectPropertyBase>(&Return))
			{
				Definition = Object->GetObjectPropertyValue(Value);
			}
		});
		if (!Definition)
		{
			return false;
		}
		const FStructProperty* Animal = CastField<FStructProperty>(Definition->GetClass()->FindPropertyByName(TEXT("Animal")));
		if (!Animal || !Animal->Struct)
		{
			return false;
		}
		const void* Rules = Animal->ContainerPtrToValuePtr<void>(Definition);
		const FBoolProperty* IsAnimal = CastField<FBoolProperty>(Animal->Struct->FindPropertyByName(TEXT("bIsAnimal")));
		const FEnumProperty* Temperament = CastField<FEnumProperty>(Animal->Struct->FindPropertyByName(TEXT("Temperament")));
		if (!IsAnimal || !Temperament || !Temperament->GetEnum())
		{
			return false;
		}
		const int64 Value = Temperament->GetUnderlyingProperty()->GetSignedIntPropertyValue(Temperament->ContainerPtrToValuePtr<void>(Rules));
		return DAUIMinimapLogic::IsCalmAnimal(IsAnimal->GetPropertyValue_InContainer(Rules), Temperament->GetEnum()->GetNameStringByValue(Value));
	}

	FVector2D RotateClockwise(const FVector2D& P, double Degrees)
	{
		const double R = FMath::DegreesToRadians(Degrees);
		const double C = FMath::Cos(R);
		const double S = FMath::Sin(R);
		return FVector2D(P.X * C - P.Y * S, P.X * S + P.Y * C);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Setup

void UDAUIMinimap::NativeConstruct()
{
	Super::NativeConstruct();

	const UDAUIMinimapSettings* Settings = GetDefault<UDAUIMinimapSettings>();
	UDAUIMinimapPrefs::Get()->ApplyDefaultsIfUnsaved(*Settings);

	SolidBrush = FSlateColorBrush(FLinearColor::White);
	DotBrush = MakeRoundBrush(FLinearColor::White, FLinearColor::Transparent, 0.f);
	RoundBackgroundBrush = MakeRoundBrush(FLinearColor::White, FLinearColor::Transparent, 0.f);
	RoundFrameBrush = MakeRoundBrush(FLinearColor::Transparent, Settings->BorderColor, Settings->BorderThickness);
	KitCircleRingBrush = FSlateBrush();
	if (UTexture2D* KitRing = DAUIBuild::TryLoadOptionalTexture(TEXT("/Game/_rainstoryRPGUI/UI/V2/Textures/T_Frame_04")))
	{
		KitCircleRingBrush.DrawAs = ESlateBrushDrawType::Image;
		KitCircleRingBrush.SetResourceObject(KitRing);
		KitCircleRingBrush.TintColor = FSlateColor(FLinearColor(0.92f, 0.86f, 0.76f, 1.0f));
	}

	// The map picture is shared with the M screen.
	const UDAUISettings* MapSettings = GetDefault<UDAUISettings>();
	WorldMin = MapSettings->WorldMin;
	WorldMax = MapSettings->WorldMax;
	MapTexture = nullptr;
	if (Settings->bUseMapPicture && !MapSettings->MapTexture.IsNull()
		&& FPackageName::DoesPackageExist(MapSettings->MapTexture.ToSoftObjectPath().GetLongPackageName()))
	{
		MapTexture = MapSettings->MapTexture.LoadSynchronous();
	}
	if (MapTexture)
	{
		MapBrush = FSlateBrush();
		MapBrush.DrawAs = ESlateBrushDrawType::Image;
		MapBrush.SetResourceObject(MapTexture);
	}

	BackgroundMID = nullptr;
	if (Settings->BackgroundMaterial.IsValid())
	{
		if (UMaterialInterface* Material = Cast<UMaterialInterface>(Settings->BackgroundMaterial.TryLoad()))
		{
			BackgroundMID = UMaterialInstanceDynamic::Create(Material, this);
			if (MapTexture)
			{
				BackgroundMID->SetTextureParameterValue(TEXT("MapTexture"), MapTexture);
			}
			MaterialBrush = FSlateBrush();
			MaterialBrush.DrawAs = ESlateBrushDrawType::Image;
			MaterialBrush.SetResourceObject(BackgroundMID);
		}
	}

	SetupGroundView();

	SetIsFocusable(true);
	ResolveClasses();
	SecondsToRescan = 0.f;
	bRoadFileTried = false;
	ApplyLayout();
	UpdateVisibility();
}

void UDAUIMinimap::NativeDestruct()
{
	if (IsValid(GroundCapture))
	{
		GroundCapture->Destroy();
	}
	GroundCapture = nullptr;
	Super::NativeDestruct();
}

void UDAUIMinimap::SetupGroundView()
{
	const UDAUIMinimapSettings* Settings = GetDefault<UDAUIMinimapSettings>();
	const bool bWanted = Settings->bLiveGroundView && !MapTexture && !BackgroundMID && Settings->Shape == EDAMinimapShape::Square;
	UWorld* World = GetWorld();
	if (!bWanted || !World || GroundCapture)
	{
		return;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Params.ObjectFlags |= RF_Transient;
	GroundCapture = World->SpawnActor<ADAUIMinimapCapture>(ADAUIMinimapCapture::StaticClass(), FTransform::Identity, Params);
	if (!GroundCapture)
	{
		return;
	}
	GroundCapture->Configure(Settings->GroundViewResolution, Settings->GroundViewInterval, Settings->GroundViewHeight, Settings->bGroundViewLit);
	GroundBrush = FSlateBrush();
	GroundBrush.DrawAs = ESlateBrushDrawType::Image;
	GroundBrush.SetResourceObject(GroundCapture->GetRenderTarget());
}

void UDAUIMinimap::UpdateGroundView(const FVector2D& Size)
{
	if (!GroundCapture || !bHasPlayer || Size.X < 8.0 || Size.Y < 8.0)
	{
		return;
	}
	// The camera turns with the map, so the picture is drawn upright and lines up with the markers.
	const double Ppc = GetPixelsPerCm(Size * 0.5);
	GroundCapture->SetView(FVector(PlayerXY.X, PlayerXY.Y, PlayerZ), DAUIMinimapLogic::GroundViewWidthCm(Size.X, Ppc), GetMapTurn(), Size.X / Size.Y);
}

void UDAUIMinimap::UpdateDeadFlags()
{
	const UDAUIMinimapSettings* Settings = GetDefault<UDAUIMinimapSettings>();
	for (FMarker& Marker : Markers)
	{
		if (!Settings->Markers.IsValidIndex(Marker.Rule))
		{
			continue;
		}
		const FDAMinimapMarkerRule& Rule = Settings->Markers[Marker.Rule];
		AActor* Actor = Marker.Actor.Get();
		if (Rule.bMoves && !Rule.DeadFlag.IsNone() && Actor)
		{
			Marker.bDead = ReadDeadFlag(*Actor, Rule.DeadFlag);
		}
	}
}

void UDAUIMinimap::ResolveClasses()
{
	const UDAUIMinimapSettings* Settings = GetDefault<UDAUIMinimapSettings>();
	RuleClasses.Reset();
	for (const FDAMinimapMarkerRule& Rule : Settings->Markers)
	{
		// Script classes resolve instantly; a class from a module that is not loaded just stays empty and is skipped.
		UClass* Class = (Rule.bEnabled && !Rule.ActorClass.IsNull()) ? Rule.ActorClass.LoadSynchronous() : nullptr;
		RuleClasses.Add(Class);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Data

void UDAUIMinimap::LoadRoadFile()
{
	bRoadFileTried = true;
	FileRoads.Reset();
	RoadFileSites.Reset();

	const UDAUIMinimapSettings* Settings = GetDefault<UDAUIMinimapSettings>();
	RoadFileLevel = UGameplayStatics::GetCurrentLevelName(this, true);
	const FDAMinimapRoadFile* Entry = Settings->RoadFiles.FindByPredicate([this](const FDAMinimapRoadFile& File)
	{
		return File.LevelName.Equals(RoadFileLevel, ESearchCase::IgnoreCase);
	});
	if (!Entry || Entry->JsonFile.IsEmpty())
	{
		return;
	}

	FString Json;
	const FString Path = FPaths::Combine(FPaths::ProjectDir(), Entry->JsonFile);
	if (!FFileHelper::LoadFileToString(Json, *Path))
	{
		UE_LOG(LogDAUI, Warning, TEXT("Minimap: road file %s not found"), *Path);
		return;
	}
	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		UE_LOG(LogDAUI, Warning, TEXT("Minimap: road file %s is not valid JSON"), *Path);
		return;
	}

	TMap<FString, FVector2D> Sites;
	const TArray<TSharedPtr<FJsonValue>>* SiteArray = nullptr;
	if (Root->TryGetArrayField(TEXT("sites"), SiteArray))
	{
		for (const TSharedPtr<FJsonValue>& Value : *SiteArray)
		{
			const TSharedPtr<FJsonObject> Site = Value.IsValid() ? Value->AsObject() : nullptr;
			FString Id;
			double X = 0.0;
			double Y = 0.0;
			if (Site && Site->TryGetStringField(TEXT("id"), Id) && Site->TryGetNumberField(TEXT("x"), X) && Site->TryGetNumberField(TEXT("y"), Y))
			{
				Sites.Add(Id, FVector2D(X, Y));
				FMarker Marker;
				Marker.WorldXY = FVector2D(X, Y);
				Marker.Label = DAUIMinimapNames::MarkerLabel(Id, Settings->LabelPrefixesToStrip);
				RoadFileSites.Add(Marker);
			}
		}
	}

	const TArray<TSharedPtr<FJsonValue>>* RoadArray = nullptr;
	if (Root->TryGetArrayField(TEXT("roads"), RoadArray))
	{
		for (const TSharedPtr<FJsonValue>& Value : *RoadArray)
		{
			const TSharedPtr<FJsonObject> Road = Value.IsValid() ? Value->AsObject() : nullptr;
			if (!Road)
			{
				continue;
			}
			TArray<FVector2D> Line;
			// A curved road can list its own points: "points": [[x, y], ...]. Otherwise it runs straight from site to site.
			const TArray<TSharedPtr<FJsonValue>>* Points = nullptr;
			if (Road->TryGetArrayField(TEXT("points"), Points))
			{
				for (const TSharedPtr<FJsonValue>& PointValue : *Points)
				{
					const TArray<TSharedPtr<FJsonValue>>* XY = nullptr;
					if (PointValue.IsValid() && PointValue->TryGetArray(XY) && XY->Num() >= 2)
					{
						Line.Add(FVector2D((*XY)[0]->AsNumber(), (*XY)[1]->AsNumber()));
					}
				}
			}
			else
			{
				FString From;
				FString To;
				const FVector2D* A = Road->TryGetStringField(TEXT("from"), From) ? Sites.Find(From) : nullptr;
				const FVector2D* B = Road->TryGetStringField(TEXT("to"), To) ? Sites.Find(To) : nullptr;
				if (A && B)
				{
					Line = { *A, *B };
				}
			}
			if (Line.Num() >= 2)
			{
				FileRoads.Add(MoveTemp(Line));
			}
		}
	}
}

void UDAUIMinimap::AddTaggedRoad(const AActor& Actor)
{
	TArray<FVector2D> Line;
	if (const USplineComponent* Spline = Actor.FindComponentByClass<USplineComponent>())
	{
		const float Length = Spline->GetSplineLength();
		const int32 Samples = FMath::Clamp(FMath::CeilToInt(Length / 1000.f) + 1, 2, 200);
		for (int32 i = 0; i < Samples; ++i)
		{
			const FVector P = Spline->GetLocationAtDistanceAlongSpline(Length * i / (Samples - 1), ESplineCoordinateSpace::World);
			Line.Add(FVector2D(P.X, P.Y));
		}
	}
	else if (const UPrimitiveComponent* Prim = Cast<UPrimitiveComponent>(Actor.GetRootComponent()))
	{
		// Along the longest side of the mesh, in its own space, so a rotated slab still draws along its length.
		const FBoxSphereBounds Local = Prim->CalcBounds(FTransform::Identity);
		const FVector Axis = Local.BoxExtent.X >= Local.BoxExtent.Y ? FVector(Local.BoxExtent.X, 0.0, 0.0) : FVector(0.0, Local.BoxExtent.Y, 0.0);
		const FTransform& Transform = Prim->GetComponentTransform();
		const FVector A = Transform.TransformPosition(Local.Origin - Axis);
		const FVector B = Transform.TransformPosition(Local.Origin + Axis);
		Line = { FVector2D(A.X, A.Y), FVector2D(B.X, B.Y) };
	}
	if (Line.Num() >= 2)
	{
		TaggedRoads.Add(MoveTemp(Line));
	}
}

void UDAUIMinimap::Rescan()
{
	const UDAUIMinimapSettings* Settings = GetDefault<UDAUIMinimapSettings>();
	SecondsToRescan = FMath::Max(0.5f, Settings->RescanSeconds);
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	if (RoadFileLevel != UGameplayStatics::GetCurrentLevelName(this, true))
	{
		bRoadFileTried = false;
	}
	if (!bRoadFileTried && Settings->bShowRoads)
	{
		LoadRoadFile();
	}

	const AActor* Pawn = PlayerPawn.Get();
	Markers.Reset();
	// Rule order is draw order, so markers are kept grouped by rule.
	for (int32 RuleIndex = 0; RuleIndex < Settings->Markers.Num() && RuleIndex < RuleClasses.Num(); ++RuleIndex)
	{
		UClass* Class = RuleClasses[RuleIndex].Get();
		if (!Class)
		{
			continue;
		}
		const FDAMinimapMarkerRule& Rule = Settings->Markers[RuleIndex];
		for (TActorIterator<AActor> It(World, Class); It; ++It)
		{
			AActor* Actor = *It;
			if (!IsValid(Actor) || Actor == Pawn || (!Rule.RequiredActorTag.IsNone() && !Actor->ActorHasTag(Rule.RequiredActorTag)))
			{
				continue;
			}
			FMarker Marker;
			Marker.Actor = Actor;
			Marker.Rule = RuleIndex;
			const FVector Location = Actor->GetActorLocation();
			Marker.WorldXY = FVector2D(Location.X, Location.Y);
			Marker.RadiusCm = Rule.bDrawRadius ? ReadFloatProperty(*Actor, Rule.RadiusProperty) : 0.f;
			Marker.Label = DAUIMinimapNames::MarkerLabel(ReadLabelProperty(*Actor, Rule.LabelProperty), Settings->LabelPrefixesToStrip);
			Marker.bDead = ReadDeadFlag(*Actor, Rule.DeadFlag);
			Marker.bCalmAnimal = Rule.bColourCalmAnimals && ReadCalmAnimal(*Actor);
			Markers.Add(MoveTemp(Marker));
		}
	}

	TaggedRoads.Reset();
	if (Settings->bShowRoads && !Settings->RoadActorTag.IsNone())
	{
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(Settings->RoadActorTag))
			{
				AddTaggedRoad(**It);
			}
		}
	}

	// Road-file sites fill in until the level has real settlement actors there.
	SiteMarkers.Reset();
	if (Settings->bShowRoadFileSites)
	{
		for (const FMarker& Site : RoadFileSites)
		{
			const bool bCovered = Markers.ContainsByPredicate([&](const FMarker& Marker)
			{
				return Settings->Markers.IsValidIndex(Marker.Rule) && !Settings->Markers[Marker.Rule].bMoves
					&& FVector2D::DistSquared(Marker.WorldXY, Site.WorldXY) < SiteDedupeRadiusCm * SiteDedupeRadiusCm;
			});
			if (!bCovered)
			{
				SiteMarkers.Add(Site);
			}
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Layout

FVector2D UDAUIMinimap::GetViewportSizeLocal() const
{
	const FVector2D Pixels = UWidgetLayoutLibrary::GetViewportSize(const_cast<UDAUIMinimap*>(this));
	const float Scale = UWidgetLayoutLibrary::GetViewportScale(const_cast<UDAUIMinimap*>(this));
	return Scale > 0.f ? Pixels / Scale : Pixels;
}

FVector2D UDAUIMinimap::GetCurrentTopLeft() const
{
	const UDAUIMinimapPrefs* Prefs = UDAUIMinimapPrefs::Get();
	return DAUIMinimapLogic::ResolveTopLeft(Prefs->Corner, Prefs->Offset, Prefs->Size, GetViewportSizeLocal());
}

void UDAUIMinimap::ApplyLayout()
{
	const UDAUIMinimapSettings* Settings = GetDefault<UDAUIMinimapSettings>();
	UDAUIMinimapPrefs* Prefs = UDAUIMinimapPrefs::Get();
	const FVector2D Viewport = GetViewportSizeLocal();
	LastViewportSize = Viewport;
	const bool bSquare = Settings->bKeepSquare || Settings->Shape == EDAMinimapShape::Circle;
	Prefs->Size = DAUIMinimapLogic::ClampSize(Prefs->Size, Settings->MinSize, Settings->MaxSize, Viewport, bSquare);
	if (Viewport.X > 0.0 && Viewport.Y > 0.0)
	{
		// Keep it on screen after a resolution change, without moving it to another corner.
		const FVector2D TopLeft = DAUIMinimapLogic::ResolveTopLeft(Prefs->Corner, Prefs->Offset, Prefs->Size, Viewport);
		const FVector2D Anchor = DAUIMinimapLogic::CornerAnchor(Prefs->Corner);
		Prefs->Offset.X = Anchor.X < 0.5 ? TopLeft.X : Viewport.X - TopLeft.X - Prefs->Size.X;
		Prefs->Offset.Y = Anchor.Y < 0.5 ? TopLeft.Y : Viewport.Y - TopLeft.Y - Prefs->Size.Y;
	}

	UCanvasPanelSlot* CanvasSlot = Cast<UCanvasPanelSlot>(Slot);
	if (!CanvasSlot)
	{
		return;
	}
	const FVector2D Anchor = DAUIMinimapLogic::CornerAnchor(Prefs->Corner);
	CanvasSlot->SetAnchors(FAnchors(Anchor.X, Anchor.Y));
	CanvasSlot->SetAlignment(Anchor);
	CanvasSlot->SetAutoSize(false);
	CanvasSlot->SetPosition(FVector2D(Anchor.X > 0.5 ? -Prefs->Offset.X : Prefs->Offset.X, Anchor.Y > 0.5 ? -Prefs->Offset.Y : Prefs->Offset.Y));
	CanvasSlot->SetSize(Prefs->Size);
}

void UDAUIMinimap::PlaceAt(const FVector2D& TopLeft, const FVector2D& Size)
{
	const UDAUIMinimapSettings* Settings = GetDefault<UDAUIMinimapSettings>();
	UDAUIMinimapPrefs* Prefs = UDAUIMinimapPrefs::Get();
	const FVector2D Viewport = GetViewportSizeLocal();
	const bool bSquare = Settings->bKeepSquare || Settings->Shape == EDAMinimapShape::Circle;
	const FVector2D NewSize = DAUIMinimapLogic::ClampSize(Size, Settings->MinSize, Settings->MaxSize, Viewport, bSquare);
	FVector2D NewTopLeft = TopLeft;
	NewTopLeft.X = FMath::Clamp(NewTopLeft.X, 0.0, FMath::Max(0.0, Viewport.X - NewSize.X));
	NewTopLeft.Y = FMath::Clamp(NewTopLeft.Y, 0.0, FMath::Max(0.0, Viewport.Y - NewSize.Y));
	DAUIMinimapLogic::SnapToCorner(NewTopLeft, NewSize, Viewport, Prefs->Corner, Prefs->Offset);
	Prefs->Size = NewSize;
	ApplyLayout();
}

FVector2D UDAUIMinimap::GetResizeHandleOrigin(const FVector2D& Size) const
{
	// The handle sits in the inner corner (the one facing the middle of the screen), so dragging it grows the map inwards.
	const float Handle = GetDefault<UDAUIMinimapSettings>()->ResizeHandleSize;
	const FVector2D Anchor = DAUIMinimapLogic::CornerAnchor(UDAUIMinimapPrefs::Get()->Corner);
	return FVector2D(Anchor.X > 0.5 ? 0.0 : Size.X - Handle, Anchor.Y > 0.5 ? 0.0 : Size.Y - Handle);
}

bool UDAUIMinimap::IsOverResizeHandle(const FGeometry& Geometry, const FVector2D& ScreenPosition) const
{
	const FVector2D Local = FVector2D(Geometry.AbsoluteToLocal(ScreenPosition));
	const FVector2D Origin = GetResizeHandleOrigin(FVector2D(Geometry.GetLocalSize()));
	const float Handle = GetDefault<UDAUIMinimapSettings>()->ResizeHandleSize;
	return Local.X >= Origin.X && Local.X <= Origin.X + Handle && Local.Y >= Origin.Y && Local.Y <= Origin.Y + Handle;
}

void UDAUIMinimap::UpdateVisibility()
{
	const UDAUIMinimapSettings* Settings = GetDefault<UDAUIMinimapSettings>();
	const UDAUIMinimapPrefs* Prefs = UDAUIMinimapPrefs::Get();
	ESlateVisibility Wanted = ESlateVisibility::HitTestInvisible;
	if (!Settings->bEnabled)
	{
		Wanted = ESlateVisibility::Collapsed;
	}
	else if (bLayoutMode)
	{
		Wanted = ESlateVisibility::Visible;
	}
	else if (!Prefs->bVisible || (bWindowOpen && Settings->bHideWhileWindowOpen))
	{
		Wanted = ESlateVisibility::Collapsed;
	}
	if (GetVisibility() != Wanted)
	{
		SetVisibility(Wanted);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Player controls

void UDAUIMinimap::SetLayoutMode(bool bOn)
{
	if (bLayoutMode == bOn)
	{
		return;
	}
	bLayoutMode = bOn;
	Drag = EDrag::None;
	if (!bOn)
	{
		UDAUIMinimapPrefs::Get()->Save();
	}
	ZoomLabelSeconds = 0.f;
	UpdateVisibility();
}

void UDAUIMinimap::Zoom(int32 Steps)
{
	const UDAUIMinimapSettings* Settings = GetDefault<UDAUIMinimapSettings>();
	if (!Settings->bPlayerCanZoom || Steps == 0)
	{
		return;
	}
	UDAUIMinimapPrefs* Prefs = UDAUIMinimapPrefs::Get();
	Prefs->ZoomMetres = DAUIMinimapLogic::StepZoom(Prefs->ZoomMetres, Settings->ZoomLevelsMetres, Steps);
	Prefs->Save();
	ZoomLabelSeconds = ZoomLabelShowSeconds;
}

void UDAUIMinimap::ToggleVisible()
{
	UDAUIMinimapPrefs* Prefs = UDAUIMinimapPrefs::Get();
	Prefs->bVisible = !Prefs->bVisible;
	Prefs->Save();
	UpdateVisibility();
}

void UDAUIMinimap::ToggleRotateWithPlayer()
{
	UDAUIMinimapPrefs* Prefs = UDAUIMinimapPrefs::Get();
	Prefs->bRotateWithPlayer = !Prefs->bRotateWithPlayer;
	Prefs->Save();
}

void UDAUIMinimap::ResetLayout()
{
	UDAUIMinimapPrefs::Get()->Reset(*GetDefault<UDAUIMinimapSettings>());
	ApplyLayout();
	UpdateVisibility();
}

void UDAUIMinimap::SetWindowOpen(bool bOpen)
{
	if (bWindowOpen != bOpen)
	{
		bWindowOpen = bOpen;
		UpdateVisibility();
	}
}

FReply UDAUIMinimap::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (!bLayoutMode || InMouseEvent.GetEffectingButton() != EKeys::LeftMouseButton)
	{
		return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
	}
	const UDAUIMinimapSettings* Settings = GetDefault<UDAUIMinimapSettings>();
	const UDAUIMinimapPrefs* Prefs = UDAUIMinimapPrefs::Get();
	if (Settings->bPlayerCanResize && IsOverResizeHandle(InGeometry, InMouseEvent.GetScreenSpacePosition()))
	{
		Drag = EDrag::Resize;
	}
	else if (Settings->bPlayerCanMove)
	{
		Drag = EDrag::Move;
	}
	else
	{
		return FReply::Handled();
	}
	DragStartMouse = InMouseEvent.GetScreenSpacePosition();
	DragStartTopLeft = GetCurrentTopLeft();
	DragStartSize = Prefs->Size;
	DragAnchor = DAUIMinimapLogic::CornerAnchor(Prefs->Corner);
	DragScale = FMath::Max(0.01f, InGeometry.Scale);
	return FReply::Handled().CaptureMouse(TakeWidget());
}

FReply UDAUIMinimap::NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (Drag == EDrag::None)
	{
		return Super::NativeOnMouseMove(InGeometry, InMouseEvent);
	}
	const FVector2D Delta = (FVector2D(InMouseEvent.GetScreenSpacePosition()) - DragStartMouse) / DragScale;
	if (Drag == EDrag::Move)
	{
		PlaceAt(DragStartTopLeft + Delta, DragStartSize);
	}
	else
	{
		// The outer corner (against the screen edge) stays put; the inner corner follows the mouse.
		const FVector2D Outer = DragStartTopLeft + DragStartSize * DragAnchor;
		const FVector2D Inner = DragStartTopLeft + DragStartSize * (FVector2D(1.0, 1.0) - DragAnchor) + Delta;
		const FVector2D Wanted = (Inner - Outer).GetAbs();
		const UDAUIMinimapSettings* Settings = GetDefault<UDAUIMinimapSettings>();
		const bool bSquare = Settings->bKeepSquare || Settings->Shape == EDAMinimapShape::Circle;
		const FVector2D NewSize = DAUIMinimapLogic::ClampSize(Wanted, Settings->MinSize, Settings->MaxSize, GetViewportSizeLocal(), bSquare);
		PlaceAt(Outer - NewSize * DragAnchor, NewSize);
	}
	return FReply::Handled();
}

FReply UDAUIMinimap::NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (Drag == EDrag::None)
	{
		return Super::NativeOnMouseButtonUp(InGeometry, InMouseEvent);
	}
	Drag = EDrag::None;
	UDAUIMinimapPrefs::Get()->Save();
	return FReply::Handled().ReleaseMouseCapture();
}

FReply UDAUIMinimap::NativeOnMouseWheel(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (!bLayoutMode)
	{
		return Super::NativeOnMouseWheel(InGeometry, InMouseEvent);
	}
	const float Wheel = InMouseEvent.GetWheelDelta();
	const UDAUIMinimapSettings* Settings = GetDefault<UDAUIMinimapSettings>();
	if (InMouseEvent.IsControlDown() && Settings->bPlayerCanResize)
	{
		// Ctrl + wheel resizes around the outer corner.
		const UDAUIMinimapPrefs* Prefs = UDAUIMinimapPrefs::Get();
		const FVector2D Anchor = DAUIMinimapLogic::CornerAnchor(Prefs->Corner);
		const FVector2D TopLeft = GetCurrentTopLeft();
		const FVector2D Outer = TopLeft + Prefs->Size * Anchor;
		const double Step = Wheel > 0.f ? 20.0 : -20.0;
		const bool bSquare = Settings->bKeepSquare || Settings->Shape == EDAMinimapShape::Circle;
		const FVector2D NewSize = DAUIMinimapLogic::ClampSize(Prefs->Size + FVector2D(Step, Step), Settings->MinSize, Settings->MaxSize, GetViewportSizeLocal(), bSquare);
		PlaceAt(Outer - NewSize * Anchor, NewSize);
		UDAUIMinimapPrefs::Get()->Save();
	}
	else
	{
		Zoom(Wheel > 0.f ? -1 : 1);
	}
	return FReply::Handled();
}

FReply UDAUIMinimap::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (!bLayoutMode)
	{
		return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
	}
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::R)
	{
		ToggleRotateWithPlayer();
		return FReply::Handled();
	}
	if (Key == EKeys::BackSpace || Key == EKeys::Delete)
	{
		ResetLayout();
		return FReply::Handled();
	}
	if (Key == EKeys::Escape || Key == EKeys::Enter)
	{
		if (UDAUISubsystem* UI = GetWorld() ? GetWorld()->GetSubsystem<UDAUISubsystem>() : nullptr)
		{
			UI->SetMinimapLayoutMode(false);
		}
		return FReply::Handled();
	}
	// Everything else (including the toggle key) goes on to the game.
	return FReply::Unhandled();
}

// ---------------------------------------------------------------------------------------------------------------------
// Tick and paint

double UDAUIMinimap::GetPixelsPerCm(const FVector2D& HalfSize) const
{
	const double Radius = FMath::Min(HalfSize.X, HalfSize.Y);
	const double Metres = FMath::Max(5.0, static_cast<double>(UDAUIMinimapPrefs::Get()->ZoomMetres));
	return Radius / (Metres * 100.0);
}

double UDAUIMinimap::GetMapTurn() const
{
	return UDAUIMinimapPrefs::Get()->bRotateWithPlayer ? CameraHeading : 0.0;
}

FSlateFontInfo UDAUIMinimap::GetFont(int32 Size) const
{
	const UDAUITheme* Theme = DAUIBuild::GetTheme();
	if (Theme && Theme->HasFont(Theme->BodyFont))
	{
		FSlateFontInfo Font = Theme->BodyFont;
		Font.Size = Size;
		return Font;
	}
	return FCoreStyle::GetDefaultFontStyle("Regular", Size);
}

void UDAUIMinimap::UpdateBackgroundMaterial(const FVector2D& HalfSize)
{
	const double SpanX = WorldMax.X - WorldMin.X;
	const double SpanY = WorldMax.Y - WorldMin.Y;
	if (!BackgroundMID || SpanX <= 0.0 || SpanY <= 0.0 || HalfSize.X <= 0.0)
	{
		return;
	}
	const double Ppc = GetPixelsPerCm(HalfSize);
	BackgroundMID->SetScalarParameterValue(TEXT("CenterU"), static_cast<float>((PlayerXY.Y - WorldMin.Y) / SpanY));
	BackgroundMID->SetScalarParameterValue(TEXT("CenterV"), static_cast<float>(1.0 - (PlayerXY.X - WorldMin.X) / SpanX));
	BackgroundMID->SetScalarParameterValue(TEXT("SpanU"), static_cast<float>((2.0 * HalfSize.X / Ppc) / SpanY));
	BackgroundMID->SetScalarParameterValue(TEXT("SpanV"), static_cast<float>((2.0 * HalfSize.Y / Ppc) / SpanX));
	BackgroundMID->SetScalarParameterValue(TEXT("Angle"), static_cast<float>(GetMapTurn()));
}

void UDAUIMinimap::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	const APlayerController* PC = GetOwningPlayer();
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	bHasPlayer = Pawn != nullptr;
	PlayerPawn = const_cast<APawn*>(Pawn);
	if (Pawn)
	{
		const FVector Location = Pawn->GetActorLocation();
		PlayerXY = FVector2D(Location.X, Location.Y);
		PlayerZ = Location.Z;
		PlayerHeading = DAUIMapLogic::HeadingDegrees(Pawn->GetActorRotation().Yaw);
		CameraHeading = DAUIMapLogic::HeadingDegrees(PC->GetControlRotation().Yaw);
	}

	const FVector2D Viewport = GetViewportSizeLocal();
	if (!Viewport.Equals(LastViewportSize, 0.5))
	{
		ApplyLayout();
	}

	SecondsToRescan -= InDeltaTime;
	if (SecondsToRescan <= 0.f)
	{
		Rescan();
	}
	else
	{
		UpdateDeadFlags();
	}
	UpdateGroundView(FVector2D(MyGeometry.GetLocalSize()));
	ZoomLabelSeconds = FMath::Max(0.f, ZoomLabelSeconds - InDeltaTime);
	UpdateBackgroundMaterial(FVector2D(MyGeometry.GetLocalSize()) * 0.5);
	UpdateVisibility();
}

int32 UDAUIMinimap::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	int32 Layer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);

	const UDAUIMinimapSettings* Settings = GetDefault<UDAUIMinimapSettings>();
	const UDAUIMinimapPrefs* Prefs = UDAUIMinimapPrefs::Get();
	const UDAUITheme* Theme = DAUIBuild::GetTheme();
	const FVector2D Size = FVector2D(AllottedGeometry.GetLocalSize());
	if (Size.X < 8.0 || Size.Y < 8.0)
	{
		return Layer;
	}
	const FVector2D Half = Size * 0.5;
	const EDAMinimapShape Shape = Settings->Shape;
	const bool bCircle = Shape == EDAMinimapShape::Circle;
	const double Ppc = GetPixelsPerCm(Half);
	const double Turn = GetMapTurn();
	const float ZoomMetres = Prefs->ZoomMetres;
	const FLinearColor Fade = InWidgetStyle.GetColorAndOpacityTint();
	const FVector2D Anchor = DAUIMinimapLogic::CornerAnchor(Prefs->Corner);

	// Helpers. Local points are from the centre; paint points are from the top-left.
	auto ToLocal = [&](const FVector2D& World) { return DAUIMinimapLogic::WorldToLocal(World, PlayerXY, Ppc, Turn); };
	auto DrawBox = [&](const FVector2D& TopLeft, const FVector2D& BoxSize, const FSlateBrush* Brush, const FLinearColor& Tint, int32 OnLayer)
	{
		FSlateDrawElement::MakeBox(OutDrawElements, OnLayer,
			AllottedGeometry.ToPaintGeometry(FVector2f(BoxSize), FSlateLayoutTransform(FVector2f(TopLeft))),
			Brush, ESlateDrawEffect::None, Tint * Fade);
	};
	auto DrawLine = [&](const TArray<FVector2f>& Points, const FLinearColor& Color, float Thickness, int32 OnLayer)
	{
		FSlateDrawElement::MakeLines(OutDrawElements, OnLayer, AllottedGeometry.ToPaintGeometry(), Points, ESlateDrawEffect::None,
			Color * Fade, true, Thickness);
	};
	auto DrawClippedSegment = [&](const FVector2D& A, const FVector2D& B, const FLinearColor& Color, float Thickness, int32 OnLayer)
	{
		FVector2D CA;
		FVector2D CB;
		if (DAUIMinimapLogic::ClipSegment(A, B, Half, Shape, CA, CB))
		{
			DrawLine({ FVector2f(CA + Half), FVector2f(CB + Half) }, Color, Thickness, OnLayer);
		}
	};
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	// HAlign: 0 = Pos is the left edge, 0.5 = centre, 1 = right edge. Pos is in paint space, vertical centre.
	auto DrawText = [&](const FString& Text, const FVector2D& Pos, int32 FontSize, const FLinearColor& Color, float HAlign, int32 OnLayer)
	{
		const FSlateFontInfo Font = GetFont(FontSize);
		const FVector2D TextSize = FVector2D(Measure->Measure(Text, Font));
		const FVector2D TopLeft(Pos.X - TextSize.X * HAlign, Pos.Y - TextSize.Y * 0.5);
		// A soft shadow so labels read on any map picture.
		FSlateDrawElement::MakeText(OutDrawElements, OnLayer, AllottedGeometry.ToPaintGeometry(FVector2f(TextSize), FSlateLayoutTransform(FVector2f(TopLeft + FVector2D(1.0, 1.0)))),
			Text, Font, ESlateDrawEffect::None, FLinearColor(0.f, 0.f, 0.f, 0.75f) * Fade);
		FSlateDrawElement::MakeText(OutDrawElements, OnLayer + 1, AllottedGeometry.ToPaintGeometry(FVector2f(TextSize), FSlateLayoutTransform(FVector2f(TopLeft))),
			Text, Font, ESlateDrawEffect::None, Color * Fade);
	};

	// ---- Background ----
	++Layer;
	if (bCircle)
	{
		DrawBox(FVector2D::ZeroVector, Size, &RoundBackgroundBrush, Settings->BackgroundColor, Layer);
	}
	else if (UDAUITheme::IsSet(Settings->BackgroundBrush))
	{
		DrawBox(FVector2D::ZeroVector, Size, &Settings->BackgroundBrush, FLinearColor::White, Layer);
	}
	else if (Theme && UDAUITheme::IsSet(Theme->MinimapBackground))
	{
		DrawBox(FVector2D::ZeroVector, Size, &Theme->MinimapBackground, FLinearColor::White, Layer);
	}
	else
	{
		DrawBox(FVector2D::ZeroVector, Size, &SolidBrush, Settings->BackgroundColor, Layer);
	}

	if (!bCircle)
	{
		OutDrawElements.PushClip(FSlateClippingZone(AllottedGeometry));
	}

	++Layer;
	if (BackgroundMID)
	{
		DrawBox(FVector2D::ZeroVector, Size, &MaterialBrush, FLinearColor::White, Layer);
	}
	else if (GroundCapture && !bCircle && GroundBrush.GetResourceObject())
	{
		// Live top-down camera; it already turns with the map.
		DrawBox(FVector2D::ZeroVector, Size, &GroundBrush, FLinearColor::White, Layer);
	}
	else if (MapTexture && !bCircle && Turn == 0.0 && WorldMax.X > WorldMin.X && WorldMax.Y > WorldMin.Y)
	{
		// The visible window of the map picture, cut to the picture's edges.
		const double SpanX = WorldMax.X - WorldMin.X;
		const double SpanY = WorldMax.Y - WorldMin.Y;
		const double HalfEastCm = Half.X / Ppc;
		const double HalfNorthCm = Half.Y / Ppc;
		const double U0 = (PlayerXY.Y - HalfEastCm - WorldMin.Y) / SpanY;
		const double U1 = (PlayerXY.Y + HalfEastCm - WorldMin.Y) / SpanY;
		const double V0 = 1.0 - (PlayerXY.X + HalfNorthCm - WorldMin.X) / SpanX;
		const double V1 = 1.0 - (PlayerXY.X - HalfNorthCm - WorldMin.X) / SpanX;
		const double CU0 = FMath::Max(0.0, U0);
		const double CU1 = FMath::Min(1.0, U1);
		const double CV0 = FMath::Max(0.0, V0);
		const double CV1 = FMath::Min(1.0, V1);
		if (CU0 < CU1 && CV0 < CV1)
		{
			FSlateBrush Window = MapBrush;
			Window.SetUVRegion(FBox2f(FVector2f(static_cast<float>(CU0), static_cast<float>(CV0)), FVector2f(static_cast<float>(CU1), static_cast<float>(CV1))));
			const FVector2D TopLeft((CU0 - U0) / (U1 - U0) * Size.X, (CV0 - V0) / (V1 - V0) * Size.Y);
			const FVector2D BottomRight((CU1 - U0) / (U1 - U0) * Size.X, (CV1 - V0) / (V1 - V0) * Size.Y);
			DrawBox(TopLeft, BottomRight - TopLeft, &Window, FLinearColor::White, Layer);
		}
	}

	const double ViewRadiusCm = Half.Size() / Ppc;

	// ---- Grid ----
	++Layer;
	if (Settings->GridSpacingMetres > 0.f)
	{
		const double Spacing = Settings->GridSpacingMetres * 100.0;
		if (Spacing * Ppc >= 12.0)
		{
			const double StartX = FMath::FloorToDouble((PlayerXY.X - ViewRadiusCm) / Spacing) * Spacing;
			const double StartY = FMath::FloorToDouble((PlayerXY.Y - ViewRadiusCm) / Spacing) * Spacing;
			for (int32 i = 0; i < 80 && StartX + i * Spacing <= PlayerXY.X + ViewRadiusCm; ++i)
			{
				const double X = StartX + i * Spacing;
				DrawClippedSegment(ToLocal(FVector2D(X, PlayerXY.Y - ViewRadiusCm)), ToLocal(FVector2D(X, PlayerXY.Y + ViewRadiusCm)), Settings->GridColor, 1.f, Layer);
			}
			for (int32 i = 0; i < 80 && StartY + i * Spacing <= PlayerXY.Y + ViewRadiusCm; ++i)
			{
				const double Y = StartY + i * Spacing;
				DrawClippedSegment(ToLocal(FVector2D(PlayerXY.X - ViewRadiusCm, Y)), ToLocal(FVector2D(PlayerXY.X + ViewRadiusCm, Y)), Settings->GridColor, 1.f, Layer);
			}
		}
	}

	// ---- Roads ----
	++Layer;
	if (Settings->bShowRoads)
	{
		const float Thickness = FMath::Clamp(static_cast<float>(Settings->RoadWidthMetres * 100.0 * Ppc), Settings->RoadMinThickness, Settings->RoadMaxThickness);
		auto DrawRoads = [&](const TArray<TArray<FVector2D>>& Roads)
		{
			for (const TArray<FVector2D>& Road : Roads)
			{
				for (int32 i = 1; i < Road.Num(); ++i)
				{
					DrawClippedSegment(ToLocal(Road[i - 1]), ToLocal(Road[i]), Settings->RoadColor, Thickness, Layer);
				}
			}
		};
		DrawRoads(FileRoads);
		DrawRoads(TaggedRoads);
	}

	// ---- Markers ----
	struct FLabel
	{
		FString Text;
		FVector2D Paint;
	};
	TArray<FLabel> Labels;
	const int32 RingLayer = ++Layer;
	const int32 DotLayer = ++Layer;
	Layer += 2;
	auto DrawDot = [&](const FVector2D& Local, float DotSize, const FSlateBrush* Icon, const FLinearColor& Color)
	{
		const FVector2D Paint = Local + Half;
		if (Icon && UDAUITheme::IsSet(*Icon))
		{
			DrawBox(Paint - FVector2D(DotSize, DotSize) * 0.5, FVector2D(DotSize, DotSize), Icon, Color, DotLayer);
			return;
		}
		const double Outline = DotSize + 2.0;
		DrawBox(Paint - FVector2D(Outline, Outline) * 0.5, FVector2D(Outline, Outline), &DotBrush, FLinearColor(0.f, 0.f, 0.f, 0.65f), DotLayer);
		DrawBox(Paint - FVector2D(DotSize, DotSize) * 0.5, FVector2D(DotSize, DotSize), &DotBrush, Color, DotLayer + 1);
	};

	for (const FMarker& Site : SiteMarkers)
	{
		const FVector2D Local = ToLocal(Site.WorldXY);
		if (DAUIMinimapLogic::IsInside(Local, Half, Shape))
		{
			DrawDot(Local, 9.f, nullptr, Settings->SiteColor);
			if (ZoomMetres <= 1200.f && !Site.Label.IsEmpty())
			{
				Labels.Add({ Site.Label, Local + Half + FVector2D(0.0, -12.0) });
			}
		}
	}

	TArray<int32> DrawnPerRule;
	DrawnPerRule.SetNumZeroed(Settings->Markers.Num());
	for (const FMarker& Marker : Markers)
	{
		if (!Settings->Markers.IsValidIndex(Marker.Rule))
		{
			continue;
		}
		const FDAMinimapMarkerRule& Rule = Settings->Markers[Marker.Rule];
		if (Marker.bDead)
		{
			continue;
		}
		if ((Rule.HideWhenZoomedOutPastMetres > 0.f && ZoomMetres > Rule.HideWhenZoomedOutPastMetres) || DrawnPerRule[Marker.Rule] >= Rule.MaxCount)
		{
			continue;
		}
		FVector2D World = Marker.WorldXY;
		if (Rule.bMoves)
		{
			const AActor* Actor = Marker.Actor.Get();
			if (!Actor)
			{
				continue;
			}
			const FVector Location = Actor->GetActorLocation();
			World = FVector2D(Location.X, Location.Y);
		}
		if (Rule.MaxDistanceMetres > 0.f && FVector2D::DistSquared(World, PlayerXY) > FMath::Square(Rule.MaxDistanceMetres * 100.0))
		{
			continue;
		}
		FVector2D Local = ToLocal(World);

		if (Rule.bDrawRadius && Marker.RadiusCm > 0.f)
		{
			const double RadiusPx = Marker.RadiusCm * Ppc;
			if (RadiusPx >= 3.0 && Local.Size() - RadiusPx <= Half.Size())
			{
				const TArray<FVector2D> Ring = DAUIMinimapLogic::CirclePoints(Local, RadiusPx, 40);
				for (int32 i = 1; i < Ring.Num(); ++i)
				{
					DrawClippedSegment(Ring[i - 1], Ring[i], Rule.RadiusColor, 1.5f, RingLayer);
				}
			}
		}

		const bool bInside = DAUIMinimapLogic::IsInside(Local, Half - FVector2D(Rule.Size, Rule.Size) * 0.25, Shape);
		if (!bInside)
		{
			if (!Rule.bPinToEdge)
			{
				continue;
			}
			Local = DAUIMinimapLogic::PinToEdge(Local, Half, Shape, Rule.Size * 0.5 + 2.0);
		}
		DrawDot(Local, Rule.Size, &Rule.Icon, Marker.bCalmAnimal ? Rule.CalmAnimalColor : Rule.Color);
		++DrawnPerRule[Marker.Rule];
		if (bInside && !Marker.Label.IsEmpty() && ZoomMetres <= Rule.LabelMaxZoomMetres)
		{
			Labels.Add({ Marker.Label, Local + Half + FVector2D(0.0, -(Rule.Size * 0.5 + 7.0)) });
		}
	}

	// ---- Labels ----
	for (const FLabel& Label : Labels)
	{
		DrawText(Label.Text, Label.Paint, Settings->LabelFontSize, Settings->LabelColor, 0.5f, Layer);
	}
	Layer += 2;

	// ---- Player ----
	++Layer;
	if (bHasPlayer)
	{
		// The arrow shows where the character faces; with a turning map, relative to the camera.
		const double ArrowAngle = PlayerHeading - Turn;
		const double ConeAngle = CameraHeading - Turn;
		const float S = Settings->PlayerSize;
		if (Settings->bShowViewCone)
		{
			const double Length = FMath::Min(Half.X, Half.Y) * 0.45;
			const FVector2D Left = RotateClockwise(FVector2D(0.0, -Length), ConeAngle - 40.0);
			const FVector2D Right = RotateClockwise(FVector2D(0.0, -Length), ConeAngle + 40.0);
			const FLinearColor ConeColor(Settings->PlayerColor.R, Settings->PlayerColor.G, Settings->PlayerColor.B, 0.22f);
			DrawLine({ FVector2f(Left + Half), FVector2f(Half), FVector2f(Right + Half) }, ConeColor, 1.5f, Layer);
		}
		if (UDAUITheme::IsSet(Settings->PlayerIcon))
		{
			FSlateDrawElement::MakeRotatedBox(OutDrawElements, Layer + 1,
				AllottedGeometry.ToPaintGeometry(FVector2f(S, S), FSlateLayoutTransform(FVector2f(Half - FVector2D(S, S) * 0.5))),
				&Settings->PlayerIcon, ESlateDrawEffect::None, FMath::DegreesToRadians(static_cast<float>(ArrowAngle)),
				TOptional<FVector2f>(), FSlateDrawElement::RelativeToElement, Settings->PlayerColor * Fade);
		}
		else
		{
			const FVector2D Shape2D[] = {
				FVector2D(0.0, -S * 0.55), FVector2D(-S * 0.4, S * 0.4), FVector2D(0.0, S * 0.15), FVector2D(S * 0.4, S * 0.4), FVector2D(0.0, -S * 0.55) };
			TArray<FVector2f> Points;
			for (const FVector2D& P : Shape2D)
			{
				Points.Add(FVector2f(RotateClockwise(P, ArrowAngle) + Half));
			}
			DrawLine(Points, FLinearColor(0.f, 0.f, 0.f, 0.8f), 4.f, Layer + 1);
			DrawLine(Points, Settings->PlayerColor, 2.f, Layer + 2);
		}
	}
	Layer += 3;

	// ---- Compass letters on the rim ----
	if (Settings->bShowCompassLetters)
	{
		struct FDir { FVector2D World; const TCHAR* Letter; };
		const FDir Dirs[] = { { FVector2D(1.0, 0.0), TEXT("N") }, { FVector2D(0.0, 1.0), TEXT("E") }, { FVector2D(-1.0, 0.0), TEXT("S") }, { FVector2D(0.0, -1.0), TEXT("W") } };
		for (const FDir& Dir : Dirs)
		{
			const FVector2D Way = DAUIMinimapLogic::WorldToLocal(Dir.World, FVector2D::ZeroVector, 1.0, Turn).GetSafeNormal();
			const FVector2D OnRim = DAUIMinimapLogic::PinToEdge(Way * 1.0e6, Half, Shape, 9.0);
			const bool bNorth = Dir.Letter[0] == TEXT('N');
			DrawText(Dir.Letter, OnRim + Half, bNorth ? 12 : 10, bNorth ? DAUIBuild::AccentColor() : DAUIBuild::DimTextColor(), 0.5f, Layer);
		}
		Layer += 2;
	}

	if (!bCircle)
	{
		OutDrawElements.PopClip();
	}

	// ---- Frame ----
	++Layer;
	if (bCircle)
	{
		if (UDAUITheme::IsSet(Settings->FrameBrush))
		{
			DrawBox(FVector2D::ZeroVector, Size, &Settings->FrameBrush, FLinearColor::White, Layer);
		}
		else if (UDAUITheme::IsSet(KitCircleRingBrush))
		{
			const FVector2D Overhang = Size * 0.065;
			DrawBox(-Overhang, Size + Overhang * 2.0, &KitCircleRingBrush, FLinearColor::White, Layer);
		}
		else if (Theme && UDAUITheme::IsSet(Theme->MinimapCircleFrame))
		{
			const FVector2D Overhang = Size * 0.05;
			DrawBox(-Overhang, Size + Overhang * 2.0, &Theme->MinimapCircleFrame, FLinearColor::White, Layer);
		}
		else
		{
			DrawBox(FVector2D::ZeroVector, Size, &RoundFrameBrush, FLinearColor::White, Layer);
		}
	}
	else if (UDAUITheme::IsSet(Settings->FrameBrush))
	{
		DrawBox(FVector2D::ZeroVector, Size, &Settings->FrameBrush, FLinearColor::White, Layer);
	}
	else if (Theme && UDAUITheme::IsSet(Theme->MinimapFrame))
	{
		DrawBox(FVector2D::ZeroVector, Size, &Theme->MinimapFrame, FLinearColor::White, Layer);
	}
	else if (Settings->BorderThickness > 0.f)
	{
		const float Inset = Settings->BorderThickness * 0.5f;
		DrawLine({ FVector2f(Inset, Inset), FVector2f(Size.X - Inset, Inset), FVector2f(Size.X - Inset, Size.Y - Inset), FVector2f(Inset, Size.Y - Inset), FVector2f(Inset, Inset) },
			Settings->BorderColor, Settings->BorderThickness, Layer);
	}

	// ---- Text outside the minimap: towards the middle of the screen, aligned to the outer side ----
	++Layer;
	const float OuterAlign = Anchor.X > 0.5 ? 1.f : 0.f;
	const double OuterX = Anchor.X > 0.5 ? Size.X : 0.0;
	const bool bTextAbove = Anchor.Y > 0.5;
	double TextY = bTextAbove ? -9.0 : Size.Y + 9.0;
	const double LineStep = bTextAbove ? -15.0 : 15.0;

	if (ZoomLabelSeconds > 0.f || bLayoutMode)
	{
		DrawText(FString::Printf(TEXT("%d m"), FMath::RoundToInt(ZoomMetres)), FVector2D(Anchor.X > 0.5 ? 6.0 : Size.X - 6.0, Size.Y - 10.0), 10,
			DAUIBuild::AccentColor(), Anchor.X > 0.5 ? 0.f : 1.f, Layer);
	}
	if (Settings->bShowCoordinates && bHasPlayer)
	{
		const FString Coords = FString::Printf(TEXT("%s %03d   %d m E, %d m N"), DAUIMapLogic::HeadingLabel(PlayerHeading),
			FMath::RoundToInt(PlayerHeading) % 360, FMath::RoundToInt32(PlayerXY.Y / 100.0), FMath::RoundToInt32(PlayerXY.X / 100.0));
		DrawText(Coords, FVector2D(OuterX, TextY), 10, DAUIBuild::DimTextColor(), OuterAlign, Layer);
		TextY += LineStep;
	}

	// ---- Layout mode ----
	if (bLayoutMode)
	{
		Layer += 2;
		const float Pulse = 0.55f + 0.45f * FMath::Abs(FMath::Sin(static_cast<float>(FPlatformTime::Seconds()) * 3.f));
		const FLinearColor Accent = DAUIBuild::AccentColor();
		const FLinearColor Edge(Accent.R, Accent.G, Accent.B, Pulse);
		DrawLine({ FVector2f(1.f, 1.f), FVector2f(Size.X - 1.f, 1.f), FVector2f(Size.X - 1.f, Size.Y - 1.f), FVector2f(1.f, Size.Y - 1.f), FVector2f(1.f, 1.f) }, Edge, 2.f, Layer);
		if (Settings->bPlayerCanResize)
		{
			const float Handle = Settings->ResizeHandleSize;
			DrawBox(GetResizeHandleOrigin(Size), FVector2D(Handle, Handle), &SolidBrush, FLinearColor(Accent.R, Accent.G, Accent.B, 0.85f), Layer + 1);
		}
		const TCHAR* Help[] = {
			TEXT("Drag to move.  Drag the gold square to resize (or Ctrl + wheel)."),
			TEXT("Wheel: zoom.  R: turn the map with you.  Backspace: reset."),
			TEXT("Shift + N, Enter or Esc: done."),
		};
		for (const TCHAR* Line : Help)
		{
			DrawText(Line, FVector2D(OuterX, TextY), 10, FLinearColor::White, OuterAlign, Layer + 2);
			TextY += LineStep;
		}
		// Legend: what each colour means.
		for (int32 i = 0; i < Settings->Markers.Num() && i < RuleClasses.Num(); ++i)
		{
			const FDAMinimapMarkerRule& Rule = Settings->Markers[i];
			if (!RuleClasses[i].IsValid())
			{
				continue;
			}
			const FString Name = Rule.DisplayName.IsEmpty() ? Rule.ActorClass.GetAssetName() : Rule.DisplayName.ToString();
			const double DotX = Anchor.X > 0.5 ? Size.X - 5.0 : 5.0;
			const FVector2D Dot(DotX - Half.X, TextY - Half.Y);
			DrawBox(Dot + Half - FVector2D(4.0, 4.0), FVector2D(8.0, 8.0), &DotBrush, Rule.Color, Layer + 2);
			DrawText(Name, FVector2D(Anchor.X > 0.5 ? Size.X - 14.0 : 14.0, TextY), 10, DAUIBuild::DimTextColor(), OuterAlign, Layer + 2);
			TextY += LineStep;
			if (Rule.bColourCalmAnimals)
			{
				const FVector2D CalmDot(DotX - Half.X, TextY - Half.Y);
				DrawBox(CalmDot + Half - FVector2D(4.0, 4.0), FVector2D(8.0, 8.0), &DotBrush, Rule.CalmAnimalColor, Layer + 2);
				DrawText(TEXT("Calm animals"), FVector2D(Anchor.X > 0.5 ? Size.X - 14.0 : 14.0, TextY), 10, DAUIBuild::DimTextColor(), OuterAlign, Layer + 2);
				TextY += LineStep;
			}
		}
		if (Settings->bShowRoads && (FileRoads.Num() > 0 || TaggedRoads.Num() > 0))
		{
			DrawText(TEXT("Lines: roads"), FVector2D(OuterX, TextY), 10, Settings->RoadColor, OuterAlign, Layer + 2);
		}
		Layer += 4;
	}

	return Layer;
}

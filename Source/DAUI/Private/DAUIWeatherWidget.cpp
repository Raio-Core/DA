// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUIWeatherWidget.h"

#include "Brushes/SlateColorBrush.h"
#include "Chat/DAChatComponent.h"
#include "DAPlayerState.h"
#include "DAUISettings.h"
#include "DAUITheme.h"
#include "DAUIUserPrefs.h"
#include "DAUIWeatherLogic.h"
#include "DAUIWidgets.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/IConsoleManager.h"
#include "Math/RandomStream.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Weather/DAWeatherStatusComponent.h"

namespace DAUIWeatherWidgetPrivate
{
#if !UE_BUILD_SHIPPING
	static TAutoConsoleVariable<float> CVarPreviewChill(TEXT("DA.UI.PreviewChill"), -1.f,
		TEXT("Shows the HUD as if you were this cold (0..1). Changes nothing in the game. -1 = off."));
	static TAutoConsoleVariable<float> CVarPreviewWetness(TEXT("DA.UI.PreviewWetness"), -1.f,
		TEXT("Shows the HUD as if you were this wet (0..1). Changes nothing in the game. -1 = off."));
#endif

	enum class ESign : uint8 { Cold, Wet, Hot };

	/** The built-in shapes as lines in a box from -1 to 1, y down. */
	TArray<TArray<FVector2f>> MakeShape(ESign Sign)
	{
		TArray<TArray<FVector2f>> Strokes;
		if (Sign == ESign::Cold)
		{
			// Six arms, each with a pair of barbs.
			for (int32 Arm = 0; Arm < 6; ++Arm)
			{
				const float Angle = UE_PI / 6.f + UE_PI / 3.f * Arm;
				const FVector2f Along(FMath::Cos(Angle), FMath::Sin(Angle));
				const FVector2f Across(-Along.Y, Along.X);
				Strokes.Add({ FVector2f::ZeroVector, Along * 0.95f });
				Strokes.Add({ Along * 0.85f + Across * 0.28f, Along * 0.55f, Along * 0.85f - Across * 0.28f });
			}
		}
		else if (Sign == ESign::Wet)
		{
			// A point on top of a round belly.
			TArray<FVector2f> Drop = { FVector2f(0.f, -0.95f) };
			for (int32 Step = 0; Step <= 12; ++Step)
			{
				const float Angle = -0.15f * UE_PI + 1.3f * UE_PI * Step / 12.f;
				Drop.Add(FVector2f(0.62f * FMath::Cos(Angle), 0.3f + 0.62f * FMath::Sin(Angle)));
			}
			Drop.Add(FVector2f(0.f, -0.95f));
			Strokes.Add(MoveTemp(Drop));
		}
		else
		{
			Strokes.Add({ FVector2f(0.05f, -0.95f), FVector2f(0.2f, -0.45f), FVector2f(0.6f, 0.f), FVector2f(0.62f, 0.5f),
				FVector2f(0.3f, 0.9f), FVector2f(-0.3f, 0.9f), FVector2f(-0.62f, 0.5f), FVector2f(-0.55f, 0.f),
				FVector2f(-0.25f, -0.2f), FVector2f(-0.2f, -0.6f), FVector2f(0.05f, -0.95f) });
			Strokes.Add({ FVector2f(-0.2f, 0.85f), FVector2f(-0.2f, 0.5f), FVector2f(0.05f, 0.15f), FVector2f(0.22f, 0.5f), FVector2f(0.2f, 0.85f) });
		}
		return Strokes;
	}

	FSlateFontInfo SignFont(int32 FontSize)
	{
		const UDAUITheme* Theme = DAUIBuild::GetTheme();
		if (Theme && Theme->HasFont(Theme->BodyFont))
		{
			FSlateFontInfo Font = Theme->BodyFont;
			Font.Size = FontSize;
			return Font;
		}
		return FCoreStyle::GetDefaultFontStyle("Regular", FontSize);
	}
}

void UDAUIWeatherWidget::NativeConstruct()
{
	Super::NativeConstruct();
	FillBrush = FSlateColorBrush(FLinearColor::White);
	DiscBrush = FSlateBrush();
	DiscBrush.DrawAs = ESlateBrushDrawType::RoundedBox;
	DiscBrush.TintColor = FSlateColor(FLinearColor::White);
	DiscBrush.OutlineSettings.RoundingType = ESlateBrushRoundingType::HalfHeightRadius;
	DiscBrush.OutlineSettings.Color = FSlateColor(FLinearColor::Transparent);
	DiscBrush.OutlineSettings.Width = 0.f;
}

const UDAWeatherStatusComponent* UDAUIWeatherWidget::FindStatus()
{
	const APlayerState* PlayerState = GetOwningPlayerState();
	const UDAWeatherStatusComponent* Status = CachedStatus.Get();
	if (Status && Status->GetOwner() == PlayerState)
	{
		return Status;
	}
	CachedStatus = nullptr;
	// The server adds it the first time there is something to show, so there may be none for hours.
	if (SecondsToSearch > 0.f)
	{
		return nullptr;
	}
	SecondsToSearch = 0.5f;
	Status = PlayerState ? PlayerState->FindComponentByClass<UDAWeatherStatusComponent>() : nullptr;
	CachedStatus = Status;
	return Status;
}

void UDAUIWeatherWidget::UpdateOrigin(const FGeometry& MyGeometry)
{
	const FDAUIWeatherSettings& Settings = GetDefault<UDAUISettings>()->Weather;
	const FVector2D ScreenSize = FVector2D(MyGeometry.GetLocalSize());
	if (!Settings.bBesideStaminaBar)
	{
		SignOrigin = ScreenSize * Settings.ScreenAnchor;
		bHasOrigin = true;
		return;
	}
	const UWidget* Bar = StaminaBar.Get();
	if (!Bar)
	{
		bHasOrigin = false;
		return;
	}
	const FGeometry& BarGeometry = Bar->GetTickSpaceGeometry();
	const FVector2D BarSize = FVector2D(BarGeometry.GetLocalSize());
	// Zero until the bar has been laid out once.
	bHasOrigin = BarSize.X > 0.0;
	if (bHasOrigin)
	{
		SignOrigin = FVector2D(MyGeometry.AbsoluteToLocal(BarGeometry.LocalToAbsolute(FVector2D(BarSize.X, BarSize.Y * 0.5))));
	}
}

void UDAUIWeatherWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!GetDefault<UDAUISettings>()->Weather.bShowWeatherSigns)
	{
		return;
	}
	SecondsToSearch -= InDeltaTime;
	BreathClock += InDeltaTime;
	UpdateOrigin(MyGeometry);

	const UDAWeatherStatusComponent* Status = FindStatus();
	float Chill = Status ? Status->GetChill() : 0.f;
	float Wetness = Status ? Status->GetWetness() : 0.f;
	bShownNearFire = Status && Status->IsNearFire();
	bShownHotFood = Status && Status->HasHotFood();
	UpdateTips(Chill, Wetness);

#if !UE_BUILD_SHIPPING
	const float PreviewChill = DAUIWeatherWidgetPrivate::CVarPreviewChill.GetValueOnGameThread();
	const float PreviewWetness = DAUIWeatherWidgetPrivate::CVarPreviewWetness.GetValueOnGameThread();
	Chill = PreviewChill >= 0.f ? FMath::Min(PreviewChill, 1.f) : Chill;
	Wetness = PreviewWetness >= 0.f ? FMath::Min(PreviewWetness, 1.f) : Wetness;
#endif
	ShownChill = FMath::FInterpTo(ShownChill, Chill, InDeltaTime, 3.f);
	ShownWetness = FMath::FInterpTo(ShownWetness, Wetness, InDeltaTime, 3.f);
}

void UDAUIWeatherWidget::UpdateTips(float Chill, float Wetness)
{
	const FDAUIWeatherSettings& Settings = GetDefault<UDAUISettings>()->Weather;
	if (Settings.TipFrequency == EDAWeatherTipFrequency::Never)
	{
		return;
	}
	const bool bFirstTimeOnly = Settings.TipFrequency == EDAWeatherTipFrequency::FirstTimeOnly;
	UDAUIUserPrefs& Prefs = UDAUIUserPrefs::Get();
	const auto Offer = [this, bFirstTimeOnly, &Prefs](bool bNow, bool& bDone, bool& bSeen, const FText& Tip)
	{
		if (!bNow || bDone || (bFirstTimeOnly && bSeen) || !SendTip(Tip))
		{
			return;
		}
		bDone = true;
		if (!bSeen)
		{
			bSeen = true;
			Prefs.SaveConfig();
		}
	};
	Offer(DAUIWeatherLogic::ColdLevel(Settings, Chill) != DAUIWeatherLogic::EColdLevel::None, bColdTipDone, Prefs.bSeenColdTip, Settings.ColdTip);
	Offer(Wetness > 0.f && Wetness >= Settings.WetAt, bWetTipDone, Prefs.bSeenWetTip, Settings.WetTip);
}

bool UDAUIWeatherWidget::SendTip(const FText& Tip) const
{
	const ADAPlayerState* PlayerState = GetOwningPlayerState<ADAPlayerState>();
	UDAChatComponent* Chat = PlayerState ? PlayerState->GetChatComponent() : nullptr;
	if (!Chat || Tip.IsEmpty())
	{
		return false;
	}
	Chat->AddLocalNotice(Tip.ToString());
	return true;
}

int32 UDAUIWeatherWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	using namespace DAUIWeatherWidgetPrivate;
	int32 Layer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);

	const UDAUISettings* UISettings = GetDefault<UDAUISettings>();
	const FDAUIWeatherSettings& Settings = UISettings->Weather;
	const FVector2D ScreenSize = FVector2D(AllottedGeometry.GetLocalSize());
	if (!Settings.bShowWeatherSigns || ScreenSize.X < 8.0 || ScreenSize.Y < 8.0)
	{
		return Layer;
	}
	const FLinearColor StyleTint = InWidgetStyle.GetColorAndOpacityTint();
	const auto WithAlpha = [](const FLinearColor& Color, float Alpha) { return FLinearColor(Color.R, Color.G, Color.B, Color.A * Alpha); };
	const auto PaintBox = [&](const FVector2D& TopLeft, const FVector2D& BoxSize, const FSlateBrush* Brush, const FLinearColor& Tint, int32 OnLayer)
	{
		FSlateDrawElement::MakeBox(OutDrawElements, OnLayer,
			AllottedGeometry.ToPaintGeometry(FVector2f(BoxSize), FSlateLayoutTransform(FVector2f(TopLeft))),
			Brush, ESlateDrawEffect::None, Tint * StyleTint);
	};
	const auto PaintLine = [&](const TArray<FVector2f>& Points, const FLinearColor& Color, float Thickness, int32 OnLayer)
	{
		FSlateDrawElement::MakeLines(OutDrawElements, OnLayer, AllottedGeometry.ToPaintGeometry(), Points, ESlateDrawEffect::None,
			Color * StyleTint, true, Thickness);
	};

	// ---- Frost ----
	const float FrostAlpha = UDAUIUserPrefs::Get().bShowWeatherFrost ? DAUIWeatherLogic::FrostOpacity(Settings, ShownChill, BreathClock) : 0.f;
	if (FrostAlpha > 0.004f)
	{
		++Layer;
		if (UDAUITheme::IsSet(Settings.FrostPicture))
		{
			PaintBox(FVector2D::ZeroVector, ScreenSize, &Settings.FrostPicture, WithAlpha(Settings.FrostColor, FrostAlpha), Layer);
		}
		else
		{
			// Each breath pushes it in a little further.
			const float Swell = 0.85f + 0.15f * DAUIWeatherLogic::Breath(BreathClock, Settings.BreathSeconds);
			const double Reach = FMath::Min(ScreenSize.X, ScreenSize.Y) * Settings.FrostReach
				* (0.4 + 0.6 * DAUIWeatherLogic::FrostAmount(Settings, ShownChill)) * Swell;

			// Strips laid over each other, narrow ones on top, so the frost thickens towards the edge.
			constexpr int32 NumStrips = 28;
			const FLinearColor StripColor = WithAlpha(Settings.FrostColor, FrostAlpha / NumStrips);
			for (int32 Strip = 1; Strip <= NumStrips; ++Strip)
			{
				const double Depth = Reach * FMath::Square(static_cast<double>(Strip) / NumStrips);
				PaintBox(FVector2D::ZeroVector, FVector2D(ScreenSize.X, Depth), &FillBrush, StripColor, Layer);
				PaintBox(FVector2D(0.0, ScreenSize.Y - Depth), FVector2D(ScreenSize.X, Depth), &FillBrush, StripColor, Layer);
				PaintBox(FVector2D::ZeroVector, FVector2D(Depth, ScreenSize.Y), &FillBrush, StripColor, Layer);
				PaintBox(FVector2D(ScreenSize.X - Depth, 0.0), FVector2D(Depth, ScreenSize.Y), &FillBrush, StripColor, Layer);
			}

			// Needles in fans of seven, like frost flowers: the same ones every frame, spread around the edge.
			++Layer;
			FRandomStream Random(7301);
			const int32 NumNeedles = FMath::Clamp(Settings.FrostNeedles, 0, 600);
			const double Around = 2.0 * (ScreenSize.X + ScreenSize.Y);
			constexpr int32 FanSize = 7;
			const int32 NumFans = FMath::DivideAndRoundUp(NumNeedles, FanSize);
			double FanAt = 0.0;
			double FanLength = 0.0;
			for (int32 Needle = 0; Needle < NumNeedles; ++Needle)
			{
				const int32 InFan = Needle % FanSize;
				if (InFan == 0)
				{
					FanAt = Around * (Needle / FanSize + Random.FRand()) / NumFans;
					FanLength = Reach * (0.25 + 0.6 * Random.FRand());
				}
				double Distance = FanAt;
				const double Length = FanLength * (0.45 + 0.55 * Random.FRand());
				const double Lean = Length * (static_cast<double>(InFan) / (FanSize - 1) - 0.5 + 0.12 * (Random.FRand() - 0.5)) * 2.4;
				const float Strength = 0.4f + 0.6f * Random.FRand();
				FVector2D Root;
				FVector2D Tip;
				if (Distance < ScreenSize.X)
				{
					Root = FVector2D(Distance, 0.0);
					Tip = Root + FVector2D(Lean, Length);
				}
				else if ((Distance -= ScreenSize.X) < ScreenSize.Y)
				{
					Root = FVector2D(ScreenSize.X, Distance);
					Tip = Root + FVector2D(-Length, Lean);
				}
				else if ((Distance -= ScreenSize.Y) < ScreenSize.X)
				{
					Root = FVector2D(Distance, ScreenSize.Y);
					Tip = Root + FVector2D(Lean, -Length);
				}
				else
				{
					Root = FVector2D(0.0, Distance - ScreenSize.X);
					Tip = Root + FVector2D(Length, Lean);
				}
				PaintLine({ FVector2f(Root), FVector2f(Tip) }, WithAlpha(Settings.FrostColor, FrostAlpha * Strength), 1.f, Layer);
			}
		}
	}

	if (!bHasOrigin)
	{
		return Layer;
	}

	// ---- Signs ----
	const DAUIWeatherLogic::EColdLevel Level = DAUIWeatherLogic::ColdLevel(Settings, ShownChill);
	const FLinearColor LevelColor = DAUIWeatherLogic::ColdLevelColor(Settings, Level);
	const DAUIWeatherLogic::FSigns Signs = DAUIWeatherLogic::ResolveSigns(Settings, ShownChill, ShownWetness, bShownNearFire, bShownHotFood);
	const int32 DiscLayer = ++Layer;
	const int32 IconLayer = ++Layer;
	FVector2D NextIcon = SignOrigin + Settings.IconOffset;
	const auto PaintSign = [&](ESign Sign, const FDAUIWeatherSign& Look, const FLinearColor& Color)
	{
		const FVector2D IconSize(Settings.IconSize, Settings.IconSize);
		const FVector2D TopLeft = NextIcon + Look.Nudge - FVector2D(0.0, IconSize.Y * 0.5);
		NextIcon += Settings.IconStep;
		PaintBox(TopLeft, IconSize, &DiscBrush, Settings.IconBackground, DiscLayer);
		if (UDAUITheme::IsSet(Look.Icon))
		{
			PaintBox(TopLeft + IconSize * 0.12, IconSize * 0.76, &Look.Icon, Color, IconLayer);
			return;
		}
		const FVector2f Centre(TopLeft + IconSize * 0.5);
		const float Scale = Settings.IconSize * 0.36f;
		for (TArray<FVector2f>& Stroke : MakeShape(Sign))
		{
			for (FVector2f& Point : Stroke)
			{
				Point = Centre + Point * Scale;
			}
			PaintLine(Stroke, Color, FMath::Max(1.f, Settings.IconSize * 0.06f), IconLayer);
		}
	};
	if (Signs.bCold)
	{
		PaintSign(ESign::Cold, Settings.ColdSign, LevelColor);
	}
	if (Signs.bWet)
	{
		PaintSign(ESign::Wet, Settings.WetSign, Settings.WetSign.Color);
	}
	if (Signs.bHot)
	{
		PaintSign(ESign::Hot, Settings.HotSign, Settings.HotSign.Color);
	}

	// ---- Exposure meter ----
	if (Settings.bShowMeter && Level != DAUIWeatherLogic::EColdLevel::None)
	{
		const FVector2D MeterAt = SignOrigin + Settings.MeterOffset;
		const FVector2D MeterSize(FMath::Max(1.0, Settings.MeterSize.X), FMath::Max(1.0, Settings.MeterSize.Y));
		PaintBox(MeterAt - FVector2D(1.0, 1.0), MeterSize + FVector2D(2.0, 2.0), &FillBrush, Settings.IconBackground, DiscLayer);
		PaintBox(MeterAt, FVector2D(MeterSize.X * FMath::Clamp(ShownChill, 0.f, 1.f), MeterSize.Y), &FillBrush, LevelColor, IconLayer);
		++Layer;
		if (Settings.bShowMeterMarks)
		{
			for (const float Mark : { Settings.ColdAt, Settings.FreezingAt })
			{
				PaintBox(MeterAt + FVector2D(MeterSize.X * FMath::Clamp(Mark, 0.f, 1.f), 0.0), FVector2D(1.0, MeterSize.Y), &FillBrush,
					FLinearColor(1.f, 1.f, 1.f, 0.6f), Layer);
			}
		}
		if (Settings.bShowMeterLabel)
		{
			const FString Label = DAUIWeatherLogic::ColdLevelText(Level).ToString();
			const FSlateFontInfo Font = SignFont(FMath::Max(6, FMath::RoundToInt(Settings.MeterFontSize * UISettings->UiTextScale)));
			const FVector2D LabelSize = FVector2D(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Label, Font));
			const FVector2D LabelAt = MeterAt + FVector2D(0.0, MeterSize.Y + 2.0);
			const auto PaintLabel = [&](const FVector2D& TopLeft, const FLinearColor& Color, int32 OnLayer)
			{
				FSlateDrawElement::MakeText(OutDrawElements, OnLayer,
					AllottedGeometry.ToPaintGeometry(FVector2f(LabelSize), FSlateLayoutTransform(FVector2f(TopLeft))),
					Label, Font, ESlateDrawEffect::None, Color * StyleTint);
			};
			// A soft shadow so it reads over snow.
			PaintLabel(LabelAt + FVector2D(1.0, 1.0), FLinearColor(0.f, 0.f, 0.f, 0.75f), Layer);
			PaintLabel(LabelAt, LevelColor, ++Layer);
		}
	}
	return Layer;
}

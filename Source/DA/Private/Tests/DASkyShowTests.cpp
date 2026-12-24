// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Stars, shooting stars, lightning, settled snow and season colours. Run: Automation RunTests DA.Sky

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DASkyShow.h"
#include "World/DAWeather.h"
#include "World/DAWorldTime.h"

namespace DASkyShowTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	static int32 CountMeteors(const FDASkyShowRules& Rules, double Seconds, float Strength)
	{
		int32 Count = 0;
		for (int32 Slot = 0; Slot < FDASkyShow::MeteorSlots; ++Slot)
		{
			bool bBurning = false;
			for (double Clock = 0.0; Clock < Seconds; Clock += 0.05)
			{
				const bool bNow = FDASkyShow::MeteorAt(Rules, Clock, Slot, Strength).Brightness > 0.f;
				Count += bNow && !bBurning ? 1 : 0;
				bBurning = bNow;
			}
		}
		return Count;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASkyShowStarsTest, "DA.Sky.Stars", DASkyShowTests::Flags)
bool FDASkyShowStarsTest::RunTest(const FString& Parameters)
{
	const FDAWorldTimeRules Time;
	const FDASkyState Sky;
	const FVector Pole(FMath::Cos(FMath::DegreesToRadians(Time.LatitudeDegrees)), 0.0, FMath::Sin(FMath::DegreesToRadians(Time.LatitudeDegrees)));
	for (const double Hour : {0.0, 0.2, 0.55, 0.9})
	{
		TestTrue(TEXT("The pole star stands still"), FDASkyShow::StarRotation(Time, Sky, Hour).RotateVector(Pole).Equals(Pole, 0.0001));
	}
	const FVector South = FVector(-1.0, 0.0, 0.3).GetSafeNormal();
	const FQuat Hour = FDASkyShow::StarRotation(Time, Sky, 1.0 / 24.0) * FDASkyShow::StarRotation(Time, Sky, 0.0).Inverse();
	TestTrue(TEXT("Stars in the south move west"), Hour.RotateVector(South).Y < -0.1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASkyShowMeteorsTest, "DA.Sky.Meteors", DASkyShowTests::Flags)
bool FDASkyShowMeteorsTest::RunTest(const FString& Parameters)
{
	using namespace DASkyShowTests;
	const FDASkyShowRules Rules;
	const int32 Common = CountMeteors(Rules, 7200.0, 1.f);
	const int32 Shower = CountMeteors(Rules, 7200.0, 20.f);
	TestTrue(FString::Printf(TEXT("About one every two minutes (%d in two hours)"), Common), Common > 30 && Common < 95);
	TestTrue(FString::Printf(TEXT("A shower has far more (%d)"), Shower), Shower > Common * 10);

	for (double Clock = 0.0; Clock < 600.0; Clock += 0.1)
	{
		const FDAMeteor A = FDASkyShow::MeteorAt(Rules, Clock, 0, 20.f);
		const FDAMeteor B = FDASkyShow::MeteorAt(Rules, Clock, 0, 20.f);
		if (A.Brightness != B.Brightness || A.From != B.From || (A.Brightness > 0.f && (A.From.Z <= 0.0 || A.To.Z <= 0.0 || A.Brightness > 1.f)))
		{
			AddError(FString::Printf(TEXT("The shooting star at %.1f s is not the same for everyone, or not in the sky"), Clock));
			break;
		}
	}
	TestEqual(TEXT("A bad clock shows none"), FDASkyShow::MeteorAt(Rules, -5.0, 0, 1000.f).Brightness, 0.f);

	FDASkyState Sky;
	Sky.DayOfYear = Rules.Showers[0].DayOfYear;
	Sky.Hour = 23.f;
	TestTrue(TEXT("The shower's own night is strong"), FDASkyShow::ShowerStrength(Rules, Sky, 96) > 20.f);
	Sky.DayOfYear += 1;
	Sky.Hour = 1.f;
	TestTrue(TEXT("It lasts past midnight"), FDASkyShow::ShowerStrength(Rules, Sky, 96) > 20.f);
	Sky.DayOfYear += 6;
	TestEqual(TEXT("A week later it is over"), FDASkyShow::ShowerStrength(Rules, Sky, 96), 1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASkyShowLightningTest, "DA.Sky.Lightning", DASkyShowTests::Flags)
bool FDASkyShowLightningTest::RunTest(const FString& Parameters)
{
	const FDASkyShowRules Rules;
	int32 Flashes = 0;
	bool bLit = false;
	for (double Clock = 0.0; Clock < 1800.0; Clock += 0.02)
	{
		const float Light = FDASkyShow::LightningAt(Rules, Clock, 1.f);
		if (Light < 0.f || Light > 1.f || FDASkyShow::LightningAt(Rules, Clock, 0.f) != 0.f)
		{
			AddError(TEXT("Lightning must stay within 0..1, and a calm sky must have none"));
			break;
		}
		const bool bNow = Light > 0.02f;
		Flashes += bNow && !bLit ? 1 : 0;
		bLit = bNow;
	}
	TestTrue(FString::Printf(TEXT("About seven a minute (%d in half an hour)"), Flashes), Flashes > 130 && Flashes < 420);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASkyShowGroundTest, "DA.Sky.Ground", DASkyShowTests::Flags)
bool FDASkyShowGroundTest::RunTest(const FString& Parameters)
{
	const FDASkyShowRules Rules;
	FDAWeatherLook Snowing;
	Snowing.Snow = 1.f;
	Snowing.Sunlight = 0.3f;
	FDAWeatherLook Raining;
	Raining.Rain = 1.f;
	Raining.Sunlight = 0.3f;
	const FDAWeatherLook Clear = FDAWeatherLook::Default(EDAWeatherState::Clear);

	const FDAGroundCover White = FDASkyShow::Weather(Rules, FDAGroundCover(), Snowing, EDASeason::Winter, 1.f, Rules.SnowSettleHours);
	TestEqual(TEXT("Heavy snow covers the ground in its settling time"), White.Snow, 1.f, 0.01f);
	const FDAGroundCover Winter = FDASkyShow::Weather(Rules, White, Clear, EDASeason::Winter, 1.f, 10.f);
	const FDAGroundCover Spring = FDASkyShow::Weather(Rules, White, Clear, EDASeason::Spring, 1.f, 10.f);
	TestTrue(TEXT("Snow lies through a winter day"), Winter.Snow > 0.85f);
	TestTrue(TEXT("Snow melts faster in spring"), Spring.Snow < Winter.Snow - 0.3f);
	TestTrue(TEXT("Rain washes snow away"), FDASkyShow::Weather(Rules, White, Raining, EDASeason::Winter, 0.f, 5.f).Snow < 0.5f);

	const FDAGroundCover Wet = FDASkyShow::Weather(Rules, FDAGroundCover(), Raining, EDASeason::Summer, 1.f, 1.f);
	TestEqual(TEXT("Rain soaks the ground"), Wet.Wet, 1.f, 0.01f);
	TestEqual(TEXT("Sun dries it"), FDASkyShow::Weather(Rules, Wet, Clear, EDASeason::Summer, 1.f, 12.f).Wet, 0.f, 0.01f);
	TestEqual(TEXT("No time, no change"), FDASkyShow::Weather(Rules, White, Clear, EDASeason::Summer, 1.f, 0.f).Snow, White.Snow);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASkyShowSeasonsTest, "DA.Sky.Seasons", DASkyShowTests::Flags)
bool FDASkyShowSeasonsTest::RunTest(const FString& Parameters)
{
	FVector4f Last = FDASkyShow::SeasonShares(95, 0.95, 96);
	for (int32 Step = 0; Step < 96 * 20; ++Step)
	{
		const FVector4f Now = FDASkyShow::SeasonShares(Step / 20, (Step % 20) / 20.0, 96);
		const float Sum = Now.X + Now.Y + Now.Z + Now.W;
		const float Jump = FMath::Max(FMath::Max(FMath::Abs(Now.X - Last.X), FMath::Abs(Now.Y - Last.Y)), FMath::Max(FMath::Abs(Now.Z - Last.Z), FMath::Abs(Now.W - Last.W)));
		if (!FMath::IsNearlyEqual(Sum, 1.f, 0.001f) || Jump > 0.02f)
		{
			AddError(FString::Printf(TEXT("Day %.2f: shares add up to %.3f and jump by %.3f"), Step / 20.0, Sum, Jump));
			break;
		}
		Last = Now;
	}
	TestTrue(TEXT("Midwinter is winter"), FDASkyShow::SeasonShares(84, 0.0, 96).W > 0.99f);
	TestTrue(TEXT("Midsummer is summer"), FDASkyShow::SeasonShares(36, 0.0, 96).Y > 0.99f);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS

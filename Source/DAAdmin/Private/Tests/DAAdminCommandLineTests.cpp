// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Tests for reading admin command lines, numbers and toggles, plus the rate limiter, audit log and grid snapping.
// Plain C++, no world needed. Run with the filter "DA.Admin".

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DAAdminBuildPresets.h"
#include "DAAdminCore.h"

namespace DAAdminCommandLineTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAdminTokenizeTest, "DA.Admin.CommandLine.Tokenize", DAAdminCommandLineTests::TestFlags)
bool FDAAdminTokenizeTest::RunTest(const FString& Parameters)
{
	TArray<FString> Tokens;
	FString Error;
	TestTrue(TEXT("simple line"), FDAAdminCommandLine::Tokenize(TEXT("  GIVE   Iron_Ore 5\tSteve "), Tokens, Error));
	if (TestEqual(TEXT("four words"), Tokens.Num(), 4))
	{
		TestEqual(TEXT("command lower-cased"), Tokens[0], FString(TEXT("give")));
		TestEqual(TEXT("arguments kept as typed"), Tokens[1], FString(TEXT("Iron_Ore")));
		TestEqual(TEXT("number"), Tokens[2], FString(TEXT("5")));
		TestEqual(TEXT("tab separates"), Tokens[3], FString(TEXT("Steve")));
	}
	TestTrue(TEXT("quoted"), FDAAdminCommandLine::Tokenize(TEXT("tp \"Old Tom\""), Tokens, Error));
	if (TestEqual(TEXT("quotes keep spaces"), Tokens.Num(), 2))
	{
		TestEqual(TEXT("quoted word"), Tokens[1], FString(TEXT("Old Tom")));
	}
	TestTrue(TEXT("empty quotes make an empty word"), FDAAdminCommandLine::Tokenize(TEXT("grant \"\" observer"), Tokens, Error) && Tokens.Num() == 3 && Tokens[1].IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAdminTokenizeRefusesTest, "DA.Admin.CommandLine.TokenizeRefuses", DAAdminCommandLineTests::TestFlags)
bool FDAAdminTokenizeRefusesTest::RunTest(const FString& Parameters)
{
	TArray<FString> Tokens;
	FString Error;
	TestFalse(TEXT("empty"), FDAAdminCommandLine::Tokenize(TEXT(""), Tokens, Error));
	TestFalse(TEXT("only spaces"), FDAAdminCommandLine::Tokenize(TEXT("   "), Tokens, Error));
	TestFalse(TEXT("unclosed quote"), FDAAdminCommandLine::Tokenize(TEXT("tp \"Old Tom"), Tokens, Error));
	TestEqual(TEXT("refusal leaves no words"), Tokens.Num(), 0);

	FString Control = TEXT("give a");
	Control.AppendChar(static_cast<TCHAR>(1));
	TestFalse(TEXT("control character"), FDAAdminCommandLine::Tokenize(Control, Tokens, Error));

	FString Long;
	for (int32 Index = 0; Index <= DAAdminLimits::MaxCommandLineLength; ++Index)
	{
		Long.AppendChar(TEXT('a'));
	}
	TestFalse(TEXT("too long"), FDAAdminCommandLine::Tokenize(Long, Tokens, Error));

	FString Many = TEXT("x");
	for (int32 Index = 0; Index < DAAdminLimits::MaxTokens; ++Index)
	{
		Many += FString(TEXT(" y"));
	}
	TestFalse(TEXT("too many words"), FDAAdminCommandLine::Tokenize(Many, Tokens, Error));
	TestFalse(TEXT("error says why"), Error.IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAdminParseIntTest, "DA.Admin.CommandLine.ParseInt64", DAAdminCommandLineTests::TestFlags)
bool FDAAdminParseIntTest::RunTest(const FString& Parameters)
{
	int64 Value = 7;
	TestTrue(TEXT("plain"), FDAAdminCommandLine::ParseInt64(TEXT("250"), Value) && Value == 250);
	TestTrue(TEXT("negative"), FDAAdminCommandLine::ParseInt64(TEXT("-42"), Value) && Value == -42);
	TestTrue(TEXT("plus sign"), FDAAdminCommandLine::ParseInt64(TEXT("+9"), Value) && Value == 9);
	TestTrue(TEXT("largest"), FDAAdminCommandLine::ParseInt64(TEXT("9223372036854775807"), Value) && Value == 9223372036854775807LL);
	TestTrue(TEXT("smallest"), FDAAdminCommandLine::ParseInt64(TEXT("-9223372036854775808"), Value) && Value == (-9223372036854775807LL - 1));
	Value = 7;
	TestFalse(TEXT("overflow"), FDAAdminCommandLine::ParseInt64(TEXT("9223372036854775808"), Value));
	TestFalse(TEXT("underflow"), FDAAdminCommandLine::ParseInt64(TEXT("-9223372036854775809"), Value));
	TestFalse(TEXT("letters"), FDAAdminCommandLine::ParseInt64(TEXT("12a"), Value));
	TestFalse(TEXT("decimal"), FDAAdminCommandLine::ParseInt64(TEXT("1.5"), Value));
	TestFalse(TEXT("sign only"), FDAAdminCommandLine::ParseInt64(TEXT("-"), Value));
	TestFalse(TEXT("empty"), FDAAdminCommandLine::ParseInt64(TEXT(""), Value));
	TestFalse(TEXT("hex"), FDAAdminCommandLine::ParseInt64(TEXT("0x10"), Value));
	TestEqual(TEXT("failures leave the value alone"), Value, static_cast<int64>(7));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAdminParseDoubleTest, "DA.Admin.CommandLine.ParseDouble", DAAdminCommandLineTests::TestFlags)
bool FDAAdminParseDoubleTest::RunTest(const FString& Parameters)
{
	double Value = 0.0;
	TestTrue(TEXT("whole"), FDAAdminCommandLine::ParseDouble(TEXT("12"), Value));
	TestEqual(TEXT("whole value"), Value, 12.0);
	TestTrue(TEXT("fraction"), FDAAdminCommandLine::ParseDouble(TEXT("-3.25"), Value));
	TestEqual(TEXT("fraction value"), Value, -3.25);
	TestTrue(TEXT("leading point"), FDAAdminCommandLine::ParseDouble(TEXT(".5"), Value));
	TestEqual(TEXT("leading point value"), Value, 0.5);
	TestFalse(TEXT("two points"), FDAAdminCommandLine::ParseDouble(TEXT("1.2.3"), Value));
	TestFalse(TEXT("exponent"), FDAAdminCommandLine::ParseDouble(TEXT("1e9"), Value));
	TestFalse(TEXT("nan"), FDAAdminCommandLine::ParseDouble(TEXT("nan"), Value));
	TestFalse(TEXT("point only"), FDAAdminCommandLine::ParseDouble(TEXT("."), Value));
	TestFalse(TEXT("too big"), FDAAdminCommandLine::ParseDouble(TEXT("99999999999999999"), Value));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAdminParseToggleTest, "DA.Admin.CommandLine.ParseToggle", DAAdminCommandLineTests::TestFlags)
bool FDAAdminParseToggleTest::RunTest(const FString& Parameters)
{
	bool bValue = false;
	TestTrue(TEXT("empty flips"), FDAAdminCommandLine::ParseToggle(TEXT(""), false, bValue) && bValue);
	TestTrue(TEXT("toggle flips"), FDAAdminCommandLine::ParseToggle(TEXT("Toggle"), true, bValue) && !bValue);
	TestTrue(TEXT("on"), FDAAdminCommandLine::ParseToggle(TEXT("ON"), false, bValue) && bValue);
	TestTrue(TEXT("off"), FDAAdminCommandLine::ParseToggle(TEXT("off"), true, bValue) && !bValue);
	TestTrue(TEXT("1"), FDAAdminCommandLine::ParseToggle(TEXT("1"), false, bValue) && bValue);
	TestFalse(TEXT("nonsense"), FDAAdminCommandLine::ParseToggle(TEXT("maybe"), false, bValue));
	EDAAdminRole Role = EDAAdminRole::None;
	TestTrue(TEXT("role by name"), FDAAdminPermissions::ParseRole(TEXT("GameMaster"), Role) && Role == EDAAdminRole::GameMaster);
	TestTrue(TEXT("role short name"), FDAAdminPermissions::ParseRole(TEXT("dev"), Role) && Role == EDAAdminRole::Developer);
	TestFalse(TEXT("unknown role"), FDAAdminPermissions::ParseRole(TEXT("king"), Role));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAdminRateLimitTest, "DA.Admin.CommandLine.RateLimit", DAAdminCommandLineTests::TestFlags)
bool FDAAdminRateLimitTest::RunTest(const FString& Parameters)
{
	FDAAdminRateLimiter Limiter;
	int32 Allowed = 0;
	for (int32 Index = 0; Index < 10; ++Index)
	{
		Allowed += Limiter.TryConsume(100.0, 2.0, 5.0) ? 1 : 0;
	}
	TestEqual(TEXT("a burst allows five at once"), Allowed, 5);
	TestFalse(TEXT("then refuses"), Limiter.TryConsume(100.2, 2.0, 5.0));
	TestTrue(TEXT("refills over time"), Limiter.TryConsume(100.6, 2.0, 5.0));
	TestFalse(TEXT("a clock going backwards adds nothing"), Limiter.TryConsume(50.0, 2.0, 5.0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAdminAuditLogTest, "DA.Admin.CommandLine.AuditLog", DAAdminCommandLineTests::TestFlags)
bool FDAAdminAuditLogTest::RunTest(const FString& Parameters)
{
	FDAAdminAuditLog Log(3);
	Log.Add(TEXT("a"));
	Log.Add(TEXT("b"));
	TArray<FString> Latest = Log.GetLatest(10);
	TestTrue(TEXT("before full"), Latest.Num() == 2 && Latest[0] == FString(TEXT("a")) && Latest[1] == FString(TEXT("b")));
	Log.Add(TEXT("c"));
	Log.Add(TEXT("d"));
	Log.Add(TEXT("e"));
	TestEqual(TEXT("capacity holds"), Log.Num(), 3);
	Latest = Log.GetLatest(2);
	TestTrue(TEXT("newest two, oldest first"), Latest.Num() == 2 && Latest[0] == FString(TEXT("d")) && Latest[1] == FString(TEXT("e")));
	Latest = Log.GetLatest(3);
	TestTrue(TEXT("all three after wrapping"), Latest.Num() == 3 && Latest[0] == FString(TEXT("c")) && Latest[2] == FString(TEXT("e")));
	TestEqual(TEXT("zero asks for nothing"), Log.GetLatest(0).Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAdminReplyClampTest, "DA.Admin.CommandLine.ReplyLimits", DAAdminCommandLineTests::TestFlags)
bool FDAAdminReplyClampTest::RunTest(const FString& Parameters)
{
	FDAAdminReply Reply;
	FString Long;
	for (int32 Index = 0; Index < DAAdminLimits::MaxReplyLineLength * 2; ++Index)
	{
		Long.AppendChar(TEXT('z'));
	}
	for (int32 Index = 0; Index < DAAdminLimits::MaxReplyLines + 50; ++Index)
	{
		Reply.Add(Long);
	}
	TestEqual(TEXT("lines capped with one note"), Reply.Lines.Num(), DAAdminLimits::MaxReplyLines + 1);
	TestEqual(TEXT("line length capped"), Reply.Lines[0].Len(), DAAdminLimits::MaxReplyLineLength);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAdminBuildMathTest, "DA.Admin.CommandLine.BuildMath", DAAdminCommandLineTests::TestFlags)
bool FDAAdminBuildMathTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("snaps up"), FDAAdminBuildMath::Snap(149.0, 100.0), 100.0);
	TestEqual(TEXT("half rounds away"), FDAAdminBuildMath::Snap(150.0, 100.0), 200.0);
	TestEqual(TEXT("negative"), FDAAdminBuildMath::Snap(-149.0, 100.0), -100.0);
	TestEqual(TEXT("negative half"), FDAAdminBuildMath::Snap(-150.0, 100.0), -200.0);
	TestEqual(TEXT("grid off"), FDAAdminBuildMath::Snap(123.4, 0.0), 123.4);
	TestEqual(TEXT("yaw snaps"), FDAAdminBuildMath::SnapYaw(44.0, 90.0), 0.0);
	TestEqual(TEXT("yaw wraps"), FDAAdminBuildMath::SnapYaw(350.0, 90.0), 0.0);
	TestEqual(TEXT("negative yaw wraps"), FDAAdminBuildMath::SnapYaw(-100.0, 90.0), 270.0);
	TestEqual(TEXT("scale floor"), FDAAdminBuildMath::ClampScale(0.0), 0.1);
	TestEqual(TEXT("scale cap"), FDAAdminBuildMath::ClampScale(1000.0), 50.0);
	TestEqual(TEXT("scale kept"), FDAAdminBuildMath::ClampScale(2.5), 2.5);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAdminPresetsTest, "DA.Admin.CommandLine.BuildPresets", DAAdminCommandLineTests::TestFlags)
bool FDAAdminPresetsTest::RunTest(const FString& Parameters)
{
	for (const FString& Name : DAAdminBuildPresets::GetPresetNames())
	{
		TArray<FDAAdminPresetPart> Parts;
		if (!TestTrue(FString::Printf(TEXT("%s builds"), *Name), DAAdminBuildPresets::Build(Name, Parts)))
		{
			continue;
		}
		TestTrue(FString::Printf(TEXT("%s has parts"), *Name), Parts.Num() > 0);
		for (const FDAAdminPresetPart& Part : Parts)
		{
			// Every block sits on or above the prefab's floor and has a real size.
			TestTrue(FString::Printf(TEXT("%s part above ground"), *Name), Part.Z - Part.SizeZ * 0.5 >= -1.0);
			TestTrue(FString::Printf(TEXT("%s part has size"), *Name), Part.SizeX > 0.0 && Part.SizeY > 0.0 && Part.SizeZ > 0.0);
		}
	}
	TArray<FDAAdminPresetPart> Parts;
	TestTrue(TEXT("names ignore case"), DAAdminBuildPresets::Build(TEXT("STAIRS"), Parts) && Parts.Num() == 8);
	TestEqual(TEXT("each stair step is 25 cm"), Parts[1].SizeZ - Parts[0].SizeZ, 25.0);
	Parts.Reset();
	TestTrue(TEXT("doorway is three blocks"), DAAdminBuildPresets::Build(TEXT("doorway"), Parts) && Parts.Num() == 3);
	Parts.Reset();
	TestFalse(TEXT("unknown preset"), DAAdminBuildPresets::Build(TEXT("castle"), Parts));
	TestEqual(TEXT("unknown adds nothing"), Parts.Num(), 0);
	EDAAdminShape Shape = EDAAdminShape::Cube;
	TestTrue(TEXT("shape parses"), DAAdminBuildPresets::ParseShape(TEXT("Cylinder"), Shape) && Shape == EDAAdminShape::Cylinder);
	TestFalse(TEXT("unknown shape"), DAAdminBuildPresets::ParseShape(TEXT("torus"), Shape));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS

// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Which disconnects get their reason shown to the player. Pure, no world.
// Run: UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.Admin.Disconnect;Quit" -unattended -nullrhi -nosound

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DAAdminDisconnectNotice.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAdminDisconnectReasonTest, "DA.Admin.Disconnect.ShowsTheServersReason",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDAAdminDisconnectReasonTest::RunTest(const FString& Parameters)
{
	const FString Ban = TEXT("You are banned from this server (until 2026-12-20). Reason: griefing");
	TestEqual(TEXT("A failure the server sent is shown"), UDAAdminDisconnectNotice::ReasonToShow(ENetworkFailure::FailureReceived, Ban), Ban);
	TestEqual(TEXT("Padding trimmed"), UDAAdminDisconnectNotice::ReasonToShow(ENetworkFailure::FailureReceived, TEXT("  Kicked  ")), FString(TEXT("Kicked")));
	TestTrue(TEXT("A plain lost connection shows nothing extra"), UDAAdminDisconnectNotice::ReasonToShow(ENetworkFailure::ConnectionLost, TEXT("Your connection to the host has been lost.")).IsEmpty());
	TestTrue(TEXT("A timeout shows nothing extra"), UDAAdminDisconnectNotice::ReasonToShow(ENetworkFailure::ConnectionTimeout, TEXT("timeout")).IsEmpty());
	return true;
}

#endif

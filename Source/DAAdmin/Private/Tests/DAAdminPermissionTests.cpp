// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Permission tests for the admin suite: who gets which role, who may grant, and that the registry refuses a
// command before its handler runs when the caller's role is too low. Plain C++, no world needed.
// Run: Window > Test Automation, filter "DA.Admin", or
//   UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.Admin;Quit" -unattended -nullrhi -nosound

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DAAdminBuiltins.h"
#include "DAAdminCore.h"

namespace DAAdminPermissionTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	FDAAdminRolePolicy MakePolicy()
	{
		FDAAdminRolePolicy Policy;
		Policy.bGrantLocalHost = false;
		Policy.bGrantEveryoneInEditor = false;
		FDAAdminGrant Grant;
		Grant.PlayerId = TEXT("steam:123");
		Grant.Role = EDAAdminRole::GameMaster;
		Policy.Grants.Add(Grant);
		FDAAdminGrant Empty;
		Empty.Role = EDAAdminRole::Developer;
		Policy.Grants.Add(Empty);
		return Policy;
	}

	FDAAdminRoleInputs Player(const TCHAR* Id)
	{
		FDAAdminRoleInputs Inputs;
		Inputs.PlayerId = Id;
		return Inputs;
	}

	/** A registry with one command per role whose handler counts how often it ran. */
	struct FCountingRegistry
	{
		FDAAdminCommandRegistry Registry;
		int32 Runs = 0;

		FCountingRegistry()
		{
			const EDAAdminRole Roles[] = { EDAAdminRole::None, EDAAdminRole::Observer, EDAAdminRole::Moderator, EDAAdminRole::GameMaster, EDAAdminRole::Developer };
			for (const EDAAdminRole Role : Roles)
			{
				FDAAdminCommandSpec Spec;
				Spec.Name = FString(TEXT("needs_")) + FDAAdminPermissions::RoleName(Role);
				Spec.RequiredRole = Role;
				Spec.MinArgs = 0;
				Spec.MaxArgs = 1;
				Spec.Usage = Spec.Name;
				Registry.AddSpec(Spec);
				Registry.Bind(Spec.Name, [this](const FDAAdminInvocation&, const TArray<FString>&, FDAAdminReply&) { ++Runs; return true; });
			}
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAdminRoleOrderTest, "DA.Admin.Permissions.RoleOrder", DAAdminPermissionTests::TestFlags)
bool FDAAdminRoleOrderTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("anyone meets None"), FDAAdminPermissions::HasAtLeast(EDAAdminRole::None, EDAAdminRole::None));
	TestFalse(TEXT("None does not meet Observer"), FDAAdminPermissions::HasAtLeast(EDAAdminRole::None, EDAAdminRole::Observer));
	TestTrue(TEXT("Developer meets GameMaster"), FDAAdminPermissions::HasAtLeast(EDAAdminRole::Developer, EDAAdminRole::GameMaster));
	TestFalse(TEXT("Moderator does not meet GameMaster"), FDAAdminPermissions::HasAtLeast(EDAAdminRole::Moderator, EDAAdminRole::GameMaster));
	TestFalse(TEXT("GameMaster does not meet Developer"), FDAAdminPermissions::HasAtLeast(EDAAdminRole::GameMaster, EDAAdminRole::Developer));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAdminResolveGrantsTest, "DA.Admin.Permissions.Resolve.Grants", DAAdminPermissionTests::TestFlags)
bool FDAAdminResolveGrantsTest::RunTest(const FString& Parameters)
{
	using namespace DAAdminPermissionTests;
	const FDAAdminRolePolicy Policy = MakePolicy();
	TestEqual(TEXT("granted ID gets its role"), FDAAdminPermissions::ResolveRole(Player(TEXT("steam:123")), Policy), EDAAdminRole::GameMaster);
	TestEqual(TEXT("unknown ID gets nothing"), FDAAdminPermissions::ResolveRole(Player(TEXT("steam:999")), Policy), EDAAdminRole::None);
	TestEqual(TEXT("IDs are case-sensitive"), FDAAdminPermissions::ResolveRole(Player(TEXT("STEAM:123")), Policy), EDAAdminRole::None);
	TestEqual(TEXT("a prefix is not a match"), FDAAdminPermissions::ResolveRole(Player(TEXT("steam:12")), Policy), EDAAdminRole::None);
	// The policy holds a Developer grant with an empty ID: a player with no net ID must not inherit it.
	TestEqual(TEXT("empty ID never matches an empty grant"), FDAAdminPermissions::ResolveRole(Player(TEXT("")), Policy), EDAAdminRole::None);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAdminResolveSourcesTest, "DA.Admin.Permissions.Resolve.Sources", DAAdminPermissionTests::TestFlags)
bool FDAAdminResolveSourcesTest::RunTest(const FString& Parameters)
{
	using namespace DAAdminPermissionTests;
	FDAAdminRolePolicy Policy = MakePolicy();

	FDAAdminRoleInputs Host = Player(TEXT("host"));
	Host.bIsLocalHost = true;
	TestEqual(TEXT("local host gets nothing when the host rule is off"), FDAAdminPermissions::ResolveRole(Host, Policy), EDAAdminRole::None);
	Policy.bGrantLocalHost = true;
	Policy.LocalHostRole = EDAAdminRole::Moderator;
	TestEqual(TEXT("local host gets the host role"), FDAAdminPermissions::ResolveRole(Host, Policy), EDAAdminRole::Moderator);

	FDAAdminRoleInputs Remote = Player(TEXT("remote"));
	TestEqual(TEXT("a remote client is not the host"), FDAAdminPermissions::ResolveRole(Remote, Policy), EDAAdminRole::None);

	FDAAdminRoleInputs Editor = Player(TEXT("pie"));
	Editor.bIsEditorWorld = true;
	TestEqual(TEXT("editor rule off"), FDAAdminPermissions::ResolveRole(Editor, Policy), EDAAdminRole::None);
	Policy.bGrantEveryoneInEditor = true;
	Policy.EditorRole = EDAAdminRole::Developer;
	TestEqual(TEXT("editor rule on"), FDAAdminPermissions::ResolveRole(Editor, Policy), EDAAdminRole::Developer);

	Policy.CommandLineIds.Add(TEXT("cli-admin"));
	TestEqual(TEXT("command line ID is a developer"), FDAAdminPermissions::ResolveRole(Player(TEXT("cli-admin")), Policy), EDAAdminRole::Developer);

	FDAAdminRoleInputs Granted = Player(TEXT("steam:123"));
	Granted.SessionGrant = EDAAdminRole::Developer;
	TestEqual(TEXT("highest source wins"), FDAAdminPermissions::ResolveRole(Granted, Policy), EDAAdminRole::Developer);
	Granted.SessionGrant = EDAAdminRole::Observer;
	TestEqual(TEXT("a lower session grant does not lower a config grant"), FDAAdminPermissions::ResolveRole(Granted, Policy), EDAAdminRole::GameMaster);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAdminResolveDisabledTest, "DA.Admin.Permissions.Resolve.DisabledMeansNobody", DAAdminPermissionTests::TestFlags)
bool FDAAdminResolveDisabledTest::RunTest(const FString& Parameters)
{
	using namespace DAAdminPermissionTests;
	FDAAdminRolePolicy Policy = MakePolicy();
	Policy.bAdminAllowed = false;
	Policy.bGrantLocalHost = true;
	Policy.bGrantEveryoneInEditor = true;
	Policy.CommandLineIds.Add(TEXT("steam:123"));
	FDAAdminRoleInputs Inputs = Player(TEXT("steam:123"));
	Inputs.bIsLocalHost = true;
	Inputs.bIsEditorWorld = true;
	Inputs.SessionGrant = EDAAdminRole::Developer;
	TestEqual(TEXT("every source is ignored when admin is not allowed"), FDAAdminPermissions::ResolveRole(Inputs, Policy), EDAAdminRole::None);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAdminCanGrantTest, "DA.Admin.Permissions.CanGrant", DAAdminPermissionTests::TestFlags)
bool FDAAdminCanGrantTest::RunTest(const FString& Parameters)
{
	using R = EDAAdminRole;
	TestFalse(TEXT("nobody grants themselves"), FDAAdminPermissions::CanGrant(R::Developer, R::None, R::Observer, true));
	TestFalse(TEXT("moderators do not grant"), FDAAdminPermissions::CanGrant(R::Moderator, R::None, R::Observer, false));
	TestTrue(TEXT("game master grants observer"), FDAAdminPermissions::CanGrant(R::GameMaster, R::None, R::Observer, false));
	TestTrue(TEXT("game master grants game master"), FDAAdminPermissions::CanGrant(R::GameMaster, R::Moderator, R::GameMaster, false));
	TestFalse(TEXT("game master cannot grant developer"), FDAAdminPermissions::CanGrant(R::GameMaster, R::None, R::Developer, false));
	TestFalse(TEXT("game master cannot touch another game master"), FDAAdminPermissions::CanGrant(R::GameMaster, R::GameMaster, R::None, false));
	TestFalse(TEXT("game master cannot demote a developer"), FDAAdminPermissions::CanGrant(R::GameMaster, R::Developer, R::None, false));
	TestTrue(TEXT("developer grants developer"), FDAAdminPermissions::CanGrant(R::Developer, R::GameMaster, R::Developer, false));
	TestFalse(TEXT("developer cannot demote a developer"), FDAAdminPermissions::CanGrant(R::Developer, R::Developer, R::None, false));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAdminOverrideTest, "DA.Admin.Permissions.OverrideFloors", DAAdminPermissionTests::TestFlags)
bool FDAAdminOverrideTest::RunTest(const FString& Parameters)
{
	using R = EDAAdminRole;
	TestEqual(TEXT("None keeps the default"), FDAAdminPermissions::ApplyOverride(R::GameMaster, R::None, true), R::GameMaster);
	TestEqual(TEXT("raise works"), FDAAdminPermissions::ApplyOverride(R::Moderator, R::Developer, true), R::Developer);
	TestEqual(TEXT("lower works above the floor"), FDAAdminPermissions::ApplyOverride(R::Developer, R::GameMaster, true), R::GameMaster);
	TestEqual(TEXT("a changing command never drops below moderator"), FDAAdminPermissions::ApplyOverride(R::GameMaster, R::Observer, true), R::Moderator);
	TestEqual(TEXT("a view can drop to observer"), FDAAdminPermissions::ApplyOverride(R::Moderator, R::Observer, false), R::Observer);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAdminDispatchRoleTest, "DA.Admin.Permissions.Dispatch.RefusesBeforeHandler", DAAdminPermissionTests::TestFlags)
bool FDAAdminDispatchRoleTest::RunTest(const FString& Parameters)
{
	using namespace DAAdminPermissionTests;
	const EDAAdminRole Roles[] = { EDAAdminRole::None, EDAAdminRole::Observer, EDAAdminRole::Moderator, EDAAdminRole::GameMaster, EDAAdminRole::Developer };
	for (const EDAAdminRole Caller : Roles)
	{
		for (const EDAAdminRole Needed : Roles)
		{
			FCountingRegistry Fixture;
			FDAAdminInvocation Invocation;
			Invocation.Role = Caller;
			const FString Line = FString(TEXT("needs_")) + FDAAdminPermissions::RoleName(Needed);
			const FDAAdminReply Reply = Fixture.Registry.Dispatch(Invocation, Line);
			const bool bAllowed = static_cast<uint8>(Caller) >= static_cast<uint8>(Needed);
			const FString What = FString::Printf(TEXT("%s running %s"), FDAAdminPermissions::RoleName(Caller), *Line);
			TestEqual(What + TEXT(": result"), Reply.Result, bAllowed ? EDAAdminDispatchResult::Ok : EDAAdminDispatchResult::NotPermitted);
			TestEqual(What + TEXT(": handler runs"), Fixture.Runs, bAllowed ? 1 : 0);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAdminDispatchArgsAfterRoleTest, "DA.Admin.Permissions.Dispatch.RoleCheckedBeforeArguments", DAAdminPermissionTests::TestFlags)
bool FDAAdminDispatchArgsAfterRoleTest::RunTest(const FString& Parameters)
{
	using namespace DAAdminPermissionTests;
	FCountingRegistry Fixture;
	FDAAdminInvocation Invocation;
	Invocation.Role = EDAAdminRole::None;
	// Too many arguments AND too low a role: the answer must be the role, so it reveals nothing about usage.
	const FDAAdminReply Reply = Fixture.Registry.Dispatch(Invocation, TEXT("needs_developer a b c"));
	TestEqual(TEXT("role refusal wins"), Reply.Result, EDAAdminDispatchResult::NotPermitted);
	Invocation.Role = EDAAdminRole::Developer;
	TestEqual(TEXT("then arguments are checked"), Fixture.Registry.Dispatch(Invocation, TEXT("needs_developer a b c")).Result, EDAAdminDispatchResult::BadArguments);
	TestEqual(TEXT("no handler ran"), Fixture.Runs, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAdminDispatchUnboundTest, "DA.Admin.Permissions.Dispatch.UnknownAndUnbound", DAAdminPermissionTests::TestFlags)
bool FDAAdminDispatchUnboundTest::RunTest(const FString& Parameters)
{
	FDAAdminCommandRegistry Registry;
	FDAAdminCommandSpec Spec;
	Spec.Name = TEXT("Lonely");
	Spec.RequiredRole = EDAAdminRole::Observer;
	Registry.AddSpec(Spec);
	FDAAdminInvocation Invocation;
	Invocation.Role = EDAAdminRole::Developer;
	TestTrue(TEXT("names are looked up without case"), Registry.Find(TEXT("LONELY")) != nullptr);
	TestEqual(TEXT("unbound"), Registry.Dispatch(Invocation, TEXT("lonely")).Result, EDAAdminDispatchResult::NotBound);
	TestEqual(TEXT("unknown"), Registry.Dispatch(Invocation, TEXT("nothing")).Result, EDAAdminDispatchResult::UnknownCommand);
	TestFalse(TEXT("binding an unknown name fails"), Registry.Bind(TEXT("nothing"), [](const FDAAdminInvocation&, const TArray<FString>&, FDAAdminReply&) { return true; }));
	TestEqual(TEXT("a bad line is refused"), Registry.Dispatch(Invocation, TEXT("\"open")).Result, EDAAdminDispatchResult::BadLine);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAdminListForTest, "DA.Admin.Permissions.ListFor", DAAdminPermissionTests::TestFlags)
bool FDAAdminListForTest::RunTest(const FString& Parameters)
{
	using namespace DAAdminPermissionTests;
	FCountingRegistry Fixture;
	TestEqual(TEXT("None sees one command"), Fixture.Registry.ListFor(EDAAdminRole::None).Num(), 1);
	TestEqual(TEXT("Moderator sees three"), Fixture.Registry.ListFor(EDAAdminRole::Moderator).Num(), 3);
	const TArray<const FDAAdminCommandSpec*> All = Fixture.Registry.ListFor(EDAAdminRole::Developer);
	TestEqual(TEXT("Developer sees all"), All.Num(), 5);
	bool bSorted = true;
	for (int32 Index = 1; Index < All.Num(); ++Index)
	{
		bSorted = bSorted && All[Index - 1]->Name < All[Index]->Name;
	}
	TestTrue(TEXT("sorted by name"), bSorted);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAdminBuiltinRolesTest, "DA.Admin.Permissions.Builtins.Roles", DAAdminPermissionTests::TestFlags)
bool FDAAdminBuiltinRolesTest::RunTest(const FString& Parameters)
{
	const TArray<FDAAdminCommandSpec>& Specs = DAAdminBuiltins::GetSpecs();
	TestTrue(TEXT("there are built-in commands"), Specs.Num() > 30);
	for (int32 Index = 0; Index < Specs.Num(); ++Index)
	{
		const FDAAdminCommandSpec& Spec = Specs[Index];
		TestEqual(FString::Printf(TEXT("%s is lower case"), *Spec.Name), FDAAdminCommandLine::ToLowerAscii(Spec.Name), Spec.Name);
		TestTrue(FString::Printf(TEXT("%s has usage and help"), *Spec.Name), !Spec.Usage.IsEmpty() && !Spec.Help.IsEmpty());
		TestTrue(FString::Printf(TEXT("%s argument range"), *Spec.Name), Spec.MinArgs >= 0 && Spec.MaxArgs >= Spec.MinArgs && Spec.MaxArgs < DAAdminLimits::MaxTokens);
		if (Spec.bMutates)
		{
			TestTrue(FString::Printf(TEXT("%s changes the game so needs moderator or more"), *Spec.Name),
				FDAAdminPermissions::HasAtLeast(Spec.RequiredRole, EDAAdminRole::Moderator));
			TestFalse(FString::Printf(TEXT("%s changes the game so cannot be watched"), *Spec.Name), Spec.bWatchable);
		}
		for (int32 Other = Index + 1; Other < Specs.Num(); ++Other)
		{
			TestTrue(FString::Printf(TEXT("%s is unique"), *Spec.Name), !(Specs[Other].Name == Spec.Name));
		}
	}

	auto Needs = [this](const TCHAR* Name, EDAAdminRole Role)
	{
		const FDAAdminCommandSpec* Spec = DAAdminBuiltins::FindSpec(Name);
		if (TestNotNull(FString::Printf(TEXT("%s exists"), Name), Spec))
		{
			TestEqual(FString::Printf(TEXT("%s role"), Name), Spec->RequiredRole, Role);
		}
	};
	// The ones that create things or bend rules stay at game master or above; building and grant of roles at the top.
	Needs(TEXT("give"), EDAAdminRole::GameMaster);
	Needs(TEXT("coins"), EDAAdminRole::GameMaster);
	Needs(TEXT("infamy"), EDAAdminRole::GameMaster);
	Needs(TEXT("god"), EDAAdminRole::GameMaster);
	Needs(TEXT("noclip"), EDAAdminRole::GameMaster);
	Needs(TEXT("setattr"), EDAAdminRole::Developer);
	Needs(TEXT("block"), EDAAdminRole::Developer);
	Needs(TEXT("help"), EDAAdminRole::None);
	Needs(TEXT("whoami"), EDAAdminRole::None);
	Needs(TEXT("stats"), EDAAdminRole::Observer);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS

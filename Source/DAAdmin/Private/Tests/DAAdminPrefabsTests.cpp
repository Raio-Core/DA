// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for the grey-box prefab layouts and their placement math. Pure C++, no world needed.
// Run: filter "DA.Admin.Prefabs".

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DAAdminPrefabs.h"

namespace DAAdminPrefabsTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	bool Near(double A, double B) { return FMath::Abs(A - B) < 1e-6; }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAdminPrefabLayoutsTest, "DA.Admin.Prefabs.Layouts", DAAdminPrefabsTests::Flags)
bool FDAAdminPrefabLayoutsTest::RunTest(const FString& Parameters)
{
	const TArray<FString> Names = DAAdminPrefabs::GetNames();
	TestEqual(TEXT("eight built-in prefabs"), Names.Num(), 8);
	for (const FString& PrefabName : Names)
	{
		TArray<FDAAdminPrefabPiece> Pieces;
		TestTrue(*FString::Printf(TEXT("%s builds"), *PrefabName), DAAdminPrefabs::Build(PrefabName, Pieces));
		TestTrue(*FString::Printf(TEXT("%s has pieces"), *PrefabName), Pieces.Num() > 0);
		for (const FDAAdminPrefabPiece& Piece : Pieces)
		{
			TestTrue(*FString::Printf(TEXT("%s sizes are positive"), *PrefabName), Piece.SizeX > 0.0 && Piece.SizeY > 0.0 && Piece.SizeZ > 0.0);
			TestTrue(*FString::Printf(TEXT("%s offsets are finite"), *PrefabName),
				FMath::IsFinite(Piece.X) && FMath::IsFinite(Piece.Y) && FMath::IsFinite(Piece.Z));
			TestTrue(*FString::Printf(TEXT("%s pieces sit on or above the floor"), *PrefabName), Piece.Z - Piece.SizeZ * 0.5 >= -1.0);
		}
	}

	TArray<FDAAdminPrefabPiece> Room;
	DAAdminPrefabs::Build(TEXT("ROOM"), Room);
	TestEqual(TEXT("room: floor, a three-piece doorway wall and three plain walls"), Room.Num(), 7);

	TArray<FDAAdminPrefabPiece> Unknown;
	TestFalse(TEXT("unknown name refused"), DAAdminPrefabs::Build(TEXT("castle"), Unknown));
	TestEqual(TEXT("nothing added for an unknown name"), Unknown.Num(), 0);

	TestEqual(TEXT("shape alias matches da place"), FString(DAAdminPrefabs::ShapeAlias(EDAAdminPrefabShape::Cylinder)), FString(TEXT("cylinder")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAdminPrefabPlacementTest, "DA.Admin.Prefabs.Placement", DAAdminPrefabsTests::Flags)
bool FDAAdminPrefabPlacementTest::RunTest(const FString& Parameters)
{
	using DAAdminPrefabsTests::Near;

	const FVector Snapped = DAAdminPrefabs::Origin(FVector(124.0, -76.0, 13.7), 50.0);
	TestTrue(TEXT("origin X and Y snap to the grid"), Near(Snapped.X, 100.0) && Near(Snapped.Y, -100.0));
	TestTrue(TEXT("origin keeps the surface height"), Near(Snapped.Z, 13.7));
	const FVector Free = DAAdminPrefabs::Origin(FVector(124.0, -76.0, 13.7), 0.0);
	TestTrue(TEXT("no grid, no snapping"), Near(Free.X, 124.0) && Near(Free.Y, -76.0));

	FDAAdminPrefabPiece Piece;
	Piece.X = 100.0;
	Piece.Y = 0.0;
	Piece.Z = 50.0;
	const FVector Base(1000.0, 2000.0, 300.0);

	const FVector Ahead = DAAdminPrefabs::PieceLocation(Piece, Base, 0.0, 1.0);
	TestTrue(TEXT("facing +X keeps the offset"), Near(Ahead.X, 1100.0) && Near(Ahead.Y, 2000.0) && Near(Ahead.Z, 350.0));

	const FVector Turned = DAAdminPrefabs::PieceLocation(Piece, Base, 90.0, 1.0);
	TestTrue(TEXT("facing +Y turns the offset onto Y"), Near(Turned.X, 1000.0) && Near(Turned.Y, 2100.0));

	const FVector Back = DAAdminPrefabs::PieceLocation(Piece, Base, 180.0, 2.0);
	TestTrue(TEXT("scale doubles the offset, facing -X flips it"), Near(Back.X, 800.0) && Near(Back.Y, 2000.0) && Near(Back.Z, 400.0));

	Piece.SizeX = 400.0;
	Piece.SizeY = 20.0;
	Piece.SizeZ = 300.0;
	const FVector Size = DAAdminPrefabs::PieceScale(Piece, 0.5);
	TestTrue(TEXT("actor scale is size over 100 cm, times the prefab scale"), Near(Size.X, 2.0) && Near(Size.Y, 0.1) && Near(Size.Z, 1.5));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS

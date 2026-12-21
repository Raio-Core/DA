// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Misc/AutomationTest.h"
#include "World/DACourierMail.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACourierMailDispatchTest, "DA.Gameplay.World.CourierMailDispatchAndClaim",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDACourierMailDispatchTest::RunTest(const FString& Parameters)
{
	const FName Heartvale("Region_Heartvale");
	const FName Sundered("Region_Sundered");
	TestEqual(TEXT("Local standard postage is 5"), FDACourierMailLogic::ComputePostage(Heartvale, Heartvale, false), static_cast<int64>(5));
	TestEqual(TEXT("Cross-region urgent postage is 24"), FDACourierMailLogic::ComputePostage(Heartvale, Sundered, true), static_cast<int64>(24));
	TestEqual(TEXT("Cross-region urgent travel is 4h"), FDACourierMailLogic::ComputeTravelHours(Heartvale, Sundered, true), 4.0);

	TArray<FDACourierParcel> Queue;
	FDACourierParcel& P = Queue.AddDefaulted_GetRef();
	P.ParcelId = 1;
	P.SenderName = TEXT("Aldric");
	P.RecipientName = TEXT("Mira");
	P.ArrivalSimHours = 14.0;

	TestEqual(TEXT("Not delivered before arrival"), FDACourierMailLogic::DeliverDueParcels(Queue, 12.0), 0);
	TestEqual(TEXT("Delivered at arrival"), FDACourierMailLogic::DeliverDueParcels(Queue, 14.0), 1);

	FDACourierParcel Claimed;
	TestFalse(TEXT("Wrong recipient cannot claim"), FDACourierMailLogic::ClaimParcel(Queue, 1, TEXT("Bandit"), Claimed));
	TestTrue(TEXT("Intended recipient claims parcel"), FDACourierMailLogic::ClaimParcel(Queue, 1, TEXT("Mira"), Claimed));
	TestFalse(TEXT("Claimed parcel cannot be claimed twice"), FDACourierMailLogic::ClaimParcel(Queue, 1, TEXT("Mira"), Claimed));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASealedLettersTest, "DA.Gameplay.World.SealedLettersAndBooks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDASealedLettersTest::RunTest(const FString& Parameters)
{
	FDADocumentRecord Doc;
	Doc.DocumentId = 1;
	Doc.Kind = EDADocumentKind::Letter;
	Doc.Title = TEXT("Warning from Oakcross");
	Doc.AuthorName = TEXT("Aldric");
	Doc.BodyText = TEXT("The north ford is washed out.");
	Doc.bSealed = true;

	bool bTampered = false;
	const FString FirstRead = FDACourierMailLogic::BreakSealAndRead(Doc, bTampered);
	TestEqual(TEXT("Body matches written text"), FirstRead, FString(TEXT("The north ford is washed out.")));
	TestFalse(TEXT("First open of sealed letter is untampered"), bTampered);
	TestFalse(TEXT("Seal is now broken"), Doc.bSealed);

	FDACourierMailLogic::BreakSealAndRead(Doc, bTampered);
	TestTrue(TEXT("Second open detects broken seal"), bTampered);
	return true;
}

#endif

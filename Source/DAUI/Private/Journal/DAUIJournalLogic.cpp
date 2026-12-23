// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Journal/DAUIJournalLogic.h"

#define LOCTEXT_NAMESPACE "DAUIJournal"

namespace DAUIJournalLogic
{
	TArray<FDAUIJournalSection> MakeSections(const FDADiscoveryCatalog& Catalog, const TArray<FDADiscoveryEntry>& Entries)
	{
		TMap<FName, const FDADiscoveryEntry*> Known;
		for (const FDADiscoveryEntry& Entry : Entries)
		{
			Known.Add(Entry.Id, &Entry);
		}

		TArray<FDAUIJournalSection> Sections;
		for (const FDADiscoverySet& SetRow : Catalog.GetSets())
		{
			FDAUIJournalSection Section;
			Section.SetId = SetRow.Id;
			int32 Total = 0;
			int32 Studied = 0;
			for (const FDADiscoveryPlace& Place : Catalog.GetPlaces())
			{
				if (Place.Set != SetRow.Id)
				{
					continue;
				}
				++Total;
				const FDADiscoveryEntry* const* Found = Known.Find(Place.Id);
				if (!Found)
				{
					continue;
				}
				const FDADiscoveryEntry& Entry = **Found;
				FDAUIJournalRow Row;
				Row.PlaceId = Place.Id;
				if (Entry.Has(DADiscoveryState::Studied))
				{
					++Studied;
					Row.Label = FText::FromString(Place.Name);
				}
				else if (Entry.Has(DADiscoveryState::Found))
				{
					Row.Label = FText::Format(LOCTEXT("RowFound", "{0} (not studied)"), FText::FromString(Place.Name));
					Row.bOpen = true;
				}
				else if (Entry.Has(DADiscoveryState::Lead))
				{
					Row.Label = LOCTEXT("RowRiddle", "A riddle");
					Row.bOpen = true;
				}
				else
				{
					Row.Label = LOCTEXT("RowSeen", "Something seen from a height");
				}
				Section.Rows.Add(MoveTemp(Row));
			}
			if (Section.Rows.IsEmpty())
			{
				continue;
			}
			Section.bDone = Studied == Total;
			Section.Heading = FText::Format(LOCTEXT("SetHeading", "{0}  {1}/{2}"), FText::FromString(SetRow.Name), Studied, Total);
			Sections.Add(MoveTemp(Section));
		}
		return Sections;
	}

	void MakePage(const FDADiscoveryCatalog& Catalog, const FDADiscoveryEntry& Entry, FText& OutTitle, FText& OutBody)
	{
		const FDADiscoveryPlace* Place = Catalog.FindPlace(Entry.Id);
		if (!Place)
		{
			OutTitle = FText::GetEmpty();
			OutBody = FText::GetEmpty();
			return;
		}
		if (!Entry.Has(DADiscoveryState::Found))
		{
			if (Entry.Has(DADiscoveryState::Lead))
			{
				OutTitle = LOCTEXT("RiddleTitle", "A riddle");
				OutBody = FText::FromString(Place->Riddle);
			}
			else
			{
				OutTitle = LOCTEXT("SeenTitle", "Something seen from a height");
				OutBody = LOCTEXT("SeenBody", "It is marked on your map, near enough. You will have to walk there to know what it is.");
			}
			return;
		}

		OutTitle = FText::FromString(Place->Name);
		FString Body = Place->Sight;
		if (Entry.Has(DADiscoveryState::Studied))
		{
			Body += TEXT("\n\n") + Place->Lore;
		}
		else
		{
			Body += TEXT("\n\n") + (Place->bDig ? LOCTEXT("ToDig", "Something is buried here. Bring a spade or a pickaxe.") : LOCTEXT("ToStudy", "You have not looked closely yet.")).ToString();
		}
		if (!Entry.FirstFinder.IsEmpty())
		{
			Body += TEXT("\n\n") + FText::Format(LOCTEXT("FirstFinder", "First found by {0}."), FText::FromString(Entry.FirstFinder)).ToString();
		}
		if (const FDADiscoverySet* SetRow = Catalog.FindSet(Place->Set))
		{
			Body += TEXT("\n\n") + SetRow->Name + TEXT(": ") + SetRow->Text;
		}
		OutBody = FText::FromString(Body);
	}

	FDAUIJournalBanner MakeBanner(const FDADiscoveryCatalog& Catalog, EDADiscoveryNotice Notice, FName Id, int32 Count)
	{
		const FDADiscoveryPlace* Place = Catalog.FindPlace(Id);
		const FText Name = Place ? FText::FromString(Place->Name) : FText::GetEmpty();
		FDAUIJournalBanner Banner;
		if (Notice == EDADiscoveryNotice::SetDone)
		{
			if (const FDADiscoverySet* SetRow = Catalog.FindSet(Id))
			{
				Banner.Title = FText::Format(LOCTEXT("BannerSet", "{0}: complete"), FText::FromString(SetRow->Name));
				Banner.Body = FText::Format(LOCTEXT("BannerSetBody", "You have earned the name {0}."), FText::FromString(SetRow->Title));
			}
			return Banner;
		}
		if (!Place)
		{
			return Banner;
		}
		switch (Notice)
		{
		case EDADiscoveryNotice::Found:
			Banner.Title = Name;
			Banner.Body = FText::FromString(Place->Sight);
			break;
		case EDADiscoveryNotice::FoundFirst:
			Banner.Title = FText::Format(LOCTEXT("BannerFirst", "{0}: you are the first to find it"), Name);
			Banner.Body = FText::FromString(Place->Sight);
			break;
		case EDADiscoveryNotice::Studied:
			Banner.Title = Name;
			Banner.Body = FText::FromString(Place->Lore);
			break;
		case EDADiscoveryNotice::Lead:
			Banner.Title = LOCTEXT("BannerLead", "A riddle, for your journal");
			Banner.Body = FText::FromString(Place->Riddle);
			break;
		case EDADiscoveryNotice::Pinned:
			Banner.Title = LOCTEXT("BannerPins", "You can see a long way from here");
			Banner.Body = FText::Format(LOCTEXT("BannerPinsBody", "{0} {0}|plural(one=place,other=places) marked on your map."), Count);
			break;
		case EDADiscoveryNotice::Close:
			Banner.Title = LOCTEXT("BannerClose", "You are close");
			Banner.Body = LOCTEXT("BannerCloseBody", "This looks like the ground a riddle in your journal speaks of.");
			break;
		case EDADiscoveryNotice::NeedsTool:
			Banner.Title = LOCTEXT("BannerTool", "You need something to dig with");
			Banner.Body = LOCTEXT("BannerToolBody", "Bring a spade or a pickaxe.");
			break;
		case EDADiscoveryNotice::NoRoom:
			Banner.Title = LOCTEXT("BannerRoom", "Your bags are full");
			Banner.Body = LOCTEXT("BannerRoomBody", "There is something here to take. Make room and look again.");
			break;
		default:
			break;
		}
		return Banner;
	}
}

#undef LOCTEXT_NAMESPACE

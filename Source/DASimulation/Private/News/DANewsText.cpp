// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "News/DANewsText.h"
#include "DASimRandom.h"
#include "DASimulation.h"
#include "Dom/JsonObject.h"
#include "JsonObjectConverter.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "News/DANewsNetwork.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

// ---- World names ----

bool FDANewsWorldNames::ParseJson(const FString& Json, FString& OutError)
{
	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		OutError = TEXT("World data is not a JSON object.");
		return false;
	}
	TMap<FName, FString> NewRegions;
	TMap<FName, FString> NewFactions;
	const auto ReadList = [&Root](const TCHAR* Field, TMap<FName, FString>& Out)
	{
		const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
		if (!Root->TryGetArrayField(Field, List))
		{
			return;
		}
		for (const TSharedPtr<FJsonValue>& Value : *List)
		{
			const TSharedPtr<FJsonObject>* Entry = nullptr;
			FString Id;
			FString Name;
			if (Value.IsValid() && Value->TryGetObject(Entry) && (*Entry)->TryGetStringField(TEXT("Id"), Id)
				&& (*Entry)->TryGetStringField(TEXT("Name"), Name) && !Id.IsEmpty() && !Name.IsEmpty())
			{
				Out.Add(FName(*Id), Name);
			}
		}
	};
	ReadList(TEXT("Regions"), NewRegions);
	ReadList(TEXT("Factions"), NewFactions);
	if (NewRegions.IsEmpty() && NewFactions.IsEmpty())
	{
		OutError = TEXT("World data names no regions or factions.");
		return false;
	}
	Regions = MoveTemp(NewRegions);
	Factions = MoveTemp(NewFactions);
	FString Blight;
	if (Root->TryGetStringField(TEXT("BlightName"), Blight) && !Blight.IsEmpty())
	{
		BlightName = Blight;
	}
	return true;
}

FDANewsWorldNames FDANewsWorldNames::LoadDefault()
{
	FDANewsWorldNames Names;
	const FString Path = FPaths::ProjectContentDir() / TEXT("DarkAge/Data/World.json");
	FString Json;
	FString Error;
	if (!FFileHelper::LoadFileToString(Json, *Path))
	{
		UE_LOG(LogDASimulation, Warning, TEXT("News: %s not found; place names fall back to their IDs."), *Path);
	}
	else if (!Names.ParseJson(Json, Error))
	{
		UE_LOG(LogDASimulation, Error, TEXT("News: %s: %s Place names fall back to their IDs."), *Path, *Error);
	}
	return Names;
}

FString FDANewsWorldNames::Prettify(FName Id)
{
	if (Id.IsNone())
	{
		return FString();
	}
	FString Raw = Id.ToString();
	int32 Underscore = INDEX_NONE;
	if (Raw.FindChar(TEXT('_'), Underscore) && Underscore < Raw.Len() - 1)
	{
		Raw = Raw.Mid(Underscore + 1); // Drop the Region_ / Faction_ / Item_ prefix.
	}
	FString Out;
	Out.Reserve(Raw.Len() + 4);
	for (int32 Index = 0; Index < Raw.Len(); ++Index)
	{
		const TCHAR Char = Raw[Index];
		if (Char == TEXT('_'))
		{
			Out.AppendChar(TEXT(' '));
			continue;
		}
		if (Index > 0 && FChar::IsUpper(Char) && FChar::IsLower(Raw[Index - 1]))
		{
			Out.AppendChar(TEXT(' '));
		}
		Out.AppendChar(Char);
	}
	return Out;
}

FString FDANewsWorldNames::RegionName(FName Region) const
{
	if (const FString* Found = Regions.Find(Region))
	{
		return *Found;
	}
	return Prettify(Region);
}

FString FDANewsWorldNames::FactionName(FName Faction) const
{
	if (const FString* Found = Factions.Find(Faction))
	{
		return *Found;
	}
	return Prettify(Faction);
}

// ---- Tavern rumours ----

bool FDARumourLibrary::ParseJson(const FString& Json, FString& OutError)
{
	TArray<FDATavernRumour> Parsed;
	if (!FJsonObjectConverter::JsonArrayStringToUStruct(Json, &Parsed, 0, 0))
	{
		OutError = TEXT("Rumour data is not a JSON array of rumours.");
		return false;
	}
	Parsed.RemoveAll([](const FDATavernRumour& Rumour) { return Rumour.Text.TrimStartAndEnd().IsEmpty(); });
	Rumours = MoveTemp(Parsed);
	return true;
}

FDARumourLibrary FDARumourLibrary::LoadDefault()
{
	FDARumourLibrary Library;
	const FString Path = FPaths::ProjectContentDir() / TEXT("DarkAge/Data/Rumours.json");
	FString Json;
	FString Error;
	if (!FFileHelper::LoadFileToString(Json, *Path))
	{
		UE_LOG(LogDASimulation, Warning, TEXT("News: %s not found; taverns will only talk about real news."), *Path);
	}
	else if (!Library.ParseJson(Json, Error))
	{
		UE_LOG(LogDASimulation, Error, TEXT("News: %s: %s"), *Path, *Error);
	}
	return Library;
}

void FDARumourLibrary::Pick(FName Faction, uint64 Seed, int32 Count, TArray<const FDATavernRumour*>& Out) const
{
	Out.Reset();
	if (Count <= 0 || Rumours.IsEmpty())
	{
		return;
	}
	TArray<const FDATavernRumour*> Own;
	TArray<const FDATavernRumour*> Anywhere;
	TArray<const FDATavernRumour*> Foreign;
	for (const FDATavernRumour& Rumour : Rumours)
	{
		if (Rumour.Factions.IsEmpty())
		{
			Anywhere.Add(&Rumour);
		}
		else if (!Faction.IsNone() && Rumour.Factions.Contains(Faction))
		{
			Own.Add(&Rumour);
		}
		else
		{
			Foreign.Add(&Rumour);
		}
	}
	FDASimRandom Random(Seed);
	// Half the talk is about the settlement's own people when there is any, the rest is general.
	const auto Draw = [&Random, &Out](TArray<const FDATavernRumour*>& Pool, int32 Want)
	{
		while (Want-- > 0 && !Pool.IsEmpty())
		{
			const int32 Index = Random.Index(Pool.Num());
			Out.Add(Pool[Index]);
			Pool.RemoveAtSwap(Index);
		}
	};
	Draw(Own, (Count + 1) / 2);
	Draw(Anywhere, Count - Out.Num());
	Draw(Own, Count - Out.Num());
	Draw(Foreign, Count - Out.Num());
}

// ---- Templates ----

FDANewsTemplates::FDANewsTemplates()
{
	LeadCertain = { TEXT("It's true: "), TEXT("No doubt about it: "), TEXT("Everyone knows it: ") };
	LeadLikely = { TEXT("Word is "), TEXT("Folk are saying "), TEXT("I had it from a carter: ") };
	LeadHearsay = { TEXT("They say "), TEXT("I heard tell "), TEXT("There's talk that ") };
	LeadDoubtful = { TEXT("Some fool swears "), TEXT("I don't believe it, but they say "), TEXT("Third-hand, mind: ") };
	Contested = { TEXT(" Others tell it differently."), TEXT(" Though I've heard another version.") };

	Death = { TEXT("{Target} is dead, {Place}, {When}."), TEXT("{Target} died {Place} {When}.") };
	Killing = { TEXT("{Actor} killed {Target} {Place}, {When}."), TEXT("{Target} was murdered {Place} {When}, by {Actor}.") };
	Assault = { TEXT("{Actor} set upon {Target} {Place}, {When}."), TEXT("{Target} was beaten {Place} {When}, by {Actor}.") };
	Robbery = { TEXT("{Actor} robbed {Target} {Place}, {When}."), TEXT("{Target} was robbed {Place} {When}. {Actor} did it.") };
	Kindness = { TEXT("{Actor} helped {Target} {Place}, {When}."), TEXT("{Actor} did {Target} a good turn {Place} {When}.") };
	BeastSlain = { TEXT("{Count} {Subject} were put down {Place}, {When}."), TEXT("someone cleared {Count} {Subject} {Place} {When}.") };
	BossSlain = { TEXT("{Subject} is dead! {Actor} slew it {Place}, {When}."), TEXT("{Subject} fell {Place} {When}, at {Actor}'s hand.") };
	WarMustered = { TEXT("{Winner} are mustering against {Loser} {Place}."), TEXT("{Winner} have called their spears out against {Loser}, {Place}.") };
	BattleWon = { TEXT("{Winner} beat {Loser} {Place}, {When}. {Count} fell."), TEXT("{Loser} were broken by {Winner} {Place} {When}, {Count} dead on the field.") };
	BountyPosted = { TEXT("there's {Coin} coin on {Target}'s head."), TEXT("someone put a price of {Coin} coin on {Target}.") };
	BountyClaimed = { TEXT("{Actor} collected {Coin} coin for {Target}'s head, {When}."), TEXT("{Target}'s bounty is paid: {Actor} took it, {When}.") };
	PriceRise = { TEXT("{Subject} costs {Percent} more {Place} than it did."), TEXT("{Subject} is dear {Place} now, up {Percent}.") };
	PriceFall = { TEXT("{Subject} is going cheap {Place}, down {Percent}."), TEXT("you can get {Subject} for {Percent} less {Place}.") };
	PlayerFell = { TEXT("{Target} fell {Place}, {When}, by {Actor}'s hand."), TEXT("{Actor} cut down {Target} {Place} {When}.") };
	Sighting = { TEXT("{Subject} have been seen {Place}."), TEXT("there are {Subject} about, {Place}. Keep to the road.") };

	Headlines.Add(EDANewsKind::Death, TEXT("A death {Place}"));
	Headlines.Add(EDANewsKind::Killing, TEXT("Murder {Place}"));
	Headlines.Add(EDANewsKind::Assault, TEXT("Violence {Place}"));
	Headlines.Add(EDANewsKind::Robbery, TEXT("Robbery {Place}"));
	Headlines.Add(EDANewsKind::Kindness, TEXT("A good turn {Place}"));
	Headlines.Add(EDANewsKind::BeastSlain, TEXT("{Subject} cleared {Place}"));
	Headlines.Add(EDANewsKind::BossSlain, TEXT("{Subject} slain"));
	Headlines.Add(EDANewsKind::WarMustered, TEXT("{Winner} march on {Loser}"));
	Headlines.Add(EDANewsKind::BattleWon, TEXT("Battle {Place}: {Winner} victorious"));
	Headlines.Add(EDANewsKind::BountyPosted, TEXT("Wanted: {Target}"));
	Headlines.Add(EDANewsKind::BountyClaimed, TEXT("Bounty paid on {Target}"));
	Headlines.Add(EDANewsKind::PriceRise, TEXT("{Subject} dear {Place}"));
	Headlines.Add(EDANewsKind::PriceFall, TEXT("{Subject} cheap {Place}"));
	Headlines.Add(EDANewsKind::PlayerFell, TEXT("{Target} fallen {Place}"));
	Headlines.Add(EDANewsKind::Sighting, TEXT("{Subject} seen {Place}"));

	TavernLead = { FString(), TEXT("Have you heard? "), TEXT("Here's one for you. ") };
}

const TArray<FString>& FDANewsTemplates::BodiesFor(EDANewsKind Kind) const
{
	static const TArray<FString> Empty;
	switch (Kind)
	{
	case EDANewsKind::Death: return Death;
	case EDANewsKind::Killing: return Killing;
	case EDANewsKind::Assault: return Assault;
	case EDANewsKind::Robbery: return Robbery;
	case EDANewsKind::Kindness: return Kindness;
	case EDANewsKind::BeastSlain: return BeastSlain;
	case EDANewsKind::BossSlain: return BossSlain;
	case EDANewsKind::WarMustered: return WarMustered;
	case EDANewsKind::BattleWon: return BattleWon;
	case EDANewsKind::BountyPosted: return BountyPosted;
	case EDANewsKind::BountyClaimed: return BountyClaimed;
	case EDANewsKind::PriceRise: return PriceRise;
	case EDANewsKind::PriceFall: return PriceFall;
	case EDANewsKind::PlayerFell: return PlayerFell;
	case EDANewsKind::Sighting: return Sighting;
	default: return Empty;
	}
}

// ---- Text ----

namespace DANewsTextPrivate
{
	const FString& PickOne(const TArray<FString>& Options, FDASimRandom& Random)
	{
		static const FString Empty;
		return Options.IsEmpty() ? Empty : Options[Random.Index(Options.Num())];
	}
}

FString FDANewsText::Capitalize(const FString& Text)
{
	FString Result = Text;
	for (int32 Index = 0; Index < Result.Len(); ++Index)
	{
		if (FChar::IsAlpha(Result[Index]))
		{
			Result[Index] = FChar::ToUpper(Result[Index]);
			break;
		}
		if (!FChar::IsWhitespace(Result[Index]) && Result[Index] != TEXT('"') && Result[Index] != TEXT('\''))
		{
			break;
		}
	}
	return Result;
}

FString FDANewsText::Render(const FString& Template, const TMap<FString, FString>& Tokens)
{
	FString Result = Template;
	for (const TPair<FString, FString>& Pair : Tokens)
	{
		Result.ReplaceInline(*(TEXT("{") + Pair.Key + TEXT("}")), *Pair.Value, ESearchCase::CaseSensitive);
	}
	return Result;
}

FString FDANewsText::DescribeWhen(double NowSimSeconds, double EventSimSeconds, int32 Hops)
{
	const double Hours = FMath::Max(0.0, NowSimSeconds - EventSimSeconds) / 3600.0;
	if (Hops >= 4)
	{
		return TEXT("some days back, nobody's sure when");
	}
	const FString About = Hops >= 2 ? TEXT("about ") : TEXT("");
	if (Hours < 1.0)
	{
		return TEXT("just now");
	}
	if (Hours < 12.0)
	{
		return Hops >= 2 ? TEXT("today, or so they say") : TEXT("earlier today");
	}
	if (Hours < 36.0)
	{
		return About + TEXT("yesterday");
	}
	return FString::Printf(TEXT("%s%d days ago"), *About, FMath::Max(2, FMath::RoundToInt(static_cast<float>(Hours / 24.0))));
}

FString FDANewsText::ConfidenceLabel(float Confidence, const FDANewsTemplates& Templates)
{
	if (Confidence >= Templates.CertainAt)
	{
		return TEXT("Certain");
	}
	if (Confidence >= Templates.LikelyAt)
	{
		return TEXT("Likely");
	}
	if (Confidence >= Templates.HearsayAt)
	{
		return TEXT("Hearsay");
	}
	return TEXT("Doubtful");
}

TMap<FString, FString> FDANewsText::MakeTokens(const FDANewsReport& Report, const FDANewsTextContext& Context, const FDANewsTemplates& Templates)
{
	const FDANewsWorldNames Fallback;
	const FDANewsWorldNames& Names = Context.Names ? *Context.Names : Fallback;

	TMap<FString, FString> Tokens;
	Tokens.Add(TEXT("Actor"), Report.bKnowsActor && !Report.ActorLabel.IsEmpty() ? Report.ActorLabel : Templates.SomeoneActor);
	Tokens.Add(TEXT("Target"), !Report.TargetLabel.IsEmpty() ? Report.TargetLabel : Templates.SomeoneTarget);

	const FName PlaceRegion = Report.OriginRegion.IsNone() ? Report.Region : Report.OriginRegion;
	FString Place;
	if (!Report.bKnowsPlace || PlaceRegion.IsNone())
	{
		Place = Templates.SomewherePlace;
	}
	else if (PlaceRegion == Report.Region)
	{
		Place = TEXT("here");
	}
	else
	{
		Place = TEXT("in ") + Names.RegionName(PlaceRegion);
	}
	// Headlines read better without "in here".
	Tokens.Add(TEXT("Place"), Place);
	Tokens.Add(TEXT("When"), DescribeWhen(Context.NowSimSeconds, Report.SimTime, Report.Hops));

	const bool bFactions = Report.Kind == EDANewsKind::WarMustered || Report.Kind == EDANewsKind::BattleWon;
	FString Subject = Report.SubjectLabel;
	if (Subject.IsEmpty())
	{
		Subject = bFactions ? Names.FactionName(Report.Subject)
			: (Context.SubjectName ? Context.SubjectName(Report.Subject) : FDANewsWorldNames::Prettify(Report.Subject));
	}
	Tokens.Add(TEXT("Subject"), Subject);
	Tokens.Add(TEXT("Winner"), Names.FactionName(Report.Subject));
	Tokens.Add(TEXT("Loser"), Names.FactionName(Report.Subject2));

	const int32 Rounded = FMath::Max(1, FMath::RoundToInt(Report.Magnitude));
	// Far stories lose their numbers: "a dozen", "scores".
	FString Count;
	if (Report.Hops >= 2 && Rounded > 3)
	{
		Count = Rounded >= 40 ? TEXT("scores of") : (Rounded >= 10 ? TEXT("a dozen or more") : TEXT("a handful of"));
	}
	else
	{
		Count = FString::FromInt(Rounded);
	}
	Tokens.Add(TEXT("Count"), Count);
	Tokens.Add(TEXT("Coin"), FString::Printf(TEXT("%lld"), static_cast<long long>(FMath::Max(0.0, FMath::RoundToDouble(Report.Magnitude)))));
	const float Ratio = Report.Magnitude > 0.f ? Report.Magnitude : 1.f;
	const int32 Percent = FMath::RoundToInt(FMath::Abs(Ratio - 1.f) * 100.f);
	Tokens.Add(TEXT("Percent"), Percent >= 100 ? FString::Printf(TEXT("%.1fx"), Ratio) : FString::Printf(TEXT("%d%%"), Percent));
	Tokens.Add(TEXT("Blight"), Names.BlightName);
	return Tokens;
}

FDANewsView FDANewsText::MakeView(const FDANewsReport& Report, const FDASettlementNews* Store, const FDANewsTextContext& Context,
	const FDANewsTemplates& Templates)
{
	using namespace DANewsTextPrivate;
	FDANewsView View;
	View.EventId = Report.EventId;
	View.Kind = Report.Kind;
	View.Channel = Report.Channel;
	View.Confidence = Report.Fidelity;
	View.ConfidenceLabel = ConfidenceLabel(Report.Fidelity, Templates);
	View.bContested = Store && Store->CountVersions(Report.EventId) > 1;
	View.AgeHours = static_cast<float>(FMath::Max(0.0, Context.NowSimSeconds - Report.ArrivedSimTime) / 3600.0);

	const FDANewsWorldNames Fallback;
	const FDANewsWorldNames& Names = Context.Names ? *Context.Names : Fallback;
	const FName PlaceRegion = Report.OriginRegion.IsNone() ? Report.Region : Report.OriginRegion;
	View.PlaceName = Report.bKnowsPlace ? Names.RegionName(PlaceRegion) : FString();

	TMap<FString, FString> Tokens = MakeTokens(Report, Context, Templates);
	View.WhenText = Tokens.FindRef(TEXT("When"));

	// Seeded by the event and this settlement, so the same notice reads the same until it changes.
	FDASimRandom Random(FDASimRandom::Seed(Context.Seed, static_cast<uint64>(Report.EventId), Report.GetVersionKey(), GetTypeHash(Report.Region)));
	const TArray<FString>* Leads = &Templates.LeadDoubtful;
	if (Report.Fidelity >= Templates.CertainAt)
	{
		Leads = &Templates.LeadCertain;
	}
	else if (Report.Fidelity >= Templates.LikelyAt)
	{
		Leads = &Templates.LeadLikely;
	}
	else if (Report.Fidelity >= Templates.HearsayAt)
	{
		Leads = &Templates.LeadHearsay;
	}
	const FString& Lead = PickOne(*Leads, Random);
	const FString& BodyTemplate = PickOne(Templates.BodiesFor(Report.Kind), Random);
	FString Body = Render(BodyTemplate, Tokens);
	View.Body = Capitalize(Lead + Body);
	if (View.bContested)
	{
		View.Body += PickOne(Templates.Contested, Random);
	}

	// Headlines: "here" reads badly ("Murder here" is fine, "Murder in here" is not), so use the place's name.
	TMap<FString, FString> HeadTokens = Tokens;
	HeadTokens.Add(TEXT("Place"), Report.bKnowsPlace && !View.PlaceName.IsEmpty() ? TEXT("at ") + View.PlaceName : FString());
	const FString* Headline = Templates.Headlines.Find(Report.Kind);
	View.Headline = Capitalize(Render(Headline ? *Headline : FString(TEXT("News {Place}")), HeadTokens).TrimStartAndEnd());
	return View;
}

FDANewsView FDANewsText::MakeTavernView(const FDATavernRumour& Rumour, const FDANewsTextContext& Context, const FDANewsTemplates& Templates)
{
	using namespace DANewsTextPrivate;
	FDASimRandom Random(FDASimRandom::Seed(Context.Seed, static_cast<uint64>(Rumour.Id), 0x7A7E4Eull));
	FDANewsView View;
	View.EventId = 0;
	View.Kind = EDANewsKind::None;
	View.Channel = EDANewsChannel::Hearsay;
	View.Confidence = 0.4f;
	View.ConfidenceLabel = ConfidenceLabel(View.Confidence, Templates);
	View.Body = PickOne(Templates.TavernLead, Random) + Rumour.Text;
	View.Headline = TEXT("Tavern talk");
	return View;
}

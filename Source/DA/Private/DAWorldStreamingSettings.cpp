// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAWorldStreamingSettings.h"

#include "DAWorldStreamingLibrary.h"

UDAWorldStreamingSettings::UDAWorldStreamingSettings()
{
	AlwaysLoadedGroups = { TEXT("water") };

	FDADistantSceneryLayer& Buildings = DistantLayers.AddDefaulted_GetRef();
	Buildings.Name = TEXT("Buildings");
	Buildings.Kind = EDADistantSceneryKind::Approximated;
	Buildings.Groups = { TEXT("houses"), TEXT("wall") };

	FDADistantSceneryLayer& Nature = DistantLayers.AddDefaulted_GetRef();
	Nature.Name = TEXT("Nature");
	Nature.Kind = EDADistantSceneryKind::Instanced;
	Nature.Groups = { TEXT("trees"), TEXT("rocks") };
}

const FDADistantSceneryLayer* UDAWorldStreamingSettings::FindDistantLayer(const FString& Label) const
{
	return DistantLayers.FindByPredicate([&Label](const FDADistantSceneryLayer& Layer)
	{
		return !Layer.Name.IsNone() && FDASceneryCells::IsInAnyGroup(Label, Layer.Groups);
	});
}

bool UDAWorldStreamingSettings::IsAlwaysLoaded(const FString& Label) const
{
	return FDASceneryCells::IsInAnyGroup(Label, AlwaysLoadedGroups);
}

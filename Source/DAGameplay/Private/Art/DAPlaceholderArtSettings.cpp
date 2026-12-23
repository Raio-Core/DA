// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Art/DAPlaceholderArtSettings.h"

bool UDAPlaceholderArtSettings::SaveSwaps(const TArray<FDAPlaceholderArt>& NewSwaps)
{
#if WITH_EDITOR
	UDAPlaceholderArtSettings* Settings = GetMutableDefault<UDAPlaceholderArtSettings>();
	Settings->Swaps = NewSwaps;
	return SaveSettingsObject(Settings);
#else
	return false;
#endif
}

bool UDAPlaceholderArtSettings::SaveSettingsObject(UObject* SettingsObject)
{
#if WITH_EDITOR
	if (!SettingsObject || !SettingsObject->GetClass()->HasAnyClassFlags(CLASS_DefaultConfig))
	{
		return false;
	}
	// Scripts may hand over the class default or GetMutableDefault's object; both are the CDO.
	UObject* Defaults = SettingsObject->GetClass()->GetDefaultObject();
	if (Defaults != SettingsObject)
	{
		return false;
	}
	return Defaults->TryUpdateDefaultConfigFile();
#else
	return false;
#endif
}

// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAGraphicsSubsystem.h"

#include "DAGraphicsPresets.h"
#include "DAUI.h"
#include "DAUIUserPrefs.h"
#include "GameFramework/GameUserSettings.h"
#include "Misc/App.h"
#include "Misc/ConfigCacheIni.h"

#if PLATFORM_WINDOWS
#include "Templates/RefCounting.h"
#include "Windows/AllowWindowsPlatformTypes.h"
#include <dxgi1_6.h>
#include "Windows/HideWindowsPlatformTypes.h"
// The Windows headers define this as a type name, and unity builds would carry it into the next file.
#undef small
#endif

void UDAGraphicsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings();
	if (GIsEditor || !FApp::CanEverRender() || !Settings)
	{
		return;
	}

	UDAUIUserPrefs& Prefs = UDAUIUserPrefs::Get();
	const UDAGraphicsPresets& Presets = UDAGraphicsPresets::Get();
	const FDAHardware Hardware = FDAHardware::Read();
	if (Prefs.GraphicsCardIndex != INDEX_NONE && Prefs.GraphicsCardName != Hardware.GpuName)
	{
		UE_LOG(LogDAUI, Warning, TEXT("Graphics: the player chose card %d (%s) but the game runs on %s."),
			Prefs.GraphicsCardIndex, *Prefs.GraphicsCardName, *Hardware.GpuName);
	}

	const int32 Picked = !Prefs.bGraphicsDetected && Presets.bDetectOnFirstLaunch ? Presets.PickFor(Hardware) : INDEX_NONE;
	if (Picked != INDEX_NONE)
	{
		UE_LOG(LogDAUI, Log, TEXT("Graphics: first start on %s (%.1f GB), %.1f GB memory, %d cores: picked %s."),
			*Hardware.GpuName, Hardware.VideoMemoryGB, Hardware.MemoryGB, Hardware.Cores, *Presets.Presets[Picked].Id.ToString());
		Presets.ChoicesOf(Picked).Apply(*Settings);
		// Window mode and resolution keep the engine's first-start values, so the window does not jump.
		Settings->ApplyNonResolutionSettings();
		Settings->SaveSettings();
		Prefs.bGraphicsDetected = true;
		Prefs.SaveConfig();
	}
	else if (Prefs.bGraphicsDetected)
	{
		// The engine has already applied its own quality levels; this adds the upscaler and the savings.
		FDAGraphicsChoices::ReadCurrent(*Settings).Apply(*Settings);
	}
}

TArray<FDAGraphicsCard> UDAGraphicsSubsystem::ListCards()
{
	TArray<FDAGraphicsCard> Cards;
#if PLATFORM_WINDOWS
	TRefCountPtr<IDXGIFactory1> Factory;
	if (FAILED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(Factory.GetInitReference()))))
	{
		return Cards;
	}
	TRefCountPtr<IDXGIFactory6> Factory6;
	Factory->QueryInterface(__uuidof(IDXGIFactory6), reinterpret_cast<void**>(Factory6.GetInitReference()));

	// The engine numbers cards in the order Windows gives them, fastest first where Windows can sort them.
	for (uint32 Index = 0; Index < 16; ++Index)
	{
		TRefCountPtr<IDXGIAdapter1> Adapter;
		const HRESULT Found = Factory6
			? Factory6->EnumAdapterByGpuPreference(Index, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, __uuidof(IDXGIAdapter1), reinterpret_cast<void**>(Adapter.GetInitReference()))
			: Factory->EnumAdapters1(Index, Adapter.GetInitReference());
		if (FAILED(Found) || !Adapter)
		{
			break;
		}
		DXGI_ADAPTER_DESC1 Desc = {};
		if (SUCCEEDED(Adapter->GetDesc1(&Desc)) && !(Desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE))
		{
			FDAGraphicsCard& Card = Cards.AddDefaulted_GetRef();
			Card.Index = static_cast<int32>(Index);
			Card.Name = FString(Desc.Description).TrimStartAndEnd();
		}
	}
#endif
	return Cards;
}

bool UDAGraphicsSubsystem::ChooseCard(const FDAGraphicsCard& Card)
{
	if (GIsEditor || !GConfig)
	{
		return false;
	}
	UDAUIUserPrefs& Prefs = UDAUIUserPrefs::Get();
	Prefs.GraphicsCardIndex = Card.Index;
	Prefs.GraphicsCardName = Card.Name;

	const TCHAR* Section = TEXT("SystemSettings");
	const TCHAR* Key = TEXT("r.GraphicsAdapter");
	if (Card.Index == INDEX_NONE)
	{
		GConfig->RemoveKey(Section, Key, GEngineIni);
	}
	else
	{
		GConfig->SetInt(Section, Key, Card.Index, GEngineIni);
	}
	GConfig->Flush(false, GEngineIni);
	return true;
}

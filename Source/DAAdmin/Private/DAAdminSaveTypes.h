// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAAdminTypes.h"
#include "Items/DAInventory.h"
#include "World/DAWeather.h"
#include "DAAdminSaveTypes.generated.h"

/** A named spot in one map, shared by all staff on the server. */
USTRUCT()
struct FDAAdminBookmark
{
	GENERATED_BODY()

	UPROPERTY() FString Name;
	UPROPERTY() FVector Location = FVector::ZeroVector;
	UPROPERTY() float Yaw = 0.f;
	UPROPERTY() FString Note;
	UPROPERTY() FString SavedBy;
};

USTRUCT()
struct FDAAdminBookmarkFile
{
	GENERATED_BODY()

	UPROPERTY() TArray<FDAAdminBookmark> Bookmarks;
};

/** Everything needed to put a test back exactly: where you stood, what you carried, the time and the weather. */
USTRUCT()
struct FDAAdminTestState
{
	GENERATED_BODY()

	UPROPERTY() FString Name;
	UPROPERTY() FString Map;
	UPROPERTY() FString SavedAt;
	UPROPERTY() FString SavedBy;
	UPROPERTY() FVector Location = FVector::ZeroVector;
	UPROPERTY() float Yaw = 0.f;
	UPROPERTY() TArray<FDAInventorySlot> Slots;
	UPROPERTY() int64 Coins = 0;
	UPROPERTY() bool bHasSky = false;
	UPROPERTY() float SkyHour = 12.f;
	UPROPERTY() bool bHasWeather = false;
	UPROPERTY() EDAWeatherState Weather = EDAWeatherState::Clear;
	UPROPERTY() float WeatherIntensity = 1.f;
};

/** One placed block-out prop. */
USTRUCT()
struct FDAAdminProp
{
	GENERATED_BODY()

	UPROPERTY() FSoftObjectPath Mesh;
	UPROPERTY() FVector Location = FVector::ZeroVector;
	UPROPERTY() FRotator Rotation = FRotator::ZeroRotator;
	UPROPERTY() FVector Scale = FVector::OneVector;
};

USTRUCT()
struct FDAAdminPropFile
{
	GENERATED_BODY()

	UPROPERTY() TArray<FDAAdminProp> Props;
};

/** A role given in game with "da role", kept across restarts. */
USTRUCT()
struct FDAAdminSavedRole
{
	GENERATED_BODY()

	UPROPERTY() FString PlayerId;
	UPROPERTY() FString Name;
	UPROPERTY() EDAAdminRole Role = EDAAdminRole::None;
	UPROPERTY() FString By;
	UPROPERTY() FString At;
};

/** A ban or a mute. Until is an ISO-8601 UTC time; empty means permanent. */
USTRUCT()
struct FDAAdminSanction
{
	GENERATED_BODY()

	UPROPERTY() FString PlayerId;
	UPROPERTY() FString Name;
	UPROPERTY() FString Reason;
	UPROPERTY() FString By;
	UPROPERTY() FString At;
	UPROPERTY() FString Until;
};

/** Saved/DAAdmin/Moderation.json on the server. */
USTRUCT()
struct FDAAdminModerationFile
{
	GENERATED_BODY()

	UPROPERTY() TArray<FDAAdminSavedRole> Roles;
	UPROPERTY() TArray<FDAAdminSanction> Bans;
	UPROPERTY() TArray<FDAAdminSanction> Mutes;
};

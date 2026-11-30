// Copyright 2026 Mantle Place LLC. Licensed under the Apache License, Version 2.0.

#pragma once

#include "CoreMinimal.h"

struct MANTLEPLACERUNTIME_API FMantlePlaceConnectedHost
{
	int32 Protocol = 1;

	FString Host;

	FString HostVersion;

	FString PluginVersion;

	TOptional<FString> Document;

	FString Machine;

	FString ReadsMin;

	int32 ReadsMaxMajor = 0;

	FString ToJson() const;
};

struct MANTLEPLACERUNTIME_API FMantlePlaceConnectedHostLogic
{
	static int32 Protocol();

	static const TCHAR* HostId();

	static FMantlePlaceConnectedHost Announce(
		const FString& HostVersion, const FString& PluginVersion, const FString& Document, const FString& Machine);

	static FString ConnectionIdPrefix();

	static FString NewConnectionId();

	static const FString& ThisLaunchConnectionId();
};

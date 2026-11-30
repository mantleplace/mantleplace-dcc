// Copyright 2026 Mantle Place LLC. Licensed under the Apache License, Version 2.0.

#pragma once

#include "CoreMinimal.h"

enum class EMantlePlaceExportRefusalKind : uint8
{
	SignInNeeded,
	WebMovedFirst,
	RateLimited,
	RetryLater,
	Rejected
};

struct MANTLEPLACERUNTIME_API FMantlePlaceExportRefusal
{
	EMantlePlaceExportRefusalKind Kind = EMantlePlaceExportRefusalKind::Rejected;

	int32 Status = 0;

	FString Code;

	FString Message;

	int32 RetryAfterMs = 0;

	bool IsFault() const;
};

struct MANTLEPLACERUNTIME_API FMantlePlaceExportRefusals
{
	static constexpr int32 DefaultRetryAfterMs = 1000;

	static const TCHAR* InvalidTransitionCode();

	static FMantlePlaceExportRefusal Classify(int32 Status, const FString& Body);
};

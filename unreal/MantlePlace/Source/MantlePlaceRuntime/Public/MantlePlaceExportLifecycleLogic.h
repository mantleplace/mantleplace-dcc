// Copyright 2026 Mantle Place LLC. Licensed under the Apache License, Version 2.0.

#pragma once

#include "CoreMinimal.h"

enum class EMantlePlaceExportStatus : uint8
{
	Sent,
	Received,
	WaitingForBundle,
	AwaitingOptions,
	Importing,
	Imported,
	Failed,
	Cancelled
};

struct MANTLEPLACERUNTIME_API FMantlePlaceExportStatuses
{
	static const TCHAR* ToWire(EMantlePlaceExportStatus Status);

	static bool TryParse(const FString& Wire, EMantlePlaceExportStatus& OutStatus);

	static bool IsTerminal(EMantlePlaceExportStatus Status);

	static TArray<EMantlePlaceExportStatus> All();
};

struct MANTLEPLACERUNTIME_API FMantlePlaceHostExport
{
	FString Id;

	FString OrderId;

	FString Host;

	FString TargetConnectionId;

	TOptional<FString> TargetDocument;

	TOptional<FString> TargetMachine;

	TOptional<FString> TargetPluginVersion;

	EMantlePlaceExportStatus Status = EMantlePlaceExportStatus::Sent;

	TOptional<int32> Progress;

	TOptional<FString> FailureReason;

	TOptional<FString> FailureMessage;

	FString CreatedAt;

	FString UpdatedAt;

	TOptional<FString> EndedAt;

	bool IsFor(const FString& ConnectionId) const;

	bool operator==(const FMantlePlaceHostExport& Other) const;
};

struct MANTLEPLACERUNTIME_API FMantlePlaceHostExports
{
	static FString TryParse(const FString& Json, FMantlePlaceHostExport& OutExport);

	static FString TryParseList(const FString& Body, TArray<FMantlePlaceHostExport>& OutExports);

	static TArray<FMantlePlaceHostExport> ForConnection(const TArray<FMantlePlaceHostExport>& Exports, const FString& ConnectionId);
};

struct MANTLEPLACERUNTIME_API FMantlePlaceExportTransition
{
	EMantlePlaceExportStatus Status = EMantlePlaceExportStatus::Received;

	TOptional<int32> Progress;

	TOptional<FString> Reason;

	TOptional<FString> Message;
};

struct MANTLEPLACERUNTIME_API FMantlePlaceExportTransitions
{
	static constexpr int32 MessageLimit = 1000;

	static const TCHAR* UnsupportedVersionReason();

	static FMantlePlaceExportTransition Received();

	static FMantlePlaceExportTransition WaitingForBundle();

	static FMantlePlaceExportTransition AwaitingOptions();

	static FMantlePlaceExportTransition StartImport();

	static FMantlePlaceExportTransition ReportProgress(int32 Percent);

	static FMantlePlaceExportTransition Imported();

	static FMantlePlaceExportTransition Cancelled();

	static FMantlePlaceExportTransition Failed(const FString& Reason, const TOptional<FString>& Message);

	static FMantlePlaceExportTransition UnsupportedVersion(const FString& Message);
};

struct MANTLEPLACERUNTIME_API FMantlePlaceExportLifecycle
{
	static const TCHAR* ReasonPattern();

	static const TArray<FString>& WebOnlyReasons();

	static FString Check(EMantlePlaceExportStatus From, const FMantlePlaceExportTransition& Transition);

	static FString BuildBody(const FString& ConnectionId, const FMantlePlaceExportTransition& Transition);
};

class MANTLEPLACERUNTIME_API FMantlePlaceImportProgressPacer
{
public:
	static constexpr int64 IntervalMs = 2000;

	explicit FMantlePlaceImportProgressPacer(TFunction<int64()> InNow);

	int32 Start();

	bool TryNext(int32 Percent, int32& OutToSend);

private:
	TFunction<int64()> Now;

	int64 LastSent = 0;

	int32 LastPercent = -1;
};

struct MANTLEPLACERUNTIME_API FMantlePlaceBundleReadiness
{
	static bool IsReady(const FString& Status, const FString& ProcessingPhase);

	static bool IsReadyRow(const FString& RowJson);
};

struct MANTLEPLACERUNTIME_API FMantlePlaceExportBundles
{
	static bool CanRead(const FString& ManifestVersion);

	static TOptional<FMantlePlaceExportTransition> RefuseUnreadable(const FString& ManifestVersion);
};

// Copyright 2026 Mantle Place LLC. Licensed under the Apache License, Version 2.0.

#pragma once

#include "CoreMinimal.h"
#include "MantlePlaceExportLifecycleLogic.h"

struct MANTLEPLACERUNTIME_API FMantlePlaceExportReasons
{
	static const TCHAR* UnsupportedVersion();
	static const TCHAR* BundleNotInVault();
	static const TCHAR* BundleUnavailable();
	static const TCHAR* DownloadFailed();
	static const TCHAR* NoDocument();
	static const TCHAR* NotABundle();
	static const TCHAR* IntegrityFailed();
	static const TCHAR* NothingToImport();
	static const TCHAR* WindowFailed();
	static const TCHAR* ImportFailed();
	static const TCHAR* ImportCancelled();
	static const TCHAR* ExportLost();

	static TArray<FString> All();
};

enum class EMantlePlaceOrderReadiness : uint8
{
	Building,
	Ready,
	Unavailable
};

struct MANTLEPLACERUNTIME_API FMantlePlaceOrderRows
{
	static const TArray<FString>& UnavailableStatuses();

	static FString IdOf(const FString& RowJson);

	static EMantlePlaceOrderReadiness Classify(const FString& RowJson);
};

enum class EMantlePlaceExportFetchKind : uint8
{
	Ready,
	StillBuilding,
	Unreadable,
	Failed
};

struct MANTLEPLACERUNTIME_API FMantlePlaceExportFetchResult
{
	EMantlePlaceExportFetchKind Kind = EMantlePlaceExportFetchKind::Failed;

	FString ZipPath;

	FString ManifestVersion;

	FString Reason;

	FString Message;

	static FMantlePlaceExportFetchResult MakeReady(const FString& ZipPath, const FString& ManifestVersion);

	static FMantlePlaceExportFetchResult MakeStillBuilding(const FString& Message);

	static FMantlePlaceExportFetchResult MakeUnreadable(const FString& ManifestVersion);

	static FMantlePlaceExportFetchResult MakeFailed(const FString& Reason, const FString& Message);
};

enum class EMantlePlaceImportEnding : uint8
{
	Imported,
	Failed,
	CancelledWhileRunning,
	DismissedBeforeStart
};

struct MANTLEPLACERUNTIME_API FMantlePlaceImportEndings
{
	static EMantlePlaceImportEnding Of(bool bFailed, bool bBegun, bool bWasCancelled);
};

enum class EMantlePlaceExportAdvanceOutcome : uint8
{
	Ok,
	WebMovedFirst,
	RetryLater,
	RateLimited,
	Rejected,
	RefusedLocally,
	SignInNeeded
};

struct MANTLEPLACERUNTIME_API FMantlePlaceExportAdvanceAnswer
{
	EMantlePlaceExportAdvanceOutcome Outcome = EMantlePlaceExportAdvanceOutcome::Ok;

	TOptional<FMantlePlaceHostExport> Updated;

	FString Message;

	int32 RetryAfterMs = 0;

	static FMantlePlaceExportAdvanceAnswer MakeOk(const FMantlePlaceHostExport& Updated);
};

enum class EMantlePlaceExportActionKind : uint8
{
	Advance,
	FetchBundle,
	WatchOrder,
	StopWatchingOrder,
	OpenImport,
	CloseImport,
	Note
};

struct MANTLEPLACERUNTIME_API FMantlePlaceExportAction
{
	EMantlePlaceExportActionKind Kind = EMantlePlaceExportActionKind::Note;

	FMantlePlaceHostExport Export;

	FMantlePlaceExportTransition Transition;

	int64 DelayMs = 0;

	FString OrderId;

	FString ZipPath;

	FString ExportId;

	FString Line;
};

enum class EMantlePlaceExportStage : uint8
{
	Queued,
	Fetching,
	Building,
	ReadyToOpen,
	Opening,
	AwaitingOptions,
	Importing,
	Ending
};

class MANTLEPLACERUNTIME_API FMantlePlaceExportDesk
{
public:
	static constexpr int32 MaxAttempts = 4;

	static constexpr int64 RetryDelayMs = 2000;

	FMantlePlaceExportDesk(const FString& InConnectionId, TFunction<int64()> InNowMs);

	TArray<FString> InHand() const;

	TOptional<EMantlePlaceExportStage> StageOf(const FString& ExportId) const;

	TOptional<FString> WatchedOrder() const;

	TArray<FMantlePlaceExportAction> Seen(const FMantlePlaceHostExport& Row);

	TArray<FMantlePlaceExportAction> Answered(const FString& ExportId, const FMantlePlaceExportAdvanceAnswer& Answer);

	TArray<FMantlePlaceExportAction> FetchBuilding(const FString& ExportId);

	TArray<FMantlePlaceExportAction> FetchEnded(const FString& ExportId, const FMantlePlaceExportFetchResult& Result);

	TArray<FMantlePlaceExportAction> OrderChanged(const FString& RowJson);

	TArray<FMantlePlaceExportAction> ImportOpened(const FString& ExportId);

	TArray<FMantlePlaceExportAction> ImportBusy(const FString& ExportId);

	TArray<FMantlePlaceExportAction> ImportRefused(const FString& ExportId, const FString& Reason, const FString& Message);

	TArray<FMantlePlaceExportAction> TurnFree();

	TArray<FMantlePlaceExportAction> ImportBegan(const FString& ExportId);

	TArray<FMantlePlaceExportAction> ImportProgress(const FString& ExportId, int32 Percent);

	TArray<FMantlePlaceExportAction> ImportEnded(const FString& ExportId, EMantlePlaceImportEnding Ending, const FString& Message);

	void Reset();

private:
	struct FTicket
	{
		FMantlePlaceHostExport Export;

		FMantlePlaceImportProgressPacer Pacer;

		EMantlePlaceExportStage Stage = EMantlePlaceExportStage::Queued;

		TArray<FMantlePlaceExportTransition> Outbox;

		bool bInFlight = false;

		int32 Attempts = 0;

		bool bFetchRunning = false;

		FString ZipPath;

		FTicket(const FMantlePlaceHostExport& InExport, TFunction<int64()> InNow)
			: Export(InExport)
			, Pacer(MoveTemp(InNow))
		{
		}
	};

	TSharedPtr<FTicket> Find(const FString& ExportId) const;

	TSharedPtr<FTicket> Head() const;

	void StartHead(TArray<FMantlePlaceExportAction>& Actions);

	void Wait(const TSharedPtr<FTicket>& Ticket, TArray<FMantlePlaceExportAction>& Actions);

	void Fail(const TSharedPtr<FTicket>& Ticket, const FMantlePlaceExportTransition& Failure, TArray<FMantlePlaceExportAction>& Actions);

	void EndQuietly(const TSharedPtr<FTicket>& Ticket, TArray<FMantlePlaceExportAction>& Actions);

	void GiveUp(const TSharedPtr<FTicket>& Ticket, const FString& Why, TArray<FMantlePlaceExportAction>& Actions);

	void Remove(const TSharedPtr<FTicket>& Ticket, TArray<FMantlePlaceExportAction>& Actions);

	void StopWatching(const TSharedPtr<FTicket>& Ticket, TArray<FMantlePlaceExportAction>& Actions);

	static void Enqueue(const TSharedPtr<FTicket>& Ticket, const FMantlePlaceExportTransition& Transition, TArray<FMantlePlaceExportAction>& Actions);

	static void Pump(const TSharedPtr<FTicket>& Ticket, TArray<FMantlePlaceExportAction>& Actions);

	static void Note(TArray<FMantlePlaceExportAction>& Actions, const FString& Line);

	FString ConnectionId;

	TFunction<int64()> NowMs;

	TArray<TSharedPtr<FTicket>> Tickets;

	TSet<FString> Finished;

	TOptional<FString> Watching;
};

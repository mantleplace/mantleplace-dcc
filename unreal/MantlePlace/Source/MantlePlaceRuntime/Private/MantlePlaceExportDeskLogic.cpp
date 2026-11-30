// Copyright 2026 Mantle Place LLC. Licensed under the Apache License, Version 2.0.

#include "MantlePlaceExportDeskLogic.h"

#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	using EStatus = EMantlePlaceExportStatus;
	using EStage = EMantlePlaceExportStage;
	using EKind = EMantlePlaceExportActionKind;
	using FAction = FMantlePlaceExportAction;
	using FActions = TArray<FMantlePlaceExportAction>;
	using FTransitions = FMantlePlaceExportTransitions;

	FString Describe(const FMantlePlaceExportTransition& Transition)
	{
		const FString Wire = FMantlePlaceExportStatuses::ToWire(Transition.Status);
		return Transition.Progress.IsSet() ? FString::Printf(TEXT("%s %d%%"), *Wire, Transition.Progress.GetValue()) : Wire;
	}

	bool IsProgressReport(const FMantlePlaceExportTransition& Transition)
	{
		return Transition.Status == EStatus::Importing && Transition.Progress.IsSet();
	}
}

const TCHAR* FMantlePlaceExportReasons::UnsupportedVersion()
{
	return FMantlePlaceExportTransitions::UnsupportedVersionReason();
}

const TCHAR* FMantlePlaceExportReasons::BundleNotInVault()
{
	return TEXT("bundle_not_in_vault");
}

const TCHAR* FMantlePlaceExportReasons::BundleUnavailable()
{
	return TEXT("bundle_unavailable");
}

const TCHAR* FMantlePlaceExportReasons::DownloadFailed()
{
	return TEXT("download_failed");
}

const TCHAR* FMantlePlaceExportReasons::NoDocument()
{
	return TEXT("no_document");
}

const TCHAR* FMantlePlaceExportReasons::NotABundle()
{
	return TEXT("not_a_bundle");
}

const TCHAR* FMantlePlaceExportReasons::IntegrityFailed()
{
	return TEXT("integrity_failed");
}

const TCHAR* FMantlePlaceExportReasons::NothingToImport()
{
	return TEXT("nothing_to_import");
}

const TCHAR* FMantlePlaceExportReasons::WindowFailed()
{
	return TEXT("window_failed");
}

const TCHAR* FMantlePlaceExportReasons::ImportFailed()
{
	return TEXT("import_failed");
}

const TCHAR* FMantlePlaceExportReasons::ImportCancelled()
{
	return TEXT("import_cancelled");
}

const TCHAR* FMantlePlaceExportReasons::ExportLost()
{
	return TEXT("export_lost");
}

TArray<FString> FMantlePlaceExportReasons::All()
{
	return {
		UnsupportedVersion(),
		BundleNotInVault(),
		BundleUnavailable(),
		DownloadFailed(),
		NoDocument(),
		NotABundle(),
		IntegrityFailed(),
		NothingToImport(),
		WindowFailed(),
		ImportFailed(),
		ImportCancelled(),
		ExportLost()};
}

const TArray<FString>& FMantlePlaceOrderRows::UnavailableStatuses()
{
	static const TArray<FString> Statuses = {
		TEXT("refunded"), TEXT("failed"), TEXT("expired"), TEXT("deleted"), TEXT("withheld"), TEXT("cancelled")};
	return Statuses;
}

FString FMantlePlaceOrderRows::IdOf(const FString& RowJson)
{
	TSharedPtr<FJsonObject> Row;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(RowJson);
	FString Id;
	if (FJsonSerializer::Deserialize(Reader, Row) && Row.IsValid())
	{
		Row->TryGetStringField(TEXT("id"), Id);
	}
	return Id;
}

EMantlePlaceOrderReadiness FMantlePlaceOrderRows::Classify(const FString& RowJson)
{
	if (FMantlePlaceBundleReadiness::IsReadyRow(RowJson))
	{
		return EMantlePlaceOrderReadiness::Ready;
	}

	TSharedPtr<FJsonObject> Row;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(RowJson);
	FString Status;
	if (FJsonSerializer::Deserialize(Reader, Row) && Row.IsValid())
	{
		Row->TryGetStringField(TEXT("status"), Status);
	}
	return UnavailableStatuses().Contains(Status) ? EMantlePlaceOrderReadiness::Unavailable : EMantlePlaceOrderReadiness::Building;
}

FMantlePlaceExportFetchResult FMantlePlaceExportFetchResult::MakeReady(const FString& InZipPath, const FString& InManifestVersion)
{
	FMantlePlaceExportFetchResult Result;
	Result.Kind = EMantlePlaceExportFetchKind::Ready;
	Result.ZipPath = InZipPath;
	Result.ManifestVersion = InManifestVersion;
	return Result;
}

FMantlePlaceExportFetchResult FMantlePlaceExportFetchResult::MakeStillBuilding(const FString& InMessage)
{
	FMantlePlaceExportFetchResult Result;
	Result.Kind = EMantlePlaceExportFetchKind::StillBuilding;
	Result.Message = InMessage;
	return Result;
}

FMantlePlaceExportFetchResult FMantlePlaceExportFetchResult::MakeUnreadable(const FString& InManifestVersion)
{
	FMantlePlaceExportFetchResult Result;
	Result.Kind = EMantlePlaceExportFetchKind::Unreadable;
	Result.ManifestVersion = InManifestVersion;
	return Result;
}

FMantlePlaceExportFetchResult FMantlePlaceExportFetchResult::MakeFailed(const FString& InReason, const FString& InMessage)
{
	FMantlePlaceExportFetchResult Result;
	Result.Kind = EMantlePlaceExportFetchKind::Failed;
	Result.Reason = InReason;
	Result.Message = InMessage;
	return Result;
}

EMantlePlaceImportEnding FMantlePlaceImportEndings::Of(bool bFailed, bool bBegun, bool bWasCancelled)
{
	return bFailed ? EMantlePlaceImportEnding::Failed
		: !bBegun ? EMantlePlaceImportEnding::DismissedBeforeStart
		: bWasCancelled ? EMantlePlaceImportEnding::CancelledWhileRunning
		: EMantlePlaceImportEnding::Imported;
}

FMantlePlaceExportAdvanceAnswer FMantlePlaceExportAdvanceAnswer::MakeOk(const FMantlePlaceHostExport& InUpdated)
{
	FMantlePlaceExportAdvanceAnswer Answer;
	Answer.Outcome = EMantlePlaceExportAdvanceOutcome::Ok;
	Answer.Updated = InUpdated;
	return Answer;
}

FMantlePlaceExportDesk::FMantlePlaceExportDesk(const FString& InConnectionId, TFunction<int64()> InNowMs)
	: ConnectionId(InConnectionId)
	, NowMs(MoveTemp(InNowMs))
{
	check(!ConnectionId.IsEmpty());
}

TArray<FString> FMantlePlaceExportDesk::InHand() const
{
	TArray<FString> Ids;
	for (const TSharedPtr<FTicket>& Ticket : Tickets)
	{
		Ids.Add(Ticket->Export.Id);
	}
	return Ids;
}

TOptional<EMantlePlaceExportStage> FMantlePlaceExportDesk::StageOf(const FString& ExportId) const
{
	const TSharedPtr<FTicket> Ticket = Find(ExportId);
	return Ticket.IsValid() ? TOptional<EStage>(Ticket->Stage) : TOptional<EStage>();
}

TOptional<FString> FMantlePlaceExportDesk::WatchedOrder() const
{
	return Watching;
}

TArray<FMantlePlaceExportAction> FMantlePlaceExportDesk::Seen(const FMantlePlaceHostExport& Row)
{
	if (!Row.IsFor(ConnectionId) || Finished.Contains(Row.Id))
	{
		return {};
	}

	FActions Actions;
	if (const TSharedPtr<FTicket> Held = Find(Row.Id))
	{
		if ((Row.Status == EStatus::Cancelled || Row.Status == EStatus::Failed) && Held->Stage != EStage::Ending)
		{
			Note(Actions, FString::Printf(TEXT("Export %s: the web %s it, so Unreal stops work on it."), *Row.Id, FMantlePlaceExportStatuses::ToWire(Row.Status)));
			EndQuietly(Held, Actions);
		}
		return Actions;
	}

	if (FMantlePlaceExportStatuses::IsTerminal(Row.Status))
	{
		Finished.Add(Row.Id);
		return {};
	}

	const TSharedPtr<FTicket> Ticket = MakeShared<FTicket>(Row, NowMs);
	Tickets.Add(Ticket);

	switch (Row.Status)
	{
	case EStatus::Sent:
		Note(Actions, FString::Printf(TEXT("Export %s received, for order %s."), *Row.Id, *Row.OrderId));
		Enqueue(Ticket, FTransitions::Received(), Actions);
		break;

	case EStatus::Received:
	case EStatus::WaitingForBundle:
		Note(Actions, FString::Printf(TEXT("Export %s picked up again at %s."), *Row.Id, FMantlePlaceExportStatuses::ToWire(Row.Status)));
		break;

	default:
		Note(Actions, FString::Printf(TEXT("Export %s was at %s with no window open for it here."), *Row.Id, FMantlePlaceExportStatuses::ToWire(Row.Status)));
		Fail(
			Ticket,
			FTransitions::Failed(
				FMantlePlaceExportReasons::ExportLost(),
				TOptional<FString>(TEXT("Unreal lost track of this export while its import window was open (the plugin was signed out, or its connection was rebuilt). Send it again."))),
			Actions);
		return Actions;
	}

	StartHead(Actions);
	return Actions;
}

TArray<FMantlePlaceExportAction> FMantlePlaceExportDesk::Answered(const FString& ExportId, const FMantlePlaceExportAdvanceAnswer& Answer)
{
	const TSharedPtr<FTicket> Ticket = Find(ExportId);
	if (!Ticket.IsValid() || !Ticket->bInFlight)
	{
		return {};
	}

	FActions Actions;
	Ticket->bInFlight = false;
	const FMantlePlaceExportTransition Sent = Ticket->Outbox[0];

	switch (Answer.Outcome)
	{
	case EMantlePlaceExportAdvanceOutcome::Ok:
		Ticket->Outbox.RemoveAt(0);
		Ticket->Attempts = 0;
		if (Answer.Updated.IsSet())
		{
			Ticket->Export = Answer.Updated.GetValue();
		}
		if (FMantlePlaceExportStatuses::IsTerminal(Ticket->Export.Status))
		{
			Remove(Ticket, Actions);
			StartHead(Actions);
			return Actions;
		}
		Pump(Ticket, Actions);
		StartHead(Actions);
		return Actions;

	case EMantlePlaceExportAdvanceOutcome::WebMovedFirst:
		Note(Actions, FString::Printf(TEXT("Export %s: the web moved it before '%s' landed, so Unreal stops work on it."), *ExportId, *Describe(Sent)));
		EndQuietly(Ticket, Actions);
		return Actions;

	case EMantlePlaceExportAdvanceOutcome::RetryLater:
	case EMantlePlaceExportAdvanceOutcome::RateLimited:
		Ticket->Attempts++;
		if (Ticket->Attempts < MaxAttempts)
		{
			FAction Again;
			Again.Kind = EKind::Advance;
			Again.Export = Ticket->Export;
			Again.Transition = Sent;
			Again.DelayMs = Answer.Outcome == EMantlePlaceExportAdvanceOutcome::RateLimited
				? static_cast<int64>(FMath::Max(Answer.RetryAfterMs, 0))
				: RetryDelayMs * Ticket->Attempts;
			Ticket->bInFlight = true;
			Actions.Add(Again);
			return Actions;
		}
		GiveUp(Ticket, FString::Printf(TEXT("'%s' was not taken after %d tries: %s"), *Describe(Sent), MaxAttempts, *Answer.Message), Actions);
		return Actions;

	default:
		GiveUp(Ticket, FString::Printf(TEXT("'%s' was refused: %s"), *Describe(Sent), *Answer.Message), Actions);
		return Actions;
	}
}

TArray<FMantlePlaceExportAction> FMantlePlaceExportDesk::FetchBuilding(const FString& ExportId)
{
	const TSharedPtr<FTicket> Ticket = Find(ExportId);
	if (!Ticket.IsValid() || Ticket->Stage != EStage::Fetching)
	{
		return {};
	}

	FActions Actions;
	Wait(Ticket, Actions);
	return Actions;
}

TArray<FMantlePlaceExportAction> FMantlePlaceExportDesk::FetchEnded(const FString& ExportId, const FMantlePlaceExportFetchResult& Result)
{
	const TSharedPtr<FTicket> Ticket = Find(ExportId);
	if (!Ticket.IsValid() || (Ticket->Stage != EStage::Fetching && Ticket->Stage != EStage::Building))
	{
		return {};
	}

	FActions Actions;
	Ticket->bFetchRunning = false;

	const bool bUnreadable = Result.Kind == EMantlePlaceExportFetchKind::Unreadable
		|| (Result.Kind == EMantlePlaceExportFetchKind::Ready && !FMantlePlaceExportBundles::CanRead(Result.ManifestVersion));

	if (bUnreadable)
	{
		const TOptional<FMantlePlaceExportTransition> Refusal = FMantlePlaceExportBundles::RefuseUnreadable(Result.ManifestVersion);
		Fail(
			Ticket,
			Refusal.IsSet() ? Refusal.GetValue()
				: FTransitions::UnsupportedVersion(TEXT("This bundle's manifest version is outside what this plugin reads.")),
			Actions);
		return Actions;
	}

	switch (Result.Kind)
	{
	case EMantlePlaceExportFetchKind::Ready:
	{
		StopWatching(Ticket, Actions);
		Ticket->ZipPath = Result.ZipPath;
		Ticket->Stage = EStage::Opening;
		FAction Open;
		Open.Kind = EKind::OpenImport;
		Open.Export = Ticket->Export;
		Open.ZipPath = Result.ZipPath;
		Actions.Add(Open);
		break;
	}

	case EMantlePlaceExportFetchKind::StillBuilding:
		Note(Actions, FString::Printf(TEXT("Export %s: %s Waiting for the order to say the bundle is ready."), *ExportId, *Result.Message));
		Wait(Ticket, Actions);
		break;

	default:
		Fail(Ticket, FTransitions::Failed(Result.Reason, TOptional<FString>(Result.Message)), Actions);
		break;
	}

	return Actions;
}

TArray<FMantlePlaceExportAction> FMantlePlaceExportDesk::OrderChanged(const FString& RowJson)
{
	const FString OrderId = FMantlePlaceOrderRows::IdOf(RowJson);
	const TSharedPtr<FTicket> Ticket = Head();
	if (!Ticket.IsValid() || Ticket->Stage != EStage::Building || Ticket->Export.OrderId != OrderId)
	{
		return {};
	}

	FActions Actions;
	switch (FMantlePlaceOrderRows::Classify(RowJson))
	{
	case EMantlePlaceOrderReadiness::Ready:
		if (!Ticket->bFetchRunning)
		{
			Note(Actions, FString::Printf(TEXT("Export %s: the order says its bundle is ready."), *Ticket->Export.Id));
			Ticket->Stage = EStage::Fetching;
			Ticket->bFetchRunning = true;
			FAction Fetch;
			Fetch.Kind = EKind::FetchBundle;
			Fetch.Export = Ticket->Export;
			Actions.Add(Fetch);
		}
		break;

	case EMantlePlaceOrderReadiness::Unavailable:
		Fail(
			Ticket,
			FTransitions::Failed(
				FMantlePlaceExportReasons::BundleUnavailable(),
				TOptional<FString>(TEXT("This bundle is no longer available in your vault, so Unreal cannot import it."))),
			Actions);
		break;

	default:
		break;
	}
	return Actions;
}

TArray<FMantlePlaceExportAction> FMantlePlaceExportDesk::ImportOpened(const FString& ExportId)
{
	const TSharedPtr<FTicket> Ticket = Find(ExportId);
	if (!Ticket.IsValid() || Ticket->Stage != EStage::Opening)
	{
		return {};
	}

	FActions Actions;
	Ticket->Stage = EStage::AwaitingOptions;
	Enqueue(Ticket, FTransitions::AwaitingOptions(), Actions);
	return Actions;
}

TArray<FMantlePlaceExportAction> FMantlePlaceExportDesk::ImportBusy(const FString& ExportId)
{
	const TSharedPtr<FTicket> Ticket = Find(ExportId);
	if (!Ticket.IsValid() || Ticket->Stage != EStage::Opening)
	{
		return {};
	}

	Ticket->Stage = EStage::ReadyToOpen;
	FActions Actions;
	Note(Actions, FString::Printf(TEXT("Export %s: another import is open in Unreal, so this one waits its turn."), *ExportId));
	return Actions;
}

TArray<FMantlePlaceExportAction> FMantlePlaceExportDesk::ImportRefused(
	const FString& ExportId, const FString& Reason, const FString& Message)
{
	const TSharedPtr<FTicket> Ticket = Find(ExportId);
	if (!Ticket.IsValid() || Ticket->Stage != EStage::Opening)
	{
		return {};
	}

	FActions Actions;
	Fail(Ticket, FTransitions::Failed(Reason, TOptional<FString>(Message)), Actions);
	return Actions;
}

TArray<FMantlePlaceExportAction> FMantlePlaceExportDesk::TurnFree()
{
	const TSharedPtr<FTicket> Ticket = Head();
	if (!Ticket.IsValid() || Ticket->Stage != EStage::ReadyToOpen)
	{
		return {};
	}

	Ticket->Stage = EStage::Opening;
	FAction Open;
	Open.Kind = EKind::OpenImport;
	Open.Export = Ticket->Export;
	Open.ZipPath = Ticket->ZipPath;
	return {Open};
}

TArray<FMantlePlaceExportAction> FMantlePlaceExportDesk::ImportBegan(const FString& ExportId)
{
	const TSharedPtr<FTicket> Ticket = Find(ExportId);
	if (!Ticket.IsValid() || Ticket->Stage != EStage::AwaitingOptions)
	{
		return {};
	}

	FActions Actions;
	Ticket->Stage = EStage::Importing;
	Ticket->Pacer.Start();
	Enqueue(Ticket, FTransitions::StartImport(), Actions);
	return Actions;
}

TArray<FMantlePlaceExportAction> FMantlePlaceExportDesk::ImportProgress(const FString& ExportId, int32 Percent)
{
	const TSharedPtr<FTicket> Ticket = Find(ExportId);
	int32 ToSend = 0;
	if (!Ticket.IsValid() || Ticket->Stage != EStage::Importing || !Ticket->Pacer.TryNext(Percent, ToSend))
	{
		return {};
	}

	FActions Actions;
	const FMantlePlaceExportTransition Report = FTransitions::ReportProgress(ToSend);
	const int32 Last = Ticket->Outbox.Num() - 1;
	const bool bQueuedBehind = Last >= (Ticket->bInFlight ? 1 : 0);
	if (bQueuedBehind && IsProgressReport(Ticket->Outbox[Last]))
	{
		Ticket->Outbox[Last] = Report;
		return Actions;
	}

	Enqueue(Ticket, Report, Actions);
	return Actions;
}

TArray<FMantlePlaceExportAction> FMantlePlaceExportDesk::ImportEnded(
	const FString& ExportId, EMantlePlaceImportEnding Ending, const FString& Message)
{
	const TSharedPtr<FTicket> Ticket = Find(ExportId);
	if (!Ticket.IsValid()
		|| (Ticket->Stage != EStage::AwaitingOptions && Ticket->Stage != EStage::Importing && Ticket->Stage != EStage::Opening))
	{
		return {};
	}

	const bool bBlank = Message.TrimStartAndEnd().IsEmpty();
	FMantlePlaceExportTransition Last;
	switch (Ending)
	{
	case EMantlePlaceImportEnding::Imported:
		Last = FTransitions::Imported();
		break;

	case EMantlePlaceImportEnding::DismissedBeforeStart:
		Last = FTransitions::Cancelled();
		break;

	case EMantlePlaceImportEnding::CancelledWhileRunning:
		Last = FTransitions::Failed(
			FMantlePlaceExportReasons::ImportCancelled(),
			TOptional<FString>(bBlank ? FString(TEXT("The import was cancelled in Unreal. What it committed before the cancel stays in the project.")) : Message));
		break;

	default:
		Last = FTransitions::Failed(
			FMantlePlaceExportReasons::ImportFailed(),
			TOptional<FString>(bBlank ? FString(TEXT("The import failed in Unreal.")) : Message));
		break;
	}

	FActions Actions;
	Ticket->Stage = EStage::Ending;
	Enqueue(Ticket, Last, Actions);
	StartHead(Actions);
	return Actions;
}

void FMantlePlaceExportDesk::Reset()
{
	Tickets.Reset();
	Watching.Reset();
}

TSharedPtr<FMantlePlaceExportDesk::FTicket> FMantlePlaceExportDesk::Find(const FString& ExportId) const
{
	for (const TSharedPtr<FTicket>& Ticket : Tickets)
	{
		if (Ticket->Export.Id == ExportId)
		{
			return Ticket;
		}
	}
	return nullptr;
}

TSharedPtr<FMantlePlaceExportDesk::FTicket> FMantlePlaceExportDesk::Head() const
{
	for (const TSharedPtr<FTicket>& Ticket : Tickets)
	{
		if (Ticket->Stage != EStage::Ending)
		{
			return Ticket;
		}
	}
	return nullptr;
}

void FMantlePlaceExportDesk::StartHead(FActions& Actions)
{
	const TSharedPtr<FTicket> Ticket = Head();
	if (Ticket.IsValid() && Ticket->Stage == EStage::Queued && Ticket->Export.Status != EStatus::Sent)
	{
		Ticket->Stage = EStage::Fetching;
		Ticket->bFetchRunning = true;
		FAction Fetch;
		Fetch.Kind = EKind::FetchBundle;
		Fetch.Export = Ticket->Export;
		Actions.Add(Fetch);
	}
}

void FMantlePlaceExportDesk::Wait(const TSharedPtr<FTicket>& Ticket, FActions& Actions)
{
	Ticket->Stage = EStage::Building;
	const bool bWaitingQueued = Ticket->Outbox.ContainsByPredicate(
		[](const FMantlePlaceExportTransition& Queued) { return Queued.Status == EStatus::WaitingForBundle; });
	if (Ticket->Export.Status == EStatus::Received && !bWaitingQueued)
	{
		Enqueue(Ticket, FTransitions::WaitingForBundle(), Actions);
	}

	if (!Watching.IsSet() || Watching.GetValue() != Ticket->Export.OrderId)
	{
		Watching = Ticket->Export.OrderId;
		FAction Watch;
		Watch.Kind = EKind::WatchOrder;
		Watch.OrderId = Ticket->Export.OrderId;
		Actions.Add(Watch);
	}
}

void FMantlePlaceExportDesk::Fail(const TSharedPtr<FTicket>& Ticket, const FMantlePlaceExportTransition& Failure, FActions& Actions)
{
	Note(Actions, FString::Printf(TEXT("Export %s failed (%s): %s"), *Ticket->Export.Id, *Failure.Reason.Get(FString()), *Failure.Message.Get(FString())));
	StopWatching(Ticket, Actions);
	Ticket->Stage = EStage::Ending;
	Ticket->bFetchRunning = false;
	Enqueue(Ticket, Failure, Actions);
	StartHead(Actions);
}

void FMantlePlaceExportDesk::EndQuietly(const TSharedPtr<FTicket>& Ticket, FActions& Actions)
{
	if (Ticket->Stage == EStage::Opening || Ticket->Stage == EStage::AwaitingOptions)
	{
		FAction Close;
		Close.Kind = EKind::CloseImport;
		Close.ExportId = Ticket->Export.Id;
		Actions.Add(Close);
	}

	Remove(Ticket, Actions);
	StartHead(Actions);
}

void FMantlePlaceExportDesk::GiveUp(const TSharedPtr<FTicket>& Ticket, const FString& Why, FActions& Actions)
{
	Note(Actions, FString::Printf(TEXT("Export %s given up: %s"), *Ticket->Export.Id, *Why));
	Remove(Ticket, Actions);
	StartHead(Actions);
}

void FMantlePlaceExportDesk::Remove(const TSharedPtr<FTicket>& Ticket, FActions& Actions)
{
	StopWatching(Ticket, Actions);
	Tickets.Remove(Ticket);
	Finished.Add(Ticket->Export.Id);
}

void FMantlePlaceExportDesk::StopWatching(const TSharedPtr<FTicket>& Ticket, FActions& Actions)
{
	if (Watching.IsSet() && Watching.GetValue() == Ticket->Export.OrderId)
	{
		Watching.Reset();
		FAction Stop;
		Stop.Kind = EKind::StopWatchingOrder;
		Actions.Add(Stop);
	}
}

void FMantlePlaceExportDesk::Enqueue(const TSharedPtr<FTicket>& Ticket, const FMantlePlaceExportTransition& Transition, FActions& Actions)
{
	Ticket->Outbox.Add(Transition);
	Pump(Ticket, Actions);
}

void FMantlePlaceExportDesk::Pump(const TSharedPtr<FTicket>& Ticket, FActions& Actions)
{
	if (Ticket->bInFlight || Ticket->Outbox.Num() == 0)
	{
		return;
	}

	Ticket->bInFlight = true;
	FAction Advance;
	Advance.Kind = EKind::Advance;
	Advance.Export = Ticket->Export;
	Advance.Transition = Ticket->Outbox[0];
	Actions.Add(Advance);
}

void FMantlePlaceExportDesk::Note(FActions& Actions, const FString& Line)
{
	FAction Entry;
	Entry.Kind = EKind::Note;
	Entry.Line = Line;
	Actions.Add(Entry);
}

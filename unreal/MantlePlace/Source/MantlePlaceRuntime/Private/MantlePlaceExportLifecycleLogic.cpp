// Copyright 2026 Mantle Place LLC. Licensed under the Apache License, Version 2.0.

#include "MantlePlaceExportLifecycleLogic.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "MantlePlaceConnectedHostLogic.h"
#include "MantlePlaceVaultTypes.h"
#include "Policies/CondensedJsonPrintPolicy.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace
{
	using EStatus = EMantlePlaceExportStatus;
	using FTransition = FMantlePlaceExportTransition;

	bool ParseObject(const FString& Text, TSharedPtr<FJsonObject>& OutObject)
	{
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
		return FJsonSerializer::Deserialize(Reader, OutObject) && OutObject.IsValid();
	}

	FString Str(const TSharedPtr<FJsonObject>& Object, const TCHAR* Name)
	{
		FString Value;
		if (Object.IsValid())
		{
			Object->TryGetStringField(Name, Value);
		}
		return Value;
	}

	FString Either(const TSharedPtr<FJsonObject>& Root, const TCHAR* Camel, const TCHAR* Snake)
	{
		const FString Value = Str(Root, Camel);
		return Value.IsEmpty() ? Str(Root, Snake) : Value;
	}

	TOptional<FString> Optional(const FString& Value)
	{
		return Value.IsEmpty() ? TOptional<FString>() : TOptional<FString>(Value);
	}

	TOptional<FString> OptionalEither(
		const TSharedPtr<FJsonObject>& Root, const TSharedPtr<FJsonObject>& Target, const TCHAR* Nested, const TCHAR* Flat)
	{
		const FString Value = Str(Target, Nested);
		return Optional(Value.IsEmpty() ? Str(Root, Flat) : Value);
	}

	TOptional<int32> OptionalInt(const TSharedPtr<FJsonObject>& Root, const TCHAR* Name)
	{
		double Value = 0.0;
		if (Root->TryGetNumberField(Name, Value))
		{
			return TOptional<int32>(static_cast<int32>(Value));
		}
		return TOptional<int32>();
	}

	FString TryRead(const TSharedPtr<FJsonObject>& Root, FMantlePlaceHostExport& OutExport)
	{
		if (!Root.IsValid())
		{
			return TEXT("The export was not an object.");
		}

		const FString Id = Either(Root, TEXT("id"), TEXT("id"));
		if (Id.IsEmpty())
		{
			return TEXT("The export named no id.");
		}

		const FString WireStatus = Either(Root, TEXT("status"), TEXT("status"));
		EStatus Status;
		if (!FMantlePlaceExportStatuses::TryParse(WireStatus, Status))
		{
			return FString::Printf(TEXT("The export status '%s' is not one this plugin protocol defines."), *WireStatus);
		}

		const TSharedPtr<FJsonObject>* Found = nullptr;
		TSharedPtr<FJsonObject> Target;
		if (Root->TryGetObjectField(TEXT("target"), Found) && Found)
		{
			Target = *Found;
		}

		FMantlePlaceHostExport Export;
		Export.Id = Id;
		Export.OrderId = Either(Root, TEXT("orderId"), TEXT("order_id"));
		Export.Host = Either(Root, TEXT("host"), TEXT("host"));
		Export.TargetConnectionId = Either(Root, TEXT("targetConnectionId"), TEXT("target_connection_id"));
		Export.TargetDocument = OptionalEither(Root, Target, TEXT("document"), TEXT("target_document"));
		Export.TargetMachine = OptionalEither(Root, Target, TEXT("machine"), TEXT("target_machine"));
		Export.TargetPluginVersion = OptionalEither(Root, Target, TEXT("pluginVersion"), TEXT("target_plugin_version"));
		Export.Status = Status;
		Export.Progress = OptionalInt(Root, TEXT("progress"));
		Export.FailureReason = Optional(Either(Root, TEXT("failureReason"), TEXT("failure_reason")));
		Export.FailureMessage = Optional(Either(Root, TEXT("failureMessage"), TEXT("failure_message")));
		Export.CreatedAt = Either(Root, TEXT("createdAt"), TEXT("created_at"));
		Export.UpdatedAt = Either(Root, TEXT("updatedAt"), TEXT("updated_at"));
		Export.EndedAt = Optional(Either(Root, TEXT("endedAt"), TEXT("ended_at")));
		OutExport = MoveTemp(Export);
		return FString();
	}

	FString FromMessage(EStatus From, const FTransition& Transition, const TArray<EStatus>& Allowed)
	{
		if (Allowed.Contains(From))
		{
			return FString();
		}

		TArray<FString> Names;
		for (const EStatus Status : Allowed)
		{
			Names.Add(FString::Printf(TEXT("'%s'"), FMantlePlaceExportStatuses::ToWire(Status)));
		}
		return FString::Printf(
			TEXT("'%s' cannot follow '%s'; it follows %s."),
			FMantlePlaceExportStatuses::ToWire(Transition.Status),
			FMantlePlaceExportStatuses::ToWire(From),
			*FString::Join(Names, TEXT(" or ")));
	}

	bool IsReasonCode(const FString& Reason)
	{
		if (Reason.Len() < 1 || Reason.Len() > 64)
		{
			return false;
		}
		for (const TCHAR Char : Reason)
		{
			const bool bLower = Char >= TEXT('a') && Char <= TEXT('z');
			const bool bDigit = Char >= TEXT('0') && Char <= TEXT('9');
			if (!bLower && !bDigit && Char != TEXT('_'))
			{
				return false;
			}
		}
		return true;
	}

	FString CheckImporting(EStatus From, const FTransition& Transition)
	{
		if (From == EStatus::AwaitingOptions)
		{
			return FString();
		}
		if (From != EStatus::Importing)
		{
			return FromMessage(From, Transition, {EStatus::AwaitingOptions, EStatus::Importing});
		}
		return Transition.Progress.IsSet() ? FString() : FString(TEXT("An importing report needs a progress from 0 to 100."));
	}

	FString CheckFailed(const FTransition& Transition)
	{
		const FString Reason = Transition.Reason.Get(FString());
		if (Reason.IsEmpty())
		{
			return TEXT("A failure needs a reason code.");
		}
		if (!IsReasonCode(Reason))
		{
			return FString::Printf(TEXT("The reason '%s' is not a code (%s)."), *Reason, FMantlePlaceExportLifecycle::ReasonPattern());
		}
		if (FMantlePlaceExportLifecycle::WebOnlyReasons().Contains(Reason))
		{
			return FString::Printf(TEXT("The reason '%s' belongs to the web; a plugin must not send it."), *Reason);
		}
		if (Transition.Message.IsSet() && Transition.Message.GetValue().Len() > FMantlePlaceExportTransitions::MessageLimit)
		{
			return FString::Printf(TEXT("The message is longer than %d characters."), FMantlePlaceExportTransitions::MessageLimit);
		}
		return FString();
	}
}

const TCHAR* FMantlePlaceExportStatuses::ToWire(EMantlePlaceExportStatus Status)
{
	switch (Status)
	{
	case EStatus::Sent: return TEXT("sent");
	case EStatus::Received: return TEXT("received");
	case EStatus::WaitingForBundle: return TEXT("waiting_for_bundle");
	case EStatus::AwaitingOptions: return TEXT("awaiting_options");
	case EStatus::Importing: return TEXT("importing");
	case EStatus::Imported: return TEXT("imported");
	case EStatus::Failed: return TEXT("failed");
	case EStatus::Cancelled: return TEXT("cancelled");
	}
	return TEXT("");
}

bool FMantlePlaceExportStatuses::TryParse(const FString& Wire, EMantlePlaceExportStatus& OutStatus)
{
	for (const EStatus Candidate : All())
	{
		if (Wire.Equals(ToWire(Candidate), ESearchCase::CaseSensitive))
		{
			OutStatus = Candidate;
			return true;
		}
	}
	return false;
}

bool FMantlePlaceExportStatuses::IsTerminal(EMantlePlaceExportStatus Status)
{
	return Status == EStatus::Imported || Status == EStatus::Failed || Status == EStatus::Cancelled;
}

TArray<EMantlePlaceExportStatus> FMantlePlaceExportStatuses::All()
{
	return {
		EStatus::Sent,
		EStatus::Received,
		EStatus::WaitingForBundle,
		EStatus::AwaitingOptions,
		EStatus::Importing,
		EStatus::Imported,
		EStatus::Failed,
		EStatus::Cancelled};
}

bool FMantlePlaceHostExport::IsFor(const FString& ConnectionId) const
{
	return !ConnectionId.IsEmpty() && TargetConnectionId.Equals(ConnectionId, ESearchCase::CaseSensitive)
		&& Host.Equals(FMantlePlaceConnectedHostLogic::HostId(), ESearchCase::CaseSensitive);
}

bool FMantlePlaceHostExport::operator==(const FMantlePlaceHostExport& Other) const
{
	return Id == Other.Id && OrderId == Other.OrderId && Host == Other.Host && TargetConnectionId == Other.TargetConnectionId
		&& TargetDocument == Other.TargetDocument && TargetMachine == Other.TargetMachine
		&& TargetPluginVersion == Other.TargetPluginVersion && Status == Other.Status && Progress == Other.Progress
		&& FailureReason == Other.FailureReason && FailureMessage == Other.FailureMessage && CreatedAt == Other.CreatedAt
		&& UpdatedAt == Other.UpdatedAt && EndedAt == Other.EndedAt;
}

FString FMantlePlaceHostExports::TryParse(const FString& Json, FMantlePlaceHostExport& OutExport)
{
	TSharedPtr<FJsonObject> Root;
	if (!ParseObject(Json, Root))
	{
		return TEXT("The export was not a JSON object.");
	}
	return TryRead(Root, OutExport);
}

FString FMantlePlaceHostExports::TryParseList(const FString& Body, TArray<FMantlePlaceHostExport>& OutExports)
{
	OutExports.Reset();

	TSharedPtr<FJsonObject> Root;
	if (!ParseObject(Body, Root))
	{
		return TEXT("The export list was not valid JSON.");
	}

	const TArray<TSharedPtr<FJsonValue>>* Rows = nullptr;
	if (!Root->TryGetArrayField(TEXT("exports"), Rows) || !Rows)
	{
		return TEXT("The export list named no exports.");
	}

	for (const TSharedPtr<FJsonValue>& Row : *Rows)
	{
		FMantlePlaceHostExport Export;
		if (Row.IsValid() && Row->Type == EJson::Object && TryRead(Row->AsObject(), Export).IsEmpty())
		{
			OutExports.Add(MoveTemp(Export));
		}
	}
	return FString();
}

TArray<FMantlePlaceHostExport> FMantlePlaceHostExports::ForConnection(
	const TArray<FMantlePlaceHostExport>& Exports, const FString& ConnectionId)
{
	return Exports.FilterByPredicate([&ConnectionId](const FMantlePlaceHostExport& Export) { return Export.IsFor(ConnectionId); });
}

const TCHAR* FMantlePlaceExportTransitions::UnsupportedVersionReason()
{
	return TEXT("unsupported_version");
}

FMantlePlaceExportTransition FMantlePlaceExportTransitions::Received()
{
	return FTransition{EStatus::Received, {}, {}, {}};
}

FMantlePlaceExportTransition FMantlePlaceExportTransitions::WaitingForBundle()
{
	return FTransition{EStatus::WaitingForBundle, {}, {}, {}};
}

FMantlePlaceExportTransition FMantlePlaceExportTransitions::AwaitingOptions()
{
	return FTransition{EStatus::AwaitingOptions, {}, {}, {}};
}

FMantlePlaceExportTransition FMantlePlaceExportTransitions::StartImport()
{
	return FTransition{EStatus::Importing, {}, {}, {}};
}

FMantlePlaceExportTransition FMantlePlaceExportTransitions::ReportProgress(int32 Percent)
{
	return FTransition{EStatus::Importing, TOptional<int32>(Percent), {}, {}};
}

FMantlePlaceExportTransition FMantlePlaceExportTransitions::Imported()
{
	return FTransition{EStatus::Imported, {}, {}, {}};
}

FMantlePlaceExportTransition FMantlePlaceExportTransitions::Cancelled()
{
	return FTransition{EStatus::Cancelled, {}, {}, {}};
}

FMantlePlaceExportTransition FMantlePlaceExportTransitions::Failed(const FString& Reason, const TOptional<FString>& Message)
{
	TOptional<FString> Kept = Message;
	if (Kept.IsSet() && Kept.GetValue().Len() > MessageLimit)
	{
		Kept = Kept.GetValue().Left(MessageLimit);
	}
	return FTransition{EStatus::Failed, {}, TOptional<FString>(Reason), Kept};
}

FMantlePlaceExportTransition FMantlePlaceExportTransitions::UnsupportedVersion(const FString& Message)
{
	return Failed(UnsupportedVersionReason(), TOptional<FString>(Message));
}

const TCHAR* FMantlePlaceExportLifecycle::ReasonPattern()
{
	return TEXT("^[a-z0-9_]{1,64}$");
}

const TArray<FString>& FMantlePlaceExportLifecycle::WebOnlyReasons()
{
	static const TArray<FString> Reasons = {TEXT("not_received"), TEXT("host_disconnected")};
	return Reasons;
}

FString FMantlePlaceExportLifecycle::Check(EMantlePlaceExportStatus From, const FMantlePlaceExportTransition& Transition)
{
	if (FMantlePlaceExportStatuses::IsTerminal(From))
	{
		return FString::Printf(TEXT("The export is already %s; nothing moves it again."), FMantlePlaceExportStatuses::ToWire(From));
	}

	if (Transition.Status == EStatus::Sent)
	{
		return TEXT("A plugin never sends 'sent'; the web creates an export as sent.");
	}

	if (Transition.Progress.IsSet() && (Transition.Progress.GetValue() < 0 || Transition.Progress.GetValue() > 100))
	{
		return FString::Printf(TEXT("Progress %d is outside 0 to 100."), Transition.Progress.GetValue());
	}

	switch (Transition.Status)
	{
	case EStatus::Received: return FromMessage(From, Transition, {EStatus::Sent});
	case EStatus::WaitingForBundle: return FromMessage(From, Transition, {EStatus::Received});
	case EStatus::AwaitingOptions: return FromMessage(From, Transition, {EStatus::Received, EStatus::WaitingForBundle});
	case EStatus::Importing: return CheckImporting(From, Transition);
	case EStatus::Imported: return FromMessage(From, Transition, {EStatus::Importing});
	case EStatus::Cancelled: return FromMessage(From, Transition, {EStatus::AwaitingOptions});
	case EStatus::Failed: return CheckFailed(Transition);
	default: break;
	}
	return FString::Printf(TEXT("Status %s is not one a plugin sends."), FMantlePlaceExportStatuses::ToWire(Transition.Status));
}

FString FMantlePlaceExportLifecycle::BuildBody(const FString& ConnectionId, const FMantlePlaceExportTransition& Transition)
{
	const TSharedRef<FJsonObject> Body = MakeShared<FJsonObject>();
	Body->SetStringField(TEXT("connectionId"), ConnectionId);
	Body->SetStringField(TEXT("status"), FMantlePlaceExportStatuses::ToWire(Transition.Status));
	if (Transition.Status == EStatus::Importing && Transition.Progress.IsSet())
	{
		Body->SetNumberField(TEXT("progress"), Transition.Progress.GetValue());
	}
	if (Transition.Status == EStatus::Failed)
	{
		if (Transition.Reason.IsSet())
		{
			Body->SetStringField(TEXT("reason"), Transition.Reason.GetValue());
		}
		if (Transition.Message.IsSet() && !Transition.Message.GetValue().IsEmpty())
		{
			Body->SetStringField(TEXT("message"), Transition.Message.GetValue());
		}
	}

	FString Out;
	const TSharedRef<TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>> Writer =
		TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Out);
	FJsonSerializer::Serialize(Body, Writer);
	return Out;
}

FMantlePlaceImportProgressPacer::FMantlePlaceImportProgressPacer(TFunction<int64()> InNow)
	: Now(MoveTemp(InNow))
{
}

int32 FMantlePlaceImportProgressPacer::Start()
{
	LastSent = Now();
	LastPercent = 0;
	return 0;
}

bool FMantlePlaceImportProgressPacer::TryNext(int32 Percent, int32& OutToSend)
{
	OutToSend = LastPercent;
	if (LastPercent < 0)
	{
		return false;
	}

	const int32 Clamped = FMath::Clamp(Percent, 0, 100);
	const int64 Current = Now();
	if (Current - LastSent < IntervalMs || Clamped <= LastPercent)
	{
		return false;
	}

	LastSent = Current;
	LastPercent = Clamped;
	OutToSend = Clamped;
	return true;
}

bool FMantlePlaceBundleReadiness::IsReady(const FString& Status, const FString& ProcessingPhase)
{
	return Status.Equals(TEXT("fulfilled"), ESearchCase::CaseSensitive)
		|| (Status.Equals(TEXT("paid"), ESearchCase::CaseSensitive) && ProcessingPhase.Equals(TEXT("ready"), ESearchCase::CaseSensitive));
}

bool FMantlePlaceBundleReadiness::IsReadyRow(const FString& RowJson)
{
	TSharedPtr<FJsonObject> Row;
	return ParseObject(RowJson, Row) && IsReady(Str(Row, TEXT("status")), Str(Row, TEXT("processing_phase")));
}

bool FMantlePlaceExportBundles::CanRead(const FString& ManifestVersion)
{
	if (ManifestVersion.TrimStartAndEnd().IsEmpty())
	{
		return true;
	}

	const FMantlePlaceManifestVersion Parsed = FMantlePlaceManifestVersion::Parse(ManifestVersion);
	return Parsed.bValid && !MantlePlaceIsManifestVersionBelowFloor(ManifestVersion, MantlePlaceMinSupportedManifestVersion)
		&& Parsed.Major <= MantlePlaceNewestReadableManifestMajor;
}

TOptional<FMantlePlaceExportTransition> FMantlePlaceExportBundles::RefuseUnreadable(const FString& ManifestVersion)
{
	if (CanRead(ManifestVersion))
	{
		return TOptional<FMantlePlaceExportTransition>();
	}
	return FMantlePlaceExportTransitions::UnsupportedVersion(FString::Printf(
		TEXT("This bundle's manifest version (%s) is outside what this plugin reads (%s to %d.x). Procure the bundle again, or update the Mantle Place plugin."),
		*MantlePlaceDescribeManifestVersion(ManifestVersion),
		*MantlePlaceMinSupportedManifestVersion,
		MantlePlaceNewestReadableManifestMajor));
}

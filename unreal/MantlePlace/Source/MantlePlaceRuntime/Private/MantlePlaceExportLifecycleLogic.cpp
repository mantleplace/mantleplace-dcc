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
	using ELcStatus = EMantlePlaceExportStatus;
	using FLcTransition = FMantlePlaceExportTransition;

	bool LcParseObject(const FString& Text, TSharedPtr<FJsonObject>& OutObject)
	{
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
		return FJsonSerializer::Deserialize(Reader, OutObject) && OutObject.IsValid();
	}

	FString LcStr(const TSharedPtr<FJsonObject>& Object, const TCHAR* Name)
	{
		FString Value;
		if (Object.IsValid())
		{
			Object->TryGetStringField(Name, Value);
		}
		return Value;
	}

	FString ELcither(const TSharedPtr<FJsonObject>& Root, const TCHAR* Camel, const TCHAR* Snake)
	{
		const FString Value = LcStr(Root, Camel);
		return Value.IsEmpty() ? LcStr(Root, Snake) : Value;
	}

	TOptional<FString> LcOptional(const FString& Value)
	{
		return Value.IsEmpty() ? TOptional<FString>() : TOptional<FString>(Value);
	}

	TOptional<FString> LcOptionalEither(
		const TSharedPtr<FJsonObject>& Root, const TSharedPtr<FJsonObject>& Target, const TCHAR* Nested, const TCHAR* Flat)
	{
		const FString Value = LcStr(Target, Nested);
		return LcOptional(Value.IsEmpty() ? LcStr(Root, Flat) : Value);
	}

	TOptional<int32> LcOptionalInt(const TSharedPtr<FJsonObject>& Root, const TCHAR* Name)
	{
		double Value = 0.0;
		if (Root->TryGetNumberField(Name, Value))
		{
			return TOptional<int32>(static_cast<int32>(Value));
		}
		return TOptional<int32>();
	}

	FString LcTryRead(const TSharedPtr<FJsonObject>& Root, FMantlePlaceHostExport& OutExport)
	{
		if (!Root.IsValid())
		{
			return TEXT("The export was not an object.");
		}

		const FString Id = ELcither(Root, TEXT("id"), TEXT("id"));
		if (Id.IsEmpty())
		{
			return TEXT("The export named no id.");
		}

		const FString WireStatus = ELcither(Root, TEXT("status"), TEXT("status"));
		ELcStatus Status;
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
		Export.OrderId = ELcither(Root, TEXT("orderId"), TEXT("order_id"));
		Export.Host = ELcither(Root, TEXT("host"), TEXT("host"));
		Export.TargetConnectionId = ELcither(Root, TEXT("targetConnectionId"), TEXT("target_connection_id"));
		Export.TargetDocument = LcOptionalEither(Root, Target, TEXT("document"), TEXT("target_document"));
		Export.TargetMachine = LcOptionalEither(Root, Target, TEXT("machine"), TEXT("target_machine"));
		Export.TargetPluginVersion = LcOptionalEither(Root, Target, TEXT("pluginVersion"), TEXT("target_plugin_version"));
		Export.Status = Status;
		Export.Progress = LcOptionalInt(Root, TEXT("progress"));
		Export.FailureReason = LcOptional(ELcither(Root, TEXT("failureReason"), TEXT("failure_reason")));
		Export.FailureMessage = LcOptional(ELcither(Root, TEXT("failureMessage"), TEXT("failure_message")));
		Export.CreatedAt = ELcither(Root, TEXT("createdAt"), TEXT("created_at"));
		Export.UpdatedAt = ELcither(Root, TEXT("updatedAt"), TEXT("updated_at"));
		Export.EndedAt = LcOptional(ELcither(Root, TEXT("endedAt"), TEXT("ended_at")));
		OutExport = MoveTemp(Export);
		return FString();
	}

	FString FLcromMessage(ELcStatus From, const FLcTransition& Transition, const TArray<ELcStatus>& Allowed)
	{
		if (Allowed.Contains(From))
		{
			return FString();
		}

		TArray<FString> Names;
		for (const ELcStatus Status : Allowed)
		{
			Names.Add(FString::Printf(TEXT("'%s'"), FMantlePlaceExportStatuses::ToWire(Status)));
		}
		return FString::Printf(
			TEXT("'%s' cannot follow '%s'; it follows %s."),
			FMantlePlaceExportStatuses::ToWire(Transition.Status),
			FMantlePlaceExportStatuses::ToWire(From),
			*FString::Join(Names, TEXT(" or ")));
	}

	bool LcIsReasonCode(const FString& Reason)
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

	FString LcCheckImporting(ELcStatus From, const FLcTransition& Transition)
	{
		if (From == ELcStatus::AwaitingOptions)
		{
			return FString();
		}
		if (From != ELcStatus::Importing)
		{
			return FLcromMessage(From, Transition, {ELcStatus::AwaitingOptions, ELcStatus::Importing});
		}
		return Transition.Progress.IsSet() ? FString() : FString(TEXT("An importing report needs a progress from 0 to 100."));
	}

	FString LcCheckFailed(const FLcTransition& Transition)
	{
		const FString Reason = Transition.Reason.Get(FString());
		if (Reason.IsEmpty())
		{
			return TEXT("A failure needs a reason code.");
		}
		if (!LcIsReasonCode(Reason))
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
	case ELcStatus::Sent: return TEXT("sent");
	case ELcStatus::Received: return TEXT("received");
	case ELcStatus::WaitingForBundle: return TEXT("waiting_for_bundle");
	case ELcStatus::AwaitingOptions: return TEXT("awaiting_options");
	case ELcStatus::Importing: return TEXT("importing");
	case ELcStatus::Imported: return TEXT("imported");
	case ELcStatus::Failed: return TEXT("failed");
	case ELcStatus::Cancelled: return TEXT("cancelled");
	}
	return TEXT("");
}

bool FMantlePlaceExportStatuses::TryParse(const FString& Wire, EMantlePlaceExportStatus& OutStatus)
{
	for (const ELcStatus Candidate : All())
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
	return Status == ELcStatus::Imported || Status == ELcStatus::Failed || Status == ELcStatus::Cancelled;
}

TArray<EMantlePlaceExportStatus> FMantlePlaceExportStatuses::All()
{
	return {
		ELcStatus::Sent,
		ELcStatus::Received,
		ELcStatus::WaitingForBundle,
		ELcStatus::AwaitingOptions,
		ELcStatus::Importing,
		ELcStatus::Imported,
		ELcStatus::Failed,
		ELcStatus::Cancelled};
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
	if (!LcParseObject(Json, Root))
	{
		return TEXT("The export was not a JSON object.");
	}
	return LcTryRead(Root, OutExport);
}

FString FMantlePlaceHostExports::TryParseList(const FString& Body, TArray<FMantlePlaceHostExport>& OutExports)
{
	OutExports.Reset();

	TSharedPtr<FJsonObject> Root;
	if (!LcParseObject(Body, Root))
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
		if (Row.IsValid() && Row->Type == EJson::Object && LcTryRead(Row->AsObject(), Export).IsEmpty())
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
	return FLcTransition{ELcStatus::Received, {}, {}, {}};
}

FMantlePlaceExportTransition FMantlePlaceExportTransitions::WaitingForBundle()
{
	return FLcTransition{ELcStatus::WaitingForBundle, {}, {}, {}};
}

FMantlePlaceExportTransition FMantlePlaceExportTransitions::AwaitingOptions()
{
	return FLcTransition{ELcStatus::AwaitingOptions, {}, {}, {}};
}

FMantlePlaceExportTransition FMantlePlaceExportTransitions::StartImport()
{
	return FLcTransition{ELcStatus::Importing, {}, {}, {}};
}

FMantlePlaceExportTransition FMantlePlaceExportTransitions::ReportProgress(int32 Percent)
{
	return FLcTransition{ELcStatus::Importing, TOptional<int32>(Percent), {}, {}};
}

FMantlePlaceExportTransition FMantlePlaceExportTransitions::Imported()
{
	return FLcTransition{ELcStatus::Imported, {}, {}, {}};
}

FMantlePlaceExportTransition FMantlePlaceExportTransitions::Cancelled()
{
	return FLcTransition{ELcStatus::Cancelled, {}, {}, {}};
}

FMantlePlaceExportTransition FMantlePlaceExportTransitions::Failed(const FString& Reason, const TOptional<FString>& Message)
{
	TOptional<FString> Kept = Message;
	if (Kept.IsSet() && Kept.GetValue().Len() > MessageLimit)
	{
		Kept = Kept.GetValue().Left(MessageLimit);
	}
	return FLcTransition{ELcStatus::Failed, {}, TOptional<FString>(Reason), Kept};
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

	if (Transition.Status == ELcStatus::Sent)
	{
		return TEXT("A plugin never sends 'sent'; the web creates an export as sent.");
	}

	if (Transition.Progress.IsSet() && (Transition.Progress.GetValue() < 0 || Transition.Progress.GetValue() > 100))
	{
		return FString::Printf(TEXT("Progress %d is outside 0 to 100."), Transition.Progress.GetValue());
	}

	switch (Transition.Status)
	{
	case ELcStatus::Received: return FLcromMessage(From, Transition, {ELcStatus::Sent});
	case ELcStatus::WaitingForBundle: return FLcromMessage(From, Transition, {ELcStatus::Received});
	case ELcStatus::AwaitingOptions: return FLcromMessage(From, Transition, {ELcStatus::Received, ELcStatus::WaitingForBundle});
	case ELcStatus::Importing: return LcCheckImporting(From, Transition);
	case ELcStatus::Imported: return FLcromMessage(From, Transition, {ELcStatus::Importing});
	case ELcStatus::Cancelled: return FLcromMessage(From, Transition, {ELcStatus::AwaitingOptions});
	case ELcStatus::Failed: return LcCheckFailed(Transition);
	default: break;
	}
	return FString::Printf(TEXT("Status %s is not one a plugin sends."), FMantlePlaceExportStatuses::ToWire(Transition.Status));
}

FString FMantlePlaceExportLifecycle::BuildBody(const FString& ConnectionId, const FMantlePlaceExportTransition& Transition)
{
	const TSharedRef<FJsonObject> Body = MakeShared<FJsonObject>();
	Body->SetStringField(TEXT("connectionId"), ConnectionId);
	Body->SetStringField(TEXT("status"), FMantlePlaceExportStatuses::ToWire(Transition.Status));
	if (Transition.Status == ELcStatus::Importing && Transition.Progress.IsSet())
	{
		Body->SetNumberField(TEXT("progress"), Transition.Progress.GetValue());
	}
	if (Transition.Status == ELcStatus::Failed)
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
	return LcParseObject(RowJson, Row) && IsReady(LcStr(Row, TEXT("status")), LcStr(Row, TEXT("processing_phase")));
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

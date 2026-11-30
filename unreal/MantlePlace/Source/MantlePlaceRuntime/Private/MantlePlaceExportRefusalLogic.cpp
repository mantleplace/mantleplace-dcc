// Copyright 2026 Mantle Place LLC. Licensed under the Apache License, Version 2.0.

#include "MantlePlaceExportRefusalLogic.h"

#include "Dom/JsonObject.h"
#include "MantlePlaceClientLogic.h"
#include "MantlePlaceVaultLogic.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	TSharedPtr<FJsonObject> ParseBody(const FString& Body)
	{
		TSharedPtr<FJsonObject> Root;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Body);
		FJsonSerializer::Deserialize(Reader, Root);
		return Root;
	}

	FString RefusalSentence(int32 Status, const FString& Body)
	{
		FMantlePlaceClientUpdate Update;
		if (FMantlePlaceClientLogic::ParseClientUpdateRequired(Status, Body, Update))
		{
			return Update.Message;
		}

		FString Message;
		FString Code;
		if (!FMantlePlaceVaultLogic::ParseErrorBody(Body, Message, Code))
		{
			return FString::Printf(TEXT("mantle.place refused this request (HTTP %d)."), Status);
		}

		FString Detail;
		const TSharedPtr<FJsonObject> Root = ParseBody(Body);
		if (Root.IsValid())
		{
			Root->TryGetStringField(TEXT("detail"), Detail);
		}
		return Detail.IsEmpty() || Detail == Message ? Message : Message + TEXT(" - ") + Detail;
	}

	int32 RetryAfter(const FString& Body)
	{
		const TSharedPtr<FJsonObject> Root = ParseBody(Body);
		double Value = 0.0;
		if (Root.IsValid() && Root->TryGetNumberField(TEXT("retryAfterMs"), Value) && Value > 0.0)
		{
			return static_cast<int32>(Value);
		}
		return FMantlePlaceExportRefusals::DefaultRetryAfterMs;
	}
}

bool FMantlePlaceExportRefusal::IsFault() const
{
	return Kind != EMantlePlaceExportRefusalKind::WebMovedFirst;
}

const TCHAR* FMantlePlaceExportRefusals::InvalidTransitionCode()
{
	return TEXT("invalid_transition");
}

FMantlePlaceExportRefusal FMantlePlaceExportRefusals::Classify(int32 Status, const FString& Body)
{
	FString Code;
	{
		FString Ignored;
		FMantlePlaceVaultLogic::ParseErrorBody(Body, Ignored, Code);
	}

	FMantlePlaceExportRefusal Refusal;
	Refusal.Status = Status;
	Refusal.Code = Code;
	Refusal.Message = RefusalSentence(Status, Body);

	if (Status == 401)
	{
		Refusal.Kind = EMantlePlaceExportRefusalKind::SignInNeeded;
	}
	else if (Status == 409 && Code == InvalidTransitionCode())
	{
		Refusal.Kind = EMantlePlaceExportRefusalKind::WebMovedFirst;
		Refusal.Message = TEXT("The web moved this export first.");
	}
	else if (Status == 429)
	{
		Refusal.Kind = EMantlePlaceExportRefusalKind::RateLimited;
		Refusal.RetryAfterMs = RetryAfter(Body);
	}
	else
	{
		Refusal.Kind = Status >= 500 ? EMantlePlaceExportRefusalKind::RetryLater : EMantlePlaceExportRefusalKind::Rejected;
	}
	return Refusal;
}

// Copyright 2026 Mantle Place LLC. Licensed under the Apache License, Version 2.0.

#include "MantlePlaceConnectedHostLogic.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "MantlePlaceVaultTypes.h"
#include "Misc/Guid.h"
#include "Policies/CondensedJsonPrintPolicy.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

FString FMantlePlaceConnectedHost::ToJson() const
{
	const TSharedRef<FJsonObject> Reads = MakeShared<FJsonObject>();
	Reads->SetStringField(TEXT("min"), ReadsMin);
	Reads->SetNumberField(TEXT("maxMajor"), ReadsMaxMajor);

	const TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
	Root->SetNumberField(TEXT("protocol"), Protocol);
	Root->SetStringField(TEXT("host"), Host);
	Root->SetStringField(TEXT("hostVersion"), HostVersion);
	Root->SetStringField(TEXT("pluginVersion"), PluginVersion);
	if (Document.IsSet())
	{
		Root->SetStringField(TEXT("document"), Document.GetValue());
	}
	else
	{
		Root->SetField(TEXT("document"), MakeShared<FJsonValueNull>());
	}
	Root->SetStringField(TEXT("machine"), Machine);
	Root->SetObjectField(TEXT("reads"), Reads);

	FString Out;
	const TSharedRef<TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>> Writer =
		TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Out);
	FJsonSerializer::Serialize(Root, Writer);
	return Out;
}

int32 FMantlePlaceConnectedHostLogic::Protocol()
{
	return 1;
}

const TCHAR* FMantlePlaceConnectedHostLogic::HostId()
{
	return TEXT("unreal");
}

FMantlePlaceConnectedHost FMantlePlaceConnectedHostLogic::Announce(
	const FString& HostVersion, const FString& PluginVersion, const FString& Document, const FString& Machine)
{
	FMantlePlaceConnectedHost Host;
	Host.Protocol = Protocol();
	Host.Host = HostId();
	Host.HostVersion = HostVersion;
	Host.PluginVersion = PluginVersion;
	if (!Document.TrimStartAndEnd().IsEmpty())
	{
		Host.Document = Document;
	}
	Host.Machine = Machine;
	Host.ReadsMin = MantlePlaceMinSupportedManifestVersion;
	Host.ReadsMaxMajor = MantlePlaceNewestReadableManifestMajor;
	return Host;
}

FString FMantlePlaceConnectedHostLogic::ConnectionIdPrefix()
{
	return FString(HostId()) + TEXT("-");
}

FString FMantlePlaceConnectedHostLogic::NewConnectionId()
{
	return ConnectionIdPrefix() + FGuid::NewGuid().ToString(EGuidFormats::Digits).ToLower();
}

const FString& FMantlePlaceConnectedHostLogic::ThisLaunchConnectionId()
{
	static const FString Id = NewConnectionId();
	return Id;
}

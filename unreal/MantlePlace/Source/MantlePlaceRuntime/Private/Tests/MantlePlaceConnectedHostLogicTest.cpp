// Copyright 2026 Mantle Place LLC. Licensed under the Apache License, Version 2.0.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Dom/JsonObject.h"
#include "MantlePlaceConnectedHostLogic.h"
#include "MantlePlaceVaultTypes.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
using ChTL = FMantlePlaceConnectedHostLogic;

TSharedPtr<FJsonObject> ChTParseJson(const FString& Text)
{
	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
	FJsonSerializer::Deserialize(Reader, Root);
	return Root;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMantlePlaceConnectedHostPresenceTest,
	"MantlePlace.ConnectedHost.Presence",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMantlePlaceConnectedHostPresenceTest::RunTest(const FString& Parameters)
{
	const FMantlePlaceConnectedHost Host = ChTL::Announce(TEXT("5.8"), TEXT("0.9.1"), TEXT("Site"), TEXT("DESK-7"));
	TestEqual(TEXT("protocol"), Host.Protocol, 1);
	TestEqual(TEXT("the unreal host"), Host.Host, FString(TEXT("unreal")));
	TestEqual(TEXT("host version"), Host.HostVersion, FString(TEXT("5.8")));
	TestEqual(TEXT("plugin version"), Host.PluginVersion, FString(TEXT("0.9.1")));
	TestTrue(TEXT("the open project"), Host.Document.IsSet() && Host.Document.GetValue() == TEXT("Site"));
	TestEqual(TEXT("machine"), Host.Machine, FString(TEXT("DESK-7")));

	TestFalse(TEXT("with no project open the document is none"), ChTL::Announce(TEXT("5.8"), TEXT("0.9.1"), FString(), TEXT("m")).Document.IsSet());
	TestFalse(TEXT("a blank project is none"), ChTL::Announce(TEXT("5.8"), TEXT("0.9.1"), TEXT("  "), TEXT("m")).Document.IsSet());

	TestEqual(TEXT("reads.min is the importer floor"), Host.ReadsMin, MantlePlaceMinSupportedManifestVersion);
	TestEqual(TEXT("reads.maxMajor is the newest major the importer reads"), Host.ReadsMaxMajor, MantlePlaceNewestReadableManifestMajor);
	TestTrue(TEXT("the floor is a MAJOR.MINOR.PATCH version"), FMantlePlaceManifestVersion::Parse(Host.ReadsMin).bValid);
	TestEqual(TEXT("the newest major is 3"), Host.ReadsMaxMajor, 3);
	TestTrue(
		TEXT("and it is at least the 2.x parse's own newest major"),
		Host.ReadsMaxMajor >= MantlePlaceMaxSupportedManifestMajor);

	const TSharedPtr<FJsonObject> Json = ChTParseJson(Host.ToJson());
	TestTrue(TEXT("the payload serialises as JSON"), Json.IsValid());
	if (Json.IsValid())
	{
		double Protocol = 0;
		TestTrue(TEXT("protocol is a number"), Json->TryGetNumberField(TEXT("protocol"), Protocol));
		TestEqual(TEXT("... 1"), static_cast<int32>(Protocol), 1);
		FString Text;
		Json->TryGetStringField(TEXT("host"), Text);
		TestEqual(TEXT("host"), Text, FString(TEXT("unreal")));
		Json->TryGetStringField(TEXT("hostVersion"), Text);
		TestEqual(TEXT("hostVersion"), Text, FString(TEXT("5.8")));
		Json->TryGetStringField(TEXT("pluginVersion"), Text);
		TestEqual(TEXT("pluginVersion"), Text, FString(TEXT("0.9.1")));
		Json->TryGetStringField(TEXT("document"), Text);
		TestEqual(TEXT("document"), Text, FString(TEXT("Site")));
		Json->TryGetStringField(TEXT("machine"), Text);
		TestEqual(TEXT("machine"), Text, FString(TEXT("DESK-7")));
		const TSharedPtr<FJsonObject>* Reads = nullptr;
		TestTrue(TEXT("reads is an object"), Json->TryGetObjectField(TEXT("reads"), Reads));
		if (Reads)
		{
			(*Reads)->TryGetStringField(TEXT("min"), Text);
			TestEqual(TEXT("reads.min"), Text, MantlePlaceMinSupportedManifestVersion);
			double MaxMajor = 0;
			(*Reads)->TryGetNumberField(TEXT("maxMajor"), MaxMajor);
			TestEqual(TEXT("reads.maxMajor"), static_cast<int32>(MaxMajor), MantlePlaceNewestReadableManifestMajor);
		}
		TestEqual(TEXT("and no other key"), Json->Values.Num(), 7);
	}

	const TSharedPtr<FJsonObject> None = ChTParseJson(ChTL::Announce(TEXT("5.8"), TEXT("0.9.1"), FString(), TEXT("m")).ToJson());
	TestTrue(
		TEXT("document is present and null when none is open"),
		None.IsValid() && None->HasField(TEXT("document")) && None->GetField<EJson::None>(TEXT("document"))->IsNull());

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMantlePlaceConnectedHostConnectionIdTest,
	"MantlePlace.ConnectedHost.ConnectionId",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMantlePlaceConnectedHostConnectionIdTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("an id is stable for the launch"), ChTL::ThisLaunchConnectionId(), ChTL::ThisLaunchConnectionId());

	TSet<FString> Seen;
	for (int32 Index = 0; Index < 50; ++Index)
	{
		Seen.Add(ChTL::NewConnectionId());
	}
	TestEqual(TEXT("fifty launches, fifty ids"), Seen.Num(), 50);

	const FString Id = ChTL::ThisLaunchConnectionId();
	TestTrue(TEXT("1 to 200 characters"), Id.Len() >= 1 && Id.Len() <= 200);
	TestTrue(TEXT("carries its prefix"), Id.StartsWith(ChTL::ConnectionIdPrefix()));
	TestTrue(TEXT("starts with the host id and a hyphen"), Id.StartsWith(TEXT("unreal-")));
	bool bSafe = true;
	for (const TCHAR Char : Id)
	{
		bSafe = bSafe && (FChar::IsAlnum(Char) || Char == TEXT('-'));
	}
	TestTrue(TEXT("safe in a URL and a filter"), bSafe);

	return true;
}

#endif

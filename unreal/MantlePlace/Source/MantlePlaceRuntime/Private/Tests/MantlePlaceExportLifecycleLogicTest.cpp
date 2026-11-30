// Copyright 2026 Mantle Place LLC. Licensed under the Apache License, Version 2.0.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Dom/JsonObject.h"
#include "MantlePlaceExportLifecycleLogic.h"
#include "MantlePlaceExportRefusalLogic.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
using FLcTStatuses = FMantlePlaceExportStatuses;
using FLcTTransitions = FMantlePlaceExportTransitions;
using FLcTLifecycle = FMantlePlaceExportLifecycle;
using ELcTStatus = EMantlePlaceExportStatus;

const FString LcTConnection = TEXT("unreal-0123456789abcdef");

FString LcTCamelExport(const FString& Status = TEXT("sent"), const FString& Conn = LcTConnection)
{
	FString Text = TEXT(R"j({
  "id": "exp-1",
  "orderId": "ord-1",
  "host": "unreal",
  "targetConnectionId": "{{C}}",
  "target": { "document": "Site", "machine": "DESK-7", "pluginVersion": "0.2.0", "later": 1 },
  "status": "{{S}}",
  "progress": null,
  "failureReason": null,
  "failureMessage": null,
  "createdAt": "2026-10-27T10:00:00.000Z",
  "updatedAt": "2026-10-27T10:00:01.000Z",
  "endedAt": null,
  "futureField": { "anything": true }
})j");
	Text.ReplaceInline(TEXT("{{C}}"), *Conn);
	Text.ReplaceInline(TEXT("{{S}}"), *Status);
	return Text;
}

FString SnakeExport(const FString& Status = TEXT("sent"), const FString& Conn = LcTConnection, const FString& Host = TEXT("unreal"))
{
	FString Text = TEXT(R"j({
  "id": "exp-1",
  "order_id": "ord-1",
  "host": "{{H}}",
  "target_connection_id": "{{C}}",
  "target_document": "Site",
  "target_machine": "DESK-7",
  "target_plugin_version": "0.2.0",
  "status": "{{S}}",
  "progress": null,
  "failure_reason": null,
  "failure_message": null,
  "created_at": "2026-10-27T10:00:00.000Z",
  "updated_at": "2026-10-27T10:00:01.000Z",
  "ended_at": null,
  "future_column": 3
})j");
	Text.ReplaceInline(TEXT("{{C}}"), *Conn);
	Text.ReplaceInline(TEXT("{{S}}"), *Status);
	Text.ReplaceInline(TEXT("{{H}}"), *Host);
	return Text;
}

struct FMove
{
	ELcTStatus From;
	const TCHAR* Move;
};

const TArray<FMove>& Allowed()
{
	static const TArray<FMove> Moves = {
		{ELcTStatus::Sent, TEXT("received")},
		{ELcTStatus::Received, TEXT("waiting_for_bundle")},
		{ELcTStatus::Received, TEXT("awaiting_options")},
		{ELcTStatus::WaitingForBundle, TEXT("awaiting_options")},
		{ELcTStatus::AwaitingOptions, TEXT("start")},
		{ELcTStatus::AwaitingOptions, TEXT("progress")},
		{ELcTStatus::AwaitingOptions, TEXT("cancelled")},
		{ELcTStatus::Importing, TEXT("progress")},
		{ELcTStatus::Importing, TEXT("imported")},
		{ELcTStatus::Sent, TEXT("failed")},
		{ELcTStatus::Received, TEXT("failed")},
		{ELcTStatus::WaitingForBundle, TEXT("failed")},
		{ELcTStatus::AwaitingOptions, TEXT("failed")},
		{ELcTStatus::Importing, TEXT("failed")}};
	return Moves;
}

bool IsAllowed(ELcTStatus From, const FString& Move)
{
	for (const FMove& Entry : Allowed())
	{
		if (Entry.From == From && Move == Entry.Move)
		{
			return true;
		}
	}
	return false;
}

FMantlePlaceExportTransition Make(const FString& Move)
{
	if (Move == TEXT("received")) return FLcTTransitions::Received();
	if (Move == TEXT("waiting_for_bundle")) return FLcTTransitions::WaitingForBundle();
	if (Move == TEXT("awaiting_options")) return FLcTTransitions::AwaitingOptions();
	if (Move == TEXT("start")) return FLcTTransitions::StartImport();
	if (Move == TEXT("progress")) return FLcTTransitions::ReportProgress(40);
	if (Move == TEXT("imported")) return FLcTTransitions::Imported();
	if (Move == TEXT("cancelled")) return FLcTTransitions::Cancelled();
	return FLcTTransitions::Failed(TEXT("disk_full"), TOptional<FString>(TEXT("Out of space.")));
}

const TArray<FString>& Moves()
{
	static const TArray<FString> All = {
		TEXT("received"), TEXT("waiting_for_bundle"), TEXT("awaiting_options"), TEXT("start"),
		TEXT("progress"), TEXT("imported"), TEXT("cancelled"), TEXT("failed")};
	return All;
}

TSharedPtr<FJsonObject> ParseJson(const FString& Text)
{
	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
	FJsonSerializer::Deserialize(Reader, Root);
	return Root;
}

FString SortedKeys(const FString& Body)
{
	const TSharedPtr<FJsonObject> Root = ParseJson(Body);
	TArray<FString> Keys;
	if (Root.IsValid())
	{
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Root->Values)
		{
			Keys.Add(Pair.Key);
		}
	}
	Keys.Sort();
	return FString::Join(Keys, TEXT(","));
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMantlePlaceExportParsingTest,
	"MantlePlace.Export.Parsing",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMantlePlaceExportParsingTest::RunTest(const FString& Parameters)
{
	FMantlePlaceHostExport FromRoute;
	FMantlePlaceHostExport FromChange;
	TestTrue(TEXT("the route's spelling reads"), FMantlePlaceHostExports::TryParse(LcTCamelExport(), FromRoute).IsEmpty());
	TestTrue(TEXT("the change's spelling reads"), FMantlePlaceHostExports::TryParse(SnakeExport(), FromChange).IsEmpty());
	TestTrue(TEXT("and they are the same value"), FromRoute == FromChange);
	TestEqual(TEXT("id"), FromRoute.Id, FString(TEXT("exp-1")));
	TestEqual(TEXT("order id"), FromRoute.OrderId, FString(TEXT("ord-1")));
	TestEqual(TEXT("host"), FromRoute.Host, FString(TEXT("unreal")));
	TestEqual(TEXT("target connection id"), FromRoute.TargetConnectionId, LcTConnection);
	TestEqual(TEXT("target document"), FromRoute.TargetDocument.Get(FString()), FString(TEXT("Site")));
	TestEqual(TEXT("target machine"), FromRoute.TargetMachine.Get(FString()), FString(TEXT("DESK-7")));
	TestEqual(TEXT("target plugin version"), FromRoute.TargetPluginVersion.Get(FString()), FString(TEXT("0.2.0")));
	TestTrue(TEXT("status"), FromRoute.Status == ELcTStatus::Sent);
	TestFalse(TEXT("no progress outside importing"), FromRoute.Progress.IsSet());
	TestFalse(TEXT("not ended"), FromRoute.EndedAt.IsSet());
	TestEqual(TEXT("created at, as written"), FromRoute.CreatedAt, FString(TEXT("2026-10-27T10:00:00.000Z")));

	const FString Route = TEXT(R"j({ "id": "e", "orderId": "o", "host": "unreal", "targetConnectionId": "c",
  "target": { "document": null, "machine": null, "pluginVersion": null },
  "status": "failed", "progress": 40, "failureReason": "no_disk", "failureMessage": "Out of space.",
  "createdAt": "a", "updatedAt": "b", "endedAt": "c" })j");
	const FString Change = TEXT(R"j({ "id": "e", "order_id": "o", "host": "unreal", "target_connection_id": "c",
  "target_document": null, "target_machine": null, "target_plugin_version": null,
  "status": "failed", "progress": 40, "failure_reason": "no_disk", "failure_message": "Out of space.",
  "created_at": "a", "updated_at": "b", "ended_at": "c" })j");
	FMantlePlaceHostExport A;
	FMantlePlaceHostExport B;
	TestTrue(TEXT("route reads"), FMantlePlaceHostExports::TryParse(Route, A).IsEmpty());
	TestTrue(TEXT("change reads"), FMantlePlaceHostExports::TryParse(Change, B).IsEmpty());
	TestTrue(TEXT("same value"), A == B);
	TestEqual(TEXT("progress"), A.Progress.Get(-1), 40);
	TestEqual(TEXT("reason"), A.FailureReason.Get(FString()), FString(TEXT("no_disk")));
	TestEqual(TEXT("message"), A.FailureMessage.Get(FString()), FString(TEXT("Out of space.")));
	TestEqual(TEXT("ended at"), A.EndedAt.Get(FString()), FString(TEXT("c")));
	TestFalse(TEXT("a null target document is none"), A.TargetDocument.IsSet());

	for (const ELcTStatus Status : FLcTStatuses::All())
	{
		const FString Wire = FLcTStatuses::ToWire(Status);
		FMantlePlaceHostExport Export;
		TestTrue(*FString::Printf(TEXT("%s reads"), *Wire), FMantlePlaceHostExports::TryParse(SnakeExport(Wire), Export).IsEmpty());
		TestTrue(*FString::Printf(TEXT("%s is itself"), *Wire), Export.Status == Status);
	}

	FMantlePlaceHostExport Ignored;
	TestFalse(TEXT("an unknown status is not acted on"), FMantlePlaceHostExports::TryParse(SnakeExport(TEXT("exploded")), Ignored).IsEmpty());
	TestFalse(TEXT("bad JSON is refused"), FMantlePlaceHostExports::TryParse(TEXT("{ not json"), Ignored).IsEmpty());
	TestFalse(TEXT("a non-object is refused"), FMantlePlaceHostExports::TryParse(TEXT("[]"), Ignored).IsEmpty());
	TestFalse(TEXT("a row with no id is refused"), FMantlePlaceHostExports::TryParse(TEXT("{ \"status\": \"sent\" }"), Ignored).IsEmpty());

	const FString List = TEXT(R"j({ "exports": [ )j") + LcTCamelExport() + TEXT(", ") + LcTCamelExport(TEXT("exploded")) + TEXT(", ")
		+ LcTCamelExport(TEXT("received")) + TEXT(R"j( ], "extra": 1 })j");
	TArray<FMantlePlaceHostExport> Exports;
	TestTrue(TEXT("the list reads"), FMantlePlaceHostExports::TryParseList(List, Exports).IsEmpty());
	TestEqual(TEXT("the row with a status it does not know is left out"), Exports.Num(), 2);
	if (Exports.Num() == 2)
	{
		TestTrue(TEXT("in order"), Exports[1].Status == ELcTStatus::Received);
	}
	TArray<FMantlePlaceHostExport> None;
	TestFalse(TEXT("no exports key is refused"), FMantlePlaceHostExports::TryParseList(TEXT("{ \"nothing\": [] }"), None).IsEmpty());
	TestFalse(TEXT("bad JSON list is refused"), FMantlePlaceHostExports::TryParseList(TEXT("{"), None).IsEmpty());

	FMantlePlaceHostExport Other;
	FMantlePlaceHostExport Mine;
	FMantlePlaceHostExport OtherHost;
	FMantlePlaceHostExports::TryParse(LcTCamelExport(TEXT("sent"), TEXT("unreal-someone-else")), Other);
	FMantlePlaceHostExports::TryParse(SnakeExport(), Mine);
	FMantlePlaceHostExports::TryParse(SnakeExport(TEXT("sent"), LcTConnection, TEXT("revit")), OtherHost);
	TestTrue(TEXT("mine is acted on"), Mine.IsFor(LcTConnection));
	TestFalse(TEXT("another connection's is not"), Other.IsFor(LcTConnection));
	TestFalse(TEXT("no id matches nothing"), Mine.IsFor(FString()));
	TestFalse(TEXT("ids compare exactly"), Mine.IsFor(TEXT("UNREAL-0123456789ABCDEF")));
	TestEqual(TEXT("only mine survives a filter"), FMantlePlaceHostExports::ForConnection({Other, Mine, Other}, LcTConnection).Num(), 1);
	TestFalse(TEXT("an export for another host is not Unreal's"), OtherHost.IsFor(LcTConnection));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMantlePlaceExportLifecycleTest,
	"MantlePlace.Export.Lifecycle",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMantlePlaceExportLifecycleTest::RunTest(const FString& Parameters)
{
	for (const ELcTStatus From : FLcTStatuses::All())
	{
		for (const FString& Move : Moves())
		{
			const FString Verdict = FLcTLifecycle::Check(From, Make(Move));
			TestEqual(
				*FString::Printf(TEXT("%s -> %s: %s"), FLcTStatuses::ToWire(From), *Move, Verdict.IsEmpty() ? TEXT("allowed") : *Verdict),
				Verdict.IsEmpty(),
				IsAllowed(From, Move));
		}
	}

	for (const ELcTStatus Terminal : {ELcTStatus::Imported, ELcTStatus::Failed, ELcTStatus::Cancelled})
	{
		TestTrue(*FString::Printf(TEXT("%s is terminal"), FLcTStatuses::ToWire(Terminal)), FLcTStatuses::IsTerminal(Terminal));
		for (const FString& Move : Moves())
		{
			TestFalse(*FString::Printf(TEXT("%s -> %s refused"), FLcTStatuses::ToWire(Terminal), *Move), FLcTLifecycle::Check(Terminal, Make(Move)).IsEmpty());
		}
	}
	TestFalse(TEXT("importing is not terminal"), FLcTStatuses::IsTerminal(ELcTStatus::Importing));

	FMantlePlaceExportTransition SentMove;
	SentMove.Status = ELcTStatus::Sent;
	TestFalse(TEXT("a plugin never sends sent"), FLcTLifecycle::Check(ELcTStatus::Sent, SentMove).IsEmpty());

	TestFalse(TEXT("importing without progress is refused"), FLcTLifecycle::Check(ELcTStatus::Importing, FLcTTransitions::StartImport()).IsEmpty());
	TestTrue(TEXT("0 is a progress"), FLcTLifecycle::Check(ELcTStatus::Importing, FLcTTransitions::ReportProgress(0)).IsEmpty());
	TestTrue(TEXT("100 is a progress"), FLcTLifecycle::Check(ELcTStatus::Importing, FLcTTransitions::ReportProgress(100)).IsEmpty());
	TestFalse(TEXT("-1 is out of range"), FLcTLifecycle::Check(ELcTStatus::Importing, FLcTTransitions::ReportProgress(-1)).IsEmpty());
	TestFalse(TEXT("101 is out of range"), FLcTLifecycle::Check(ELcTStatus::Importing, FLcTTransitions::ReportProgress(101)).IsEmpty());

	const ELcTStatus From = ELcTStatus::Importing;
	const TOptional<FString> NoMessage;
	TestTrue(TEXT("a code, no message"), FLcTLifecycle::Check(From, FLcTTransitions::Failed(TEXT("ok_code_1"), NoMessage)).IsEmpty());
	TestTrue(TEXT("64 characters"), FLcTLifecycle::Check(From, FLcTTransitions::Failed(FString::ChrN(64, TEXT('a')), NoMessage)).IsEmpty());
	FMantlePlaceExportTransition NoReason;
	NoReason.Status = ELcTStatus::Failed;
	NoReason.Message = FString(TEXT("words"));
	TestFalse(TEXT("no reason"), FLcTLifecycle::Check(From, NoReason).IsEmpty());
	TestFalse(TEXT("empty reason"), FLcTLifecycle::Check(From, FLcTTransitions::Failed(FString(), TOptional<FString>(TEXT("words")))).IsEmpty());
	TestFalse(TEXT("65 characters"), FLcTLifecycle::Check(From, FLcTTransitions::Failed(FString::ChrN(65, TEXT('a')), NoMessage)).IsEmpty());
	TestFalse(TEXT("upper case"), FLcTLifecycle::Check(From, FLcTTransitions::Failed(TEXT("Upper"), NoMessage)).IsEmpty());
	TestFalse(TEXT("a space"), FLcTLifecycle::Check(From, FLcTTransitions::Failed(TEXT("has space"), NoMessage)).IsEmpty());
	TestFalse(TEXT("a dash"), FLcTLifecycle::Check(From, FLcTTransitions::Failed(TEXT("dash-ed"), NoMessage)).IsEmpty());
	TestFalse(TEXT("free text"), FLcTLifecycle::Check(From, FLcTTransitions::Failed(TEXT("The disk is full."), NoMessage)).IsEmpty());
	TestFalse(TEXT("non-ASCII"), FLcTLifecycle::Check(From, FLcTTransitions::Failed(FString(TEXT("café")), NoMessage)).IsEmpty());
	TestFalse(TEXT("a trailing newline"), FLcTLifecycle::Check(From, FLcTTransitions::Failed(TEXT("ok\n"), NoMessage)).IsEmpty());

	for (const FString& Web : {FString(TEXT("not_received")), FString(TEXT("host_disconnected"))})
	{
		const FString Verdict = FLcTLifecycle::Check(ELcTStatus::Received, FLcTTransitions::Failed(Web, TOptional<FString>(TEXT("x"))));
		TestFalse(*FString::Printf(TEXT("%s refused"), *Web), Verdict.IsEmpty());
		TestTrue(*FString::Printf(TEXT("%s says whose it is"), *Web), Verdict.Contains(TEXT("web")));
	}
	TestEqual(TEXT("and there are two"), FLcTLifecycle::WebOnlyReasons().Num(), 2);

	const FMantlePlaceExportTransition Cut = FLcTTransitions::Failed(TEXT("x_y"), TOptional<FString>(FString::ChrN(5000, TEXT('m'))));
	TestEqual(TEXT("cut to 1000"), Cut.Message.Get(FString()).Len(), 1000);
	TestTrue(TEXT("and allowed"), FLcTLifecycle::Check(ELcTStatus::Importing, Cut).IsEmpty());
	FMantlePlaceExportTransition Long;
	Long.Status = ELcTStatus::Failed;
	Long.Reason = FString(TEXT("x_y"));
	Long.Message = FString::ChrN(1001, TEXT('m'));
	TestFalse(TEXT("a hand-built longer one is refused"), FLcTLifecycle::Check(ELcTStatus::Importing, Long).IsEmpty());

	const FMantlePlaceExportTransition Unsupported = FLcTTransitions::UnsupportedVersion(TEXT("too new"));
	TestTrue(TEXT("unsupported is failed"), Unsupported.Status == ELcTStatus::Failed);
	TestEqual(TEXT("with that code"), Unsupported.Reason.Get(FString()), FString(TEXT("unsupported_version")));
	TestEqual(TEXT("and the words"), Unsupported.Message.Get(FString()), FString(TEXT("too new")));
	for (const ELcTStatus Before : {ELcTStatus::Sent, ELcTStatus::Received, ELcTStatus::WaitingForBundle, ELcTStatus::AwaitingOptions})
	{
		TestTrue(*FString::Printf(TEXT("allowed from %s"), FLcTStatuses::ToWire(Before)), FLcTLifecycle::Check(Before, Unsupported).IsEmpty());
	}

	TestEqual(TEXT("received keys"), SortedKeys(FLcTLifecycle::BuildBody(LcTConnection, FLcTTransitions::Received())), FString(TEXT("connectionId,status")));
	TestEqual(TEXT("the first importing call sends no progress"), SortedKeys(FLcTLifecycle::BuildBody(LcTConnection, FLcTTransitions::StartImport())), FString(TEXT("connectionId,status")));
	TestEqual(TEXT("a progress report"), SortedKeys(FLcTLifecycle::BuildBody(LcTConnection, FLcTTransitions::ReportProgress(0))), FString(TEXT("connectionId,progress,status")));
	TestEqual(TEXT("a failure"), SortedKeys(FLcTLifecycle::BuildBody(LcTConnection, FLcTTransitions::Failed(TEXT("a_b"), TOptional<FString>(TEXT("words"))))), FString(TEXT("connectionId,message,reason,status")));
	TestEqual(TEXT("a failure with no message"), SortedKeys(FLcTLifecycle::BuildBody(LcTConnection, FLcTTransitions::Failed(TEXT("a_b"), NoMessage))), FString(TEXT("connectionId,reason,status")));

	const TSharedPtr<FJsonObject> Progress = ParseJson(FLcTLifecycle::BuildBody(LcTConnection, FLcTTransitions::ReportProgress(55)));
	if (TestTrue(TEXT("the progress body is an object"), Progress.IsValid()))
	{
		TestEqual(TEXT("wire status"), Progress->GetStringField(TEXT("status")), FString(TEXT("importing")));
		TestEqual(TEXT("progress is a number"), static_cast<int32>(Progress->GetNumberField(TEXT("progress"))), 55);
		TestEqual(TEXT("connection id"), Progress->GetStringField(TEXT("connectionId")), LcTConnection);
	}
	const TSharedPtr<FJsonObject> Waiting = ParseJson(FLcTLifecycle::BuildBody(LcTConnection, FLcTTransitions::WaitingForBundle()));
	if (TestTrue(TEXT("the waiting body is an object"), Waiting.IsValid()))
	{
		TestEqual(TEXT("snake_case status"), Waiting->GetStringField(TEXT("status")), FString(TEXT("waiting_for_bundle")));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMantlePlaceExportPacingTest,
	"MantlePlace.Export.Pacing",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMantlePlaceExportPacingTest::RunTest(const FString& Parameters)
{
	{
		const TSharedRef<int64> Now = MakeShared<int64>(1000000);
		FMantlePlaceImportProgressPacer Pacer([Now]() { return *Now; });
		int32 Sent = -1;

		TestEqual(TEXT("the import starts at 0"), Pacer.Start(), 0);
		TestFalse(TEXT("nothing to say at once"), Pacer.TryNext(10, Sent));
		*Now += 1999;
		TestFalse(TEXT("nor a hair under 2 seconds"), Pacer.TryNext(10, Sent));
		*Now += 1;
		TestTrue(TEXT("at 2 seconds it reports"), Pacer.TryNext(10, Sent));
		TestEqual(TEXT("the latest figure"), Sent, 10);
		*Now += 1000;
		TestFalse(TEXT("1 second after, not yet"), Pacer.TryNext(20, Sent));
		*Now += 1000;
		TestTrue(TEXT("2 seconds after, yes"), Pacer.TryNext(25, Sent));
		TestEqual(TEXT("with the figure as it now is"), Sent, 25);
	}

	{
		const TSharedRef<int64> Now = MakeShared<int64>(0);
		FMantlePlaceImportProgressPacer Pacer([Now]() { return *Now; });
		int32 Sent = -1;
		Pacer.Start();
		*Now += 5000;
		TestFalse(TEXT("still 0"), Pacer.TryNext(0, Sent));
		TestTrue(TEXT("50 goes"), Pacer.TryNext(50, Sent));
		*Now += 5000;
		TestFalse(TEXT("50 again does not"), Pacer.TryNext(50, Sent));
		TestFalse(TEXT("30 does not"), Pacer.TryNext(30, Sent));
		TestEqual(TEXT("and the last figure stands"), Sent, 50);
	}

	{
		const TSharedRef<int64> Now = MakeShared<int64>(0);
		FMantlePlaceImportProgressPacer Pacer([Now]() { return *Now; });
		int32 Sent = -1;
		*Now += 10000;
		TestFalse(TEXT("nothing before Start"), Pacer.TryNext(50, Sent));
		Pacer.Start();
		*Now += 10000;
		TestTrue(TEXT("over 100 reports"), Pacer.TryNext(250, Sent));
		TestEqual(TEXT("as 100"), Sent, 100);
		TestTrue(TEXT("which the lifecycle allows"), FLcTLifecycle::Check(ELcTStatus::Importing, FLcTTransitions::ReportProgress(Sent)).IsEmpty());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMantlePlaceExportReadinessTest,
	"MantlePlace.Export.Readiness",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMantlePlaceExportReadinessTest::RunTest(const FString& Parameters)
{
	using R = FMantlePlaceBundleReadiness;
	TestTrue(TEXT("fulfilled"), R::IsReady(TEXT("fulfilled"), FString()));
	TestTrue(TEXT("fulfilled, whatever the phase"), R::IsReady(TEXT("fulfilled"), TEXT("building")));
	TestTrue(TEXT("paid and ready"), R::IsReady(TEXT("paid"), TEXT("ready")));
	TestFalse(TEXT("paid, no phase"), R::IsReady(TEXT("paid"), FString()));
	TestFalse(TEXT("paid, building"), R::IsReady(TEXT("paid"), TEXT("building")));
	TestFalse(TEXT("the phase compares exactly"), R::IsReady(TEXT("paid"), TEXT("Ready")));

	for (const TCHAR* Status : {TEXT("pending"), TEXT("processing"), TEXT("refunded"), TEXT("failed"), TEXT("expired"), TEXT("deleted"), TEXT("withheld"), TEXT("cancelled"), TEXT("Fulfilled"), TEXT("")})
	{
		TestFalse(*FString::Printf(TEXT("'%s' with a ready phase"), Status), R::IsReady(Status, TEXT("ready")));
		TestFalse(*FString::Printf(TEXT("'%s'"), Status), R::IsReady(Status, FString()));
	}

	TestTrue(TEXT("a fulfilled row"), R::IsReadyRow(TEXT(R"j({ "id": "o", "status": "fulfilled" })j")));
	TestTrue(TEXT("a paid, ready row"), R::IsReadyRow(TEXT(R"j({ "status": "paid", "processing_phase": "ready", "other": 1 })j")));
	TestFalse(TEXT("a paid, building row"), R::IsReadyRow(TEXT(R"j({ "status": "paid", "processing_phase": "building" })j")));
	TestFalse(
		TEXT("a download that would have answered 200 does not make it ready"),
		R::IsReadyRow(TEXT(R"j({ "status": "paid", "processing_phase": "building", "view": { "partial": false }, "url": "https://x" })j")));
	TestFalse(TEXT("a phase alone"), R::IsReadyRow(TEXT(R"j({ "processing_phase": "ready" })j")));
	TestFalse(TEXT("an empty row"), R::IsReadyRow(TEXT("{}")));
	TestFalse(TEXT("not a row"), R::IsReadyRow(TEXT("[]")));
	TestFalse(TEXT("not JSON"), R::IsReadyRow(TEXT("{ nope")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMantlePlaceExportUnreadableTest,
	"MantlePlace.Export.Unreadable",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMantlePlaceExportUnreadableTest::RunTest(const FString& Parameters)
{
	using B = FMantlePlaceExportBundles;
	TestTrue(TEXT("an unknown version is allowed through"), B::CanRead(FString()));
	TestTrue(TEXT("the floor"), B::CanRead(TEXT("1.0.0")));
	TestTrue(TEXT("a later 1.x"), B::CanRead(TEXT("1.10.0")));
	TestFalse(TEXT("the integer pre-history"), B::CanRead(TEXT("19")));
	TestFalse(TEXT("below the floor"), B::CanRead(TEXT("0.9.0")));
	TestFalse(TEXT("a major ahead"), B::CanRead(TEXT("99.0.0")));
	TestFalse(TEXT("a partial version"), B::CanRead(TEXT("1.0")));

	const TOptional<FMantlePlaceExportTransition> Refusal = B::RefuseUnreadable(TEXT("99.0.0"));
	if (TestTrue(TEXT("a move is made"), Refusal.IsSet()))
	{
		TestEqual(TEXT("with the reason"), Refusal->Reason.Get(FString()), FString(TEXT("unsupported_version")));
		TestFalse(TEXT("and words for the curator"), Refusal->Message.Get(FString()).IsEmpty());
		TestTrue(TEXT("which the lifecycle allows"), FLcTLifecycle::Check(ELcTStatus::Received, Refusal.GetValue()).IsEmpty());
	}
	TestFalse(TEXT("a readable one makes none"), B::RefuseUnreadable(TEXT("1.0.0")).IsSet());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMantlePlaceExportRefusalTest,
	"MantlePlace.Export.Refusal",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMantlePlaceExportRefusalTest::RunTest(const FString& Parameters)
{
	using K = EMantlePlaceExportRefusalKind;
	using F = FMantlePlaceExportRefusals;

	const FMantlePlaceExportRefusal Unauthorised = F::Classify(401, TEXT(R"j({ "error": "unauthorized" })j"));
	TestTrue(TEXT("401 means sign in"), Unauthorised.Kind == K::SignInNeeded);
	TestTrue(TEXT("and is a fault"), Unauthorised.IsFault());

	const FMantlePlaceExportRefusal Moved = F::Classify(409, TEXT(R"j({ "error": "invalid_transition", "code": "invalid_transition" })j"));
	TestTrue(TEXT("409 invalid_transition means the web moved first"), Moved.Kind == K::WebMovedFirst);
	TestFalse(TEXT("which is not a fault"), Moved.IsFault());

	TestTrue(TEXT("a 409 with another code is rejected"), F::Classify(409, TEXT(R"j({ "error": "other", "code": "other" })j")).Kind == K::Rejected);

	const FMantlePlaceExportRefusal Limited = F::Classify(429, TEXT(R"j({ "error": "slow down", "retryAfterMs": 4500 })j"));
	TestTrue(TEXT("429 is rate limited"), Limited.Kind == K::RateLimited);
	TestEqual(TEXT("with the platform's wait"), Limited.RetryAfterMs, 4500);
	TestEqual(TEXT("and a default when it names none"), F::Classify(429, TEXT("{}")).RetryAfterMs, F::DefaultRetryAfterMs);

	TestTrue(TEXT("500 is retried later"), F::Classify(500, TEXT("oops")).Kind == K::RetryLater);
	TestTrue(TEXT("503 is retried later"), F::Classify(503, FString()).Kind == K::RetryLater);
	TestTrue(TEXT("404 is rejected"), F::Classify(404, TEXT(R"j({ "error": "not found" })j")).Kind == K::Rejected);
	TestFalse(TEXT("a refusal always has words"), F::Classify(404, FString()).Message.IsEmpty());
	return true;
}

#endif

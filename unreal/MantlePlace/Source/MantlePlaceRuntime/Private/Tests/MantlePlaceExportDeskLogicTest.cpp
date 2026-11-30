// Copyright 2026 Mantle Place LLC. Licensed under the Apache License, Version 2.0.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Internationalization/Regex.h"
#include "MantlePlaceExportDeskLogic.h"

namespace
{
using EDeskTStatus = EMantlePlaceExportStatus;
using EDeskTStage = EMantlePlaceExportStage;
using EDeskTKind = EMantlePlaceExportActionKind;
using FDeskTActions = TArray<FMantlePlaceExportAction>;
using FDeskTFetch = FMantlePlaceExportFetchResult;
using FDeskTAnswer = FMantlePlaceExportAdvanceAnswer;

const FString DeskTConnection = TEXT("unreal-0123456789abcdef");
const FString DeskTSampleOrder = TEXT("ord-1");

FMantlePlaceHostExport DeskTRow(
	const FString& Id, EDeskTStatus Status, const FString& Conn = DeskTConnection, const FString& Host = TEXT("unreal"), const FString& OrderId = DeskTSampleOrder)
{
	FMantlePlaceHostExport Export;
	Export.Id = Id;
	Export.OrderId = OrderId;
	Export.Host = Host;
	Export.TargetConnectionId = Conn;
	Export.Status = Status;
	Export.CreatedAt = TEXT("t0");
	Export.UpdatedAt = TEXT("t0");
	return Export;
}

FDeskTActions Of(const FDeskTActions& Actions, EDeskTKind Kind)
{
	return Actions.FilterByPredicate([Kind](const FMantlePlaceExportAction& Action) { return Action.Kind == Kind; });
}

FMantlePlaceExportAction OnlyAdvance(const FDeskTActions& Actions)
{
	const FDeskTActions Advances = Of(Actions, EDeskTKind::Advance);
	return Advances.Num() == 1 ? Advances[0] : FMantlePlaceExportAction();
}

FDeskTAnswer OkAt(const FMantlePlaceHostExport& Export, EDeskTStatus Status)
{
	FMantlePlaceHostExport Moved = Export;
	Moved.Status = Status;
	return FDeskTAnswer::MakeOk(Moved);
}

FDeskTAnswer Outcome(EMantlePlaceExportAdvanceOutcome Kind, const FString& Message, int32 RetryAfterMs = 0)
{
	FDeskTAnswer Answer;
	Answer.Outcome = Kind;
	Answer.Message = Message;
	Answer.RetryAfterMs = RetryAfterMs;
	return Answer;
}

struct FDeskFixture
{
	TSharedRef<int64> Clock = MakeShared<int64>(1000000);

	FMantlePlaceExportDesk Desk;

	FDeskFixture()
		: Desk(DeskTConnection, [Clock = Clock]() { return *Clock; })
	{
	}

	void Receive(const FString& Id = TEXT("e1"))
	{
		const FMantlePlaceHostExport Sent = DeskTRow(Id, EDeskTStatus::Sent);
		Desk.Seen(Sent);
		Desk.Answered(Id, OkAt(Sent, EDeskTStatus::Received));
	}

	void Await(const FString& Id = TEXT("e1"))
	{
		Receive(Id);
		Desk.FetchEnded(Id, FDeskTFetch::MakeReady(TEXT("C:/cache/bundle.zip"), TEXT("2.0.0")));
		Desk.ImportOpened(Id);
		Desk.Answered(Id, OkAt(DeskTRow(Id, EDeskTStatus::Received), EDeskTStatus::AwaitingOptions));
	}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMantlePlaceExportDeskReceivingTest,
	"MantlePlace.ExportDesk.Receiving",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMantlePlaceExportDeskReceivingTest::RunTest(const FString& Parameters)
{
	{
		FDeskFixture Fixture;
		const FDeskTActions Actions = Fixture.Desk.Seen(DeskTRow(TEXT("e1"), EDeskTStatus::Sent));
		const FDeskTActions Advances = Of(Actions, EDeskTKind::Advance);
		TestEqual(TEXT("one report"), Advances.Num(), 1);
		if (Advances.Num() == 1)
		{
			TestTrue(TEXT("received"), Advances[0].Transition.Status == EDeskTStatus::Received);
		}
		TestEqual(TEXT("nothing fetched before the platform took it"), Of(Actions, EDeskTKind::FetchBundle).Num(), 0);
	}

	{
		FDeskFixture Fixture;
		TestEqual(TEXT("another connection"), Fixture.Desk.Seen(DeskTRow(TEXT("e1"), EDeskTStatus::Sent, TEXT("unreal-other"))).Num(), 0);
		TestEqual(TEXT("another host"), Fixture.Desk.Seen(DeskTRow(TEXT("e2"), EDeskTStatus::Sent, DeskTConnection, TEXT("revit"))).Num(), 0);
		TestEqual(TEXT("nothing held"), Fixture.Desk.InHand().Num(), 0);
	}

	{
		FDeskFixture Fixture;
		const FMantlePlaceHostExport Sent = DeskTRow(TEXT("e1"), EDeskTStatus::Sent);
		Fixture.Desk.Seen(Sent);
		TestEqual(TEXT("the change after the list"), Fixture.Desk.Seen(Sent).Num(), 0);
		Fixture.Desk.Answered(TEXT("e1"), OkAt(Sent, EDeskTStatus::Received));
		TestEqual(TEXT("its own echo"), Fixture.Desk.Seen(DeskTRow(TEXT("e1"), EDeskTStatus::Received)).Num(), 0);
		TestEqual(TEXT("a stale copy"), Fixture.Desk.Seen(Sent).Num(), 0);
	}

	{
		FDeskFixture Fixture;
		TestEqual(TEXT("imported is never picked up"), Fixture.Desk.Seen(DeskTRow(TEXT("e1"), EDeskTStatus::Imported)).Num(), 0);
		TestEqual(TEXT("nor later as sent"), Fixture.Desk.Seen(DeskTRow(TEXT("e1"), EDeskTStatus::Sent)).Num(), 0);
	}

	{
		FDeskFixture Fixture;
		const FMantlePlaceHostExport Sent = DeskTRow(TEXT("e1"), EDeskTStatus::Sent);
		Fixture.Desk.Seen(Sent);
		const FDeskTActions Actions = Fixture.Desk.Answered(TEXT("e1"), OkAt(Sent, EDeskTStatus::Received));
		TestEqual(TEXT("received answered: one fetch"), Of(Actions, EDeskTKind::FetchBundle).Num(), 1);
		TestTrue(TEXT("fetching"), Fixture.Desk.StageOf(TEXT("e1")) == EDeskTStage::Fetching);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMantlePlaceExportDeskLifecycleTest,
	"MantlePlace.ExportDesk.Lifecycle",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMantlePlaceExportDeskLifecycleTest::RunTest(const FString& Parameters)
{
	{
		FDeskFixture Fixture;
		Fixture.Receive();
		const FDeskTActions Opened = Fixture.Desk.FetchEnded(TEXT("e1"), FDeskTFetch::MakeReady(TEXT("C:/cache/bundle.zip"), TEXT("2.0.0")));
		const FDeskTActions Opens = Of(Opened, EDeskTKind::OpenImport);
		TestEqual(TEXT("one window"), Opens.Num(), 1);
		if (Opens.Num() == 1)
		{
			TestEqual(TEXT("on the cached zip"), Opens[0].ZipPath, FString(TEXT("C:/cache/bundle.zip")));
		}
		TestEqual(TEXT("not reported before the window is open"), Of(Opened, EDeskTKind::Advance).Num(), 0);
		TestTrue(
			TEXT("awaiting options once shown"),
			OnlyAdvance(Fixture.Desk.ImportOpened(TEXT("e1"))).Transition.Status == EDeskTStatus::AwaitingOptions);
	}

	{
		FDeskFixture Fixture;
		Fixture.Await();
		const FMantlePlaceHostExport Awaiting = DeskTRow(TEXT("e1"), EDeskTStatus::AwaitingOptions);

		const FMantlePlaceExportAction Start = OnlyAdvance(Fixture.Desk.ImportBegan(TEXT("e1")));
		TestTrue(TEXT("importing"), Start.Transition.Status == EDeskTStatus::Importing);
		TestFalse(TEXT("the first carries no progress"), Start.Transition.Progress.IsSet());
		Fixture.Desk.Answered(TEXT("e1"), OkAt(Awaiting, EDeskTStatus::Importing));

		*Fixture.Clock += 1000;
		TestEqual(TEXT("inside 2 seconds, nothing"), Fixture.Desk.ImportProgress(TEXT("e1"), 20).Num(), 0);
		*Fixture.Clock += 1500;
		const FMantlePlaceExportAction Progress = OnlyAdvance(Fixture.Desk.ImportProgress(TEXT("e1"), 30));
		TestEqual(TEXT("past 2 seconds, the percent"), Progress.Transition.Progress.Get(-1), 30);
		Fixture.Desk.Answered(TEXT("e1"), OkAt(Awaiting, EDeskTStatus::Importing));

		const FMantlePlaceExportAction Done = OnlyAdvance(Fixture.Desk.ImportEnded(TEXT("e1"), EMantlePlaceImportEnding::Imported, FString()));
		TestTrue(TEXT("imported"), Done.Transition.Status == EDeskTStatus::Imported);
		Fixture.Desk.Answered(TEXT("e1"), OkAt(Awaiting, EDeskTStatus::Imported));
		TestEqual(TEXT("and it is let go"), Fixture.Desk.InHand().Num(), 0);
	}

	{
		FDeskFixture Fixture;
		Fixture.Await();
		Fixture.Desk.ImportBegan(TEXT("e1"));
		*Fixture.Clock += 3000;
		TestEqual(TEXT("queued, not sent"), Of(Fixture.Desk.ImportProgress(TEXT("e1"), 10), EDeskTKind::Advance).Num(), 0);
		*Fixture.Clock += 3000;
		Fixture.Desk.ImportProgress(TEXT("e1"), 40);
		const FMantlePlaceExportAction Next = OnlyAdvance(
			Fixture.Desk.Answered(TEXT("e1"), OkAt(DeskTRow(TEXT("e1"), EDeskTStatus::AwaitingOptions), EDeskTStatus::Importing)));
		TestEqual(TEXT("the newest goes, the older is dropped"), Next.Transition.Progress.Get(-1), 40);
	}

	{
		FDeskFixture Fixture;
		Fixture.Await();
		const FMantlePlaceExportAction Cancelled = OnlyAdvance(
			Fixture.Desk.ImportEnded(TEXT("e1"), EMantlePlaceImportEnding::DismissedBeforeStart, FString()));
		TestTrue(TEXT("the window closed before Import reports cancelled"), Cancelled.Transition.Status == EDeskTStatus::Cancelled);
	}

	{
		FDeskFixture Fixture;
		Fixture.Receive();
		Fixture.Desk.FetchEnded(TEXT("e1"), FDeskTFetch::MakeReady(TEXT("z"), FString()));
		Fixture.Desk.ImportOpened(TEXT("e1"));
		TestEqual(
			TEXT("a dismissal before awaiting options landed is held"),
			Of(Fixture.Desk.ImportEnded(TEXT("e1"), EMantlePlaceImportEnding::DismissedBeforeStart, FString()), EDeskTKind::Advance).Num(),
			0);
		const FMantlePlaceExportAction Next = OnlyAdvance(
			Fixture.Desk.Answered(TEXT("e1"), OkAt(DeskTRow(TEXT("e1"), EDeskTStatus::Received), EDeskTStatus::AwaitingOptions)));
		TestTrue(TEXT("then sent, in order"), Next.Transition.Status == EDeskTStatus::Cancelled);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMantlePlaceExportDeskBuildingTest,
	"MantlePlace.ExportDesk.Building",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMantlePlaceExportDeskBuildingTest::RunTest(const FString& Parameters)
{
	{
		FDeskFixture Fixture;
		Fixture.Receive();
		const FDeskTActions Actions = Fixture.Desk.FetchBuilding(TEXT("e1"));
		TestTrue(TEXT("waiting_for_bundle"), OnlyAdvance(Actions).Transition.Status == EDeskTStatus::WaitingForBundle);
		const FDeskTActions Watches = Of(Actions, EDeskTKind::WatchOrder);
		TestEqual(TEXT("its order watched"), Watches.Num(), 1);
		if (Watches.Num() == 1)
		{
			TestEqual(TEXT("the right order"), Watches[0].OrderId, DeskTSampleOrder);
		}
		TestTrue(TEXT("building"), Fixture.Desk.StageOf(TEXT("e1")) == EDeskTStage::Building);
	}

	{
		FDeskFixture Fixture;
		Fixture.Receive();
		Fixture.Desk.FetchBuilding(TEXT("e1"));
		Fixture.Desk.Answered(TEXT("e1"), OkAt(DeskTRow(TEXT("e1"), EDeskTStatus::Received), EDeskTStatus::WaitingForBundle));
		Fixture.Desk.FetchEnded(TEXT("e1"), FDeskTFetch::MakeStillBuilding(TEXT("Still building.")));

		TestEqual(TEXT("not yet"), Fixture.Desk.OrderChanged(TEXT(R"j({"id":"ord-1","status":"paid","processing_phase":"building"})j")).Num(), 0);
		TestEqual(TEXT("another order is not this one"), Fixture.Desk.OrderChanged(TEXT(R"j({"id":"ord-other","status":"fulfilled"})j")).Num(), 0);

		const FDeskTActions Ready = Fixture.Desk.OrderChanged(TEXT(R"j({"id":"ord-1","status":"paid","processing_phase":"ready"})j"));
		TestEqual(TEXT("fetched again"), Of(Ready, EDeskTKind::FetchBundle).Num(), 1);

		const FDeskTActions Fetched = Fixture.Desk.FetchEnded(TEXT("e1"), FDeskTFetch::MakeReady(TEXT("z"), TEXT("2.0.0")));
		TestEqual(TEXT("the watch is dropped"), Of(Fetched, EDeskTKind::StopWatchingOrder).Num(), 1);
		TestEqual(TEXT("and the window opens"), Of(Fetched, EDeskTKind::OpenImport).Num(), 1);
		TestFalse(TEXT("nothing watched"), Fixture.Desk.WatchedOrder().IsSet());
	}

	{
		FDeskFixture Fixture;
		Fixture.Receive();
		Fixture.Desk.FetchBuilding(TEXT("e1"));
		TestEqual(
			TEXT("a ready row while the fetch still follows the build starts no second fetch"),
			Fixture.Desk.OrderChanged(TEXT(R"j({"id":"ord-1","status":"fulfilled"})j")).Num(),
			0);
	}

	{
		FDeskFixture Fixture;
		Fixture.Receive();
		Fixture.Desk.FetchBuilding(TEXT("e1"));
		Fixture.Desk.Answered(TEXT("e1"), OkAt(DeskTRow(TEXT("e1"), EDeskTStatus::Received), EDeskTStatus::WaitingForBundle));
		const FMantlePlaceExportAction Failed = OnlyAdvance(Fixture.Desk.OrderChanged(TEXT(R"j({"id":"ord-1","status":"refunded"})j")));
		TestTrue(TEXT("failed"), Failed.Transition.Status == EDeskTStatus::Failed);
		TestEqual(TEXT("bundle_unavailable"), Failed.Transition.Reason.Get(FString()), FString(FMantlePlaceExportReasons::BundleUnavailable()));
	}

	{
		FDeskFixture Listed;
		Listed.Receive();
		const FMantlePlaceExportAction Early = OnlyAdvance(Listed.Desk.FetchEnded(TEXT("e1"), FDeskTFetch::MakeUnreadable(TEXT("9.0.0"))));
		TestEqual(TEXT("from the listing"), Early.Transition.Reason.Get(FString()), FString(FMantlePlaceExportReasons::UnsupportedVersion()));
		TestTrue(TEXT("naming the version"), Early.Transition.Message.Get(FString()).Contains(TEXT("9.0.0")));

		FDeskFixture Late;
		Late.Receive();
		const FDeskTActions Actions = Late.Desk.FetchEnded(TEXT("e1"), FDeskTFetch::MakeReady(TEXT("z"), TEXT("9.0.0")));
		TestEqual(TEXT("no window"), Of(Actions, EDeskTKind::OpenImport).Num(), 0);
		TestEqual(
			TEXT("from the cached bundle"),
			OnlyAdvance(Actions).Transition.Reason.Get(FString()),
			FString(FMantlePlaceExportReasons::UnsupportedVersion()));
	}

	{
		FDeskFixture Fixture;
		Fixture.Receive();
		const FMantlePlaceExportAction Failed = OnlyAdvance(
			Fixture.Desk.FetchEnded(TEXT("e1"), FDeskTFetch::MakeFailed(FMantlePlaceExportReasons::DownloadFailed(), TEXT("No link."))));
		TestEqual(TEXT("the reason"), Failed.Transition.Reason.Get(FString()), FString(FMantlePlaceExportReasons::DownloadFailed()));
		TestEqual(TEXT("the message"), Failed.Transition.Message.Get(FString()), FString(TEXT("No link.")));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMantlePlaceExportDeskTurnTest,
	"MantlePlace.ExportDesk.Turn",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMantlePlaceExportDeskTurnTest::RunTest(const FString& Parameters)
{
	{
		FDeskFixture Fixture;
		Fixture.Await(TEXT("e1"));
		const FMantlePlaceHostExport Second = DeskTRow(TEXT("e2"), EDeskTStatus::Sent);
		const FDeskTActions Seen = Fixture.Desk.Seen(Second);
		TestTrue(TEXT("acknowledged at once, so the web does not fail it"), OnlyAdvance(Seen).Transition.Status == EDeskTStatus::Received);
		const FDeskTActions Answered = Fixture.Desk.Answered(TEXT("e2"), OkAt(Second, EDeskTStatus::Received));
		TestEqual(TEXT("not fetched while the first holds the turn"), Of(Answered, EDeskTKind::FetchBundle).Num(), 0);
		TestTrue(TEXT("queued"), Fixture.Desk.StageOf(TEXT("e2")) == EDeskTStage::Queued);

		const FDeskTActions Ended = Fixture.Desk.ImportEnded(TEXT("e1"), EMantlePlaceImportEnding::DismissedBeforeStart, FString());
		const FDeskTActions Fetches = Of(Ended, EDeskTKind::FetchBundle);
		TestEqual(TEXT("the first ending starts the second"), Fetches.Num(), 1);
		if (Fetches.Num() == 1)
		{
			TestEqual(TEXT("and it is the second"), Fetches[0].Export.Id, FString(TEXT("e2")));
		}
	}

	{
		FDeskFixture Fixture;
		Fixture.Receive();
		Fixture.Desk.FetchEnded(TEXT("e1"), FDeskTFetch::MakeReady(TEXT("z"), FString()));
		Fixture.Desk.ImportBusy(TEXT("e1"));
		TestTrue(TEXT("ready, waiting"), Fixture.Desk.StageOf(TEXT("e1")) == EDeskTStage::ReadyToOpen);
		const FDeskTActions Opens = Of(Fixture.Desk.TurnFree(), EDeskTKind::OpenImport);
		TestEqual(TEXT("opened when free"), Opens.Num(), 1);
		if (Opens.Num() == 1)
		{
			TestEqual(TEXT("on the same zip"), Opens[0].ZipPath, FString(TEXT("z")));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMantlePlaceExportDeskWebEndsTest,
	"MantlePlace.ExportDesk.WebEnds",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMantlePlaceExportDeskWebEndsTest::RunTest(const FString& Parameters)
{
	{
		FDeskFixture Fixture;
		Fixture.Await();
		const FDeskTActions Actions = Fixture.Desk.Seen(DeskTRow(TEXT("e1"), EDeskTStatus::Cancelled));
		const FDeskTActions Closes = Of(Actions, EDeskTKind::CloseImport);
		TestEqual(TEXT("closed"), Closes.Num(), 1);
		if (Closes.Num() == 1)
		{
			TestEqual(TEXT("the right window"), Closes[0].ExportId, FString(TEXT("e1")));
		}
		TestEqual(TEXT("nothing reported"), Of(Actions, EDeskTKind::Advance).Num(), 0);
		TestEqual(
			TEXT("the window's own close after it is ignored"),
			Fixture.Desk.ImportEnded(TEXT("e1"), EMantlePlaceImportEnding::DismissedBeforeStart, FString()).Num(),
			0);
	}

	{
		FDeskFixture Fixture;
		Fixture.Receive();
		Fixture.Desk.FetchBuilding(TEXT("e1"));
		const FDeskTActions Actions = Fixture.Desk.Seen(DeskTRow(TEXT("e1"), EDeskTStatus::Cancelled));
		TestEqual(TEXT("watch dropped"), Of(Actions, EDeskTKind::StopWatchingOrder).Num(), 1);
		TestEqual(TEXT("a late fetch opens nothing"), Fixture.Desk.FetchEnded(TEXT("e1"), FDeskTFetch::MakeReady(TEXT("z"), FString())).Num(), 0);
	}

	{
		FDeskFixture Fixture;
		Fixture.Receive();
		Fixture.Desk.FetchEnded(TEXT("e1"), FDeskTFetch::MakeReady(TEXT("z"), FString()));
		Fixture.Desk.ImportOpened(TEXT("e1"));
		const FDeskTActions Actions = Fixture.Desk.Answered(TEXT("e1"), Outcome(EMantlePlaceExportAdvanceOutcome::WebMovedFirst, TEXT("moved")));
		TestEqual(TEXT("its window closes"), Of(Actions, EDeskTKind::CloseImport).Num(), 1);
		TestEqual(TEXT("and nothing more is sent"), Of(Actions, EDeskTKind::Advance).Num(), 0);
		TestEqual(TEXT("let go"), Fixture.Desk.InHand().Num(), 0);
	}

	{
		FDeskFixture Fixture;
		Fixture.Await();
		Fixture.Desk.ImportBegan(TEXT("e1"));
		const FDeskTActions Actions = Fixture.Desk.Seen(DeskTRow(TEXT("e1"), EDeskTStatus::Failed));
		TestEqual(TEXT("a running import is not closed"), Of(Actions, EDeskTKind::CloseImport).Num(), 0);
		TestEqual(TEXT("let go"), Fixture.Desk.InHand().Num(), 0);
	}

	{
		FDeskFixture Fixture;
		Fixture.Receive();
		Fixture.Desk.FetchEnded(TEXT("e1"), FDeskTFetch::MakeFailed(FMantlePlaceExportReasons::DownloadFailed(), TEXT("x")));
		TestEqual(TEXT("our own failed report echoing back is ours"), Fixture.Desk.Seen(DeskTRow(TEXT("e1"), EDeskTStatus::Failed)).Num(), 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMantlePlaceExportDeskGivingUpTest,
	"MantlePlace.ExportDesk.GivingUp",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMantlePlaceExportDeskGivingUpTest::RunTest(const FString& Parameters)
{
	{
		FDeskFixture Fixture;
		Fixture.Desk.Seen(DeskTRow(TEXT("e1"), EDeskTStatus::Sent));
		const FDeskTAnswer Later = Outcome(EMantlePlaceExportAdvanceOutcome::RetryLater, TEXT("HTTP 500"));
		for (int32 Attempt = 1; Attempt < FMantlePlaceExportDesk::MaxAttempts; ++Attempt)
		{
			const FMantlePlaceExportAction Again = OnlyAdvance(Fixture.Desk.Answered(TEXT("e1"), Later));
			TestTrue(*FString::Printf(TEXT("attempt %d resends received"), Attempt + 1), Again.Transition.Status == EDeskTStatus::Received);
			TestEqual(*FString::Printf(TEXT("after %d x the delay"), Attempt), Again.DelayMs, FMantlePlaceExportDesk::RetryDelayMs * Attempt);
		}
		const FDeskTActions Last = Fixture.Desk.Answered(TEXT("e1"), Later);
		TestEqual(TEXT("no more tries"), Of(Last, EDeskTKind::Advance).Num(), 0);
		TestEqual(TEXT("given up"), Fixture.Desk.InHand().Num(), 0);
	}

	{
		FDeskFixture Fixture;
		Fixture.Desk.Seen(DeskTRow(TEXT("e1"), EDeskTStatus::Sent));
		const FMantlePlaceExportAction Again = OnlyAdvance(
			Fixture.Desk.Answered(TEXT("e1"), Outcome(EMantlePlaceExportAdvanceOutcome::RateLimited, TEXT("slow"), 5000)));
		TestEqual(TEXT("a 429 waits as the platform asks"), Again.DelayMs, static_cast<int64>(5000));
	}

	{
		FDeskFixture Fixture;
		Fixture.Receive();
		Fixture.Desk.FetchEnded(TEXT("e1"), FDeskTFetch::MakeReady(TEXT("z"), FString()));
		Fixture.Desk.ImportOpened(TEXT("e1"));
		const FDeskTActions Actions = Fixture.Desk.Answered(TEXT("e1"), Outcome(EMantlePlaceExportAdvanceOutcome::Rejected, TEXT("400")));
		TestEqual(TEXT("the import needs no platform"), Of(Actions, EDeskTKind::CloseImport).Num(), 0);
		TestEqual(TEXT("given up"), Fixture.Desk.InHand().Num(), 0);
	}

	{
		FDeskFixture Fixture;
		const FMantlePlaceExportAction Failed = OnlyAdvance(Fixture.Desk.Seen(DeskTRow(TEXT("e1"), EDeskTStatus::AwaitingOptions)));
		TestEqual(TEXT("export_lost"), Failed.Transition.Reason.Get(FString()), FString(FMantlePlaceExportReasons::ExportLost()));
	}

	{
		FDeskFixture Fixture;
		Fixture.Receive();
		Fixture.Desk.Reset();
		TestEqual(TEXT("dropped"), Fixture.Desk.InHand().Num(), 0);
		const FDeskTActions Again = Fixture.Desk.Seen(DeskTRow(TEXT("e1"), EDeskTStatus::Received));
		TestEqual(TEXT("not acknowledged twice"), Of(Again, EDeskTKind::Advance).Num(), 0);
		TestEqual(TEXT("fetched"), Of(Again, EDeskTKind::FetchBundle).Num(), 1);

		FDeskFixture Waiting;
		Waiting.Desk.Seen(DeskTRow(TEXT("e2"), EDeskTStatus::WaitingForBundle));
		TestEqual(TEXT("already waiting: no second waiting report"), Of(Waiting.Desk.FetchBuilding(TEXT("e2")), EDeskTKind::Advance).Num(), 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMantlePlaceExportDeskEndingTest,
	"MantlePlace.ExportDesk.Ending",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMantlePlaceExportDeskEndingTest::RunTest(const FString& Parameters)
{
	{
		FDeskFixture Fixture;
		Fixture.Await();
		Fixture.Desk.ImportBegan(TEXT("e1"));
		Fixture.Desk.Answered(TEXT("e1"), OkAt(DeskTRow(TEXT("e1"), EDeskTStatus::AwaitingOptions), EDeskTStatus::Importing));
		const FMantlePlaceExportAction Failed = OnlyAdvance(
			Fixture.Desk.ImportEnded(TEXT("e1"), EMantlePlaceImportEnding::Failed, TEXT("The terrain step threw.")));
		TestEqual(TEXT("import_failed"), Failed.Transition.Reason.Get(FString()), FString(FMantlePlaceExportReasons::ImportFailed()));
		TestEqual(TEXT("its words"), Failed.Transition.Message.Get(FString()), FString(TEXT("The terrain step threw.")));
	}

	{
		FDeskFixture Fixture;
		Fixture.Await();
		Fixture.Desk.ImportBegan(TEXT("e1"));
		Fixture.Desk.Answered(TEXT("e1"), OkAt(DeskTRow(TEXT("e1"), EDeskTStatus::AwaitingOptions), EDeskTStatus::Importing));
		const FMantlePlaceExportAction Failed = OnlyAdvance(
			Fixture.Desk.ImportEnded(TEXT("e1"), EMantlePlaceImportEnding::CancelledWhileRunning, FString()));
		TestEqual(TEXT("import_cancelled"), Failed.Transition.Reason.Get(FString()), FString(FMantlePlaceExportReasons::ImportCancelled()));
		TestTrue(
			TEXT("a move the contract allows"),
			FMantlePlaceExportLifecycle::Check(EDeskTStatus::Importing, Failed.Transition).IsEmpty());
	}

	{
		FDeskFixture Fixture;
		Fixture.Receive();
		Fixture.Desk.FetchEnded(TEXT("e1"), FDeskTFetch::MakeReady(TEXT("z"), FString()));
		const FMantlePlaceExportAction Failed = OnlyAdvance(
			Fixture.Desk.ImportRefused(TEXT("e1"), FMantlePlaceExportReasons::NoDocument(), TEXT("Open a project.")));
		TestEqual(TEXT("no_document"), Failed.Transition.Reason.Get(FString()), FString(FMantlePlaceExportReasons::NoDocument()));
	}

	{
		TestEqual(TEXT("dismissed before start"), FMantlePlaceImportEndings::Of(false, false, false), EMantlePlaceImportEnding::DismissedBeforeStart);
		TestEqual(TEXT("cancelled while running"), FMantlePlaceImportEndings::Of(false, true, true), EMantlePlaceImportEnding::CancelledWhileRunning);
		TestEqual(TEXT("failed"), FMantlePlaceImportEndings::Of(true, true, false), EMantlePlaceImportEnding::Failed);
		TestEqual(TEXT("imported"), FMantlePlaceImportEndings::Of(false, true, false), EMantlePlaceImportEnding::Imported);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMantlePlaceExportDeskSmallRulesTest,
	"MantlePlace.ExportDesk.SmallRules",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMantlePlaceExportDeskSmallRulesTest::RunTest(const FString& Parameters)
{
	const FRegexPattern Pattern(FMantlePlaceExportLifecycle::ReasonPattern());
	for (const FString& Reason : FMantlePlaceExportReasons::All())
	{
		FRegexMatcher Matcher(Pattern, Reason);
		TestTrue(*FString::Printf(TEXT("%s is a code"), *Reason), Matcher.FindNext());
		TestFalse(*FString::Printf(TEXT("%s is not the web's"), *Reason), FMantlePlaceExportLifecycle::WebOnlyReasons().Contains(Reason));
		TestTrue(
			*FString::Printf(TEXT("%s is allowed from importing"), *Reason),
			FMantlePlaceExportLifecycle::Check(
				EDeskTStatus::Importing,
				FMantlePlaceExportTransitions::Failed(Reason, TOptional<FString>(TEXT("x")))).IsEmpty());
	}
	TestEqual(TEXT("twelve reasons"), FMantlePlaceExportReasons::All().Num(), 12);

	using O = FMantlePlaceOrderRows;
	TestEqual(TEXT("an id"), O::IdOf(TEXT(R"j({"id":"ord-9","status":"paid"})j")), FString(TEXT("ord-9")));
	TestTrue(TEXT("a fulfilled row is ready"), O::Classify(TEXT(R"j({"status":"fulfilled"})j")) == EMantlePlaceOrderReadiness::Ready);
	TestTrue(TEXT("a paid, building row is building"), O::Classify(TEXT(R"j({"status":"paid","processing_phase":"building"})j")) == EMantlePlaceOrderReadiness::Building);
	for (const FString& Status : O::UnavailableStatuses())
	{
		const FString DeskTRow = FString::Printf(TEXT("{\"status\":\"%s\"}"), *Status);
		TestTrue(*FString::Printf(TEXT("%s is unavailable"), *Status), O::Classify(DeskTRow) == EMantlePlaceOrderReadiness::Unavailable);
	}
	return true;
}

#endif

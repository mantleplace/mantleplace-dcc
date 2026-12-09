// Copyright 2026 Mantle Place LLC. Licensed under the Apache License, Version 2.0.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "MantlePlaceArtifactHandler.h"
#include "MantlePlaceEditorSettings.h"
#include "MantlePlaceFoliageScatter.h"
#include "MantlePlaceImportOrchestration.h"
#include "MantlePlaceTreePointsLogic.h"
#include "MantlePlaceTreeScatterSettings.h"

#include "Engine/DataTable.h"
#include "PCGGraph.h"
#include "PCGNode.h"
#include "UObject/Package.h"

namespace MantlePlaceScatterSettingsTest
{
UMantlePlaceTreeScatterSettings* ScatterNode(UPCGGraph* Graph)
{
	if (Graph == nullptr)
	{
		return nullptr;
	}
	for (UPCGNode* Node : Graph->GetNodes())
	{
		if (UMantlePlaceTreeScatterSettings* Settings = Cast<UMantlePlaceTreeScatterSettings>(Node->GetSettings()))
		{
			return Settings;
		}
	}
	return nullptr;
}

UPCGGraph* Rebuild(const UMantlePlaceEditorSettings& Settings, UDataTable* Table, const TCHAR* AssetName)
{
	MantlePlaceFoliageScatter::FInputs Inputs;
	Inputs.TreePoints = Table;
	MantlePlaceFoliageScatter::ApplySettings(Inputs, Settings);
	FString Error;
	return MantlePlaceFoliageScatter::BuildGraph(TEXT("/Temp/MantlePlaceScatterSettingsTest"), AssetName, Inputs, Error);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMantlePlaceScatterSettingsTest,
	"MantlePlace.Import.ScatterSettings",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMantlePlaceScatterSettingsTest::RunTest(const FString& Parameters)
{
	using namespace MantlePlaceScatterSettingsTest;

	{
		const UMantlePlaceEditorSettings* Project = GetDefault<UMantlePlaceEditorSettings>();
		const UMantlePlaceTreeScatterSettings* Node = GetDefault<UMantlePlaceTreeScatterSettings>();
		TestEqual(TEXT("the excluded classes default to the node's"), Project->FoliageExcludedLandCoverClasses, Node->ExcludedLandCoverClasses);
		TestEqual(TEXT("the minimum canopy height defaults to the node's"), Project->FoliageMinCanopyHeightM, Node->MinCanopyHeightM);
		TestEqual(TEXT("the full-density canopy height defaults to the node's"), Project->FoliageFullDensityCanopyHeightM, Node->FullDensityCanopyHeightM);
		TestEqual(TEXT("the density defaults to the node's"), Project->FoliageDensityScale, Node->DensityScale);
		TestFalse(TEXT("splitting buildings into actors is off by default"), Project->bSplitBuildingsIntoActors);
		TestFalse(TEXT("the scatter is off by default"), Project->bGenerateFoliageScatter);
	}

	UDataTable* Table = NewObject<UDataTable>(GetTransientPackage(), NAME_None, RF_Transient);
	Table->RowStruct = FMantlePlaceTreePointRow::StaticStruct();

	UMantlePlaceEditorSettings* Settings = NewObject<UMantlePlaceEditorSettings>(GetTransientPackage(), NAME_None, RF_Transient);
	Settings->FoliageExcludedLandCoverClasses = { 50, 70, 80 };
	Settings->FoliageMinCanopyHeightM = 1.5;
	Settings->FoliageFullDensityCanopyHeightM = 6.0;
	Settings->FoliageDensityScale = 0.25;

	UMantlePlaceTreeScatterSettings* First = ScatterNode(Rebuild(*Settings, Table, TEXT("PCG_ScatterSettingsFirst")));
	if (!TestNotNull(TEXT("the graph holds the scatter node"), First))
	{
		return false;
	}
	TestEqual(TEXT("a changed excluded class reaches the node"), First->ExcludedLandCoverClasses, TArray<int32>({ 50, 70, 80 }));
	TestEqual(TEXT("a changed density reaches the node"), First->DensityScale, 0.25);
	TestEqual(TEXT("a changed minimum canopy height reaches the node"), First->MinCanopyHeightM, 1.5);
	TestEqual(TEXT("a changed full-density canopy height reaches the node"), First->FullDensityCanopyHeightM, 6.0);

	First->DensityScale = 1.0;
	First->ExcludedLandCoverClasses.Empty();

	UMantlePlaceTreeScatterSettings* Second = ScatterNode(Rebuild(*Settings, Table, TEXT("PCG_ScatterSettingsSecond")));
	if (!TestNotNull(TEXT("the second rebuild holds the scatter node"), Second))
	{
		return false;
	}
	TestEqual(TEXT("a second rebuild keeps the excluded classes"), Second->ExcludedLandCoverClasses, TArray<int32>({ 50, 70, 80 }));
	TestEqual(TEXT("a second rebuild keeps the density, whatever the node was edited to"), Second->DensityScale, 0.25);

	TestTrue(TEXT("the node's tooltip says edits on it are rebuilt away"),
		Second->GetNodeTooltipText().ToString().Contains(TEXT("rebuilt away")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMantlePlaceScatterOffNoticeTest,
	"MantlePlace.Import.ScatterOffNotice",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMantlePlaceScatterOffNoticeTest::RunTest(const FString& Parameters)
{
	const FString Notice = FMantlePlaceTreePointsLogic::ScatterOffNotice(1234, TEXT("DT_TreePoints"));
	TestTrue(TEXT("the notice says the scatter is off"), Notice.Contains(TEXT("Foliage scatter is off")));
	TestTrue(TEXT("the notice gives the tree-point count"), Notice.Contains(TEXT("1234 tree points")));
	TestTrue(TEXT("the notice names the table"), Notice.Contains(TEXT("DT_TreePoints")));
	TestTrue(TEXT("the notice says where to turn it on"), Notice.Contains(TEXT("Project Settings > Plugins > Mantle Place > Foliage")));

	const FMantlePlaceImportSelection Off = FMantlePlaceImportSelection::FromMode(EMantlePlaceImportMode::Both, false);
	const FMantlePlaceImportSelection On = FMantlePlaceImportSelection::FromMode(EMantlePlaceImportMode::Both, true);
	TArray<FString> OffLog;
	TestTrue(TEXT("with the scatter off the import announces it"),
		MantlePlaceImportOrchestration::AnnounceScatterOff(Off, 1234, TEXT("DT_TreePoints"), OffLog));
	TestEqual(TEXT("the import log gains exactly the notice"), OffLog.Num(), 1);
	TestTrue(TEXT("the import summary, which is the joined log, carries the tree-point count"),
		FString::Join(OffLog, TEXT("\n")).Contains(TEXT("1234 tree points")));

	TArray<FString> OnLog;
	TestFalse(TEXT("with the scatter on nothing is announced"),
		MantlePlaceImportOrchestration::AnnounceScatterOff(On, 1234, TEXT("DT_TreePoints"), OnLog));
	TestTrue(TEXT("with the scatter on the log stays empty"), OnLog.IsEmpty());
	return true;
}

#endif

// Copyright 2026 Mantle Place LLC. Licensed under the Apache License, Version 2.0.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "MantlePlaceArtifactHandler.h"
#include "MantlePlaceFoliageScatterLogic.h"
#include "MantlePlaceFoliageVolume.h"
#include "MantlePlaceHandover.h"
#include "MantlePlaceImportManifest.h"
#include "MantlePlaceImportNaming.h"
#include "MantlePlaceImportOrchestration.h"
#include "MantlePlaceImportTiming.h"
#include "MantlePlaceLandcoverTypes.h"
#include "MantlePlaceOdblLogic.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "DataLayer/DataLayerEditorSubsystem.h"
#include "Editor.h"
#include "Engine/DataTable.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "PCGComponent.h"

class UPCGComponent;

namespace MantlePlaceWorldPartitionFoliageTest
{
void SetAoi(FMantlePlaceVaultManifest& Manifest);
bool IsWaterTexel(int32 Column, int32 Row);
UTexture2D* MakeRaster(UObject* Outer, const TCHAR* Name, ETextureSourceFormat Format, EMantlePlaceCoverageMapping Mapping,
	TFunctionRef<uint16(int32, int32)> Sample);
UDataTable* MakeTable(UObject* Outer);
bool PumpUntilGenerated(UWorld* World, UPCGComponent* Component);
}

namespace MantlePlaceArtifacts
{
TUniquePtr<IMantlePlaceArtifactHandler> MakeFoliageScatter();
}

namespace MantlePlaceMappedTreesHandoverTest
{
using namespace MantlePlaceWorldPartitionFoliageTest;
using MantlePlaceFoliageScatterLogic::FTreePoint;

const FString Identity = TEXT("eeeeeeee-7777");
const FString ContentRoot = TEXT("/Temp/MantlePlaceMappedTreesTest");
const FString VegetationPath = TEXT("Basemap/Vegetation.gpkg");
constexpr double AoiCm = 40000.0;

FTreePoint Mapped(const FVector& Position, bool bShrub, float HeightCm = 0.0f)
{
	FTreePoint Point;
	Point.PositionCm = Position;
	Point.bShrub = bShrub;
	Point.bMapped = true;
	Point.bGroundKnown = true;
	Point.HeightCm = HeightCm;
	Point.Leaf = MantlePlaceFoliageScatterLogic::ELeafType::Broadleaved;
	return Point;
}

TArray<FTreePoint> MappedPoints()
{
	return {
		Mapped(FVector(-18750.0, -18750.0, 0.0), false, 900.0f),
		Mapped(FVector(-18550.0, -16250.0, 0.0), false),
		Mapped(FVector(-17500.0, -17500.0, 0.0), true),
		Mapped(FVector(-7500.0, -17500.0, 0.0), false),
	};
}

AMantlePlaceFoliageVolume* Import(UWorld* World, const TArray<FTreePoint>& Points, TArray<FString>& Log)
{
	UPackage* Outer = GetTransientPackage();
	FMantlePlaceVaultManifest Manifest;
	SetAoi(Manifest);
	if (!Points.IsEmpty())
	{
		Manifest.Vegetation.bPresent = true;
		Manifest.Vegetation.Path = VegetationPath;
		FMantlePlaceFileLicensing Terms;
		Terms.Role = EMantlePlaceOdblRole::Database;
		Terms.License = TEXT("ODbL-1.0");
		Manifest.FileLicensing.Add(VegetationPath, Terms);
	}
	FMantlePlaceImportResult Result;
	MantlePlaceImportTiming::FTimeline Timeline;
	Timeline.Start();
	const FMantlePlaceImportSelection Selection = FMantlePlaceImportSelection::FromMode(EMantlePlaceImportMode::Landscape, true);
	FMantlePlaceImportContext Context(World, Manifest, nullptr, Selection, Timeline, Result, Log);
	Context.Identity = Identity;
	Context.ContentRoot = ContentRoot;
	Context.DestPackagePath = MantlePlaceImportNaming::ImportRoot(ContentRoot, Identity);
	Context.Family = EMantlePlaceLayerFamily::Foliage;
	Context.TreePointsTable = MakeTable(Outer);
	Context.MappedTrees = Points;
	Context.CoverageTextures.Add(TEXT("water_mask"), MakeRaster(Outer, TEXT("T_WaterMaskMappedTest"), TSF_G8,
		EMantlePlaceCoverageMapping::Mask, [](int32 Column, int32 Row) -> uint16 { return IsWaterTexel(Column, Row) ? 255 : 0; }));
	Context.CoverageTextures.Add(TEXT("worldcover"), MakeRaster(Outer, TEXT("T_WorldCoverMappedTest"), TSF_G8,
		EMantlePlaceCoverageMapping::Legend, [](int32, int32) -> uint16 { return 10; }));
	Context.CoverageTextures.Add(TEXT("canopy_height"), MakeRaster(Outer, TEXT("T_CanopyHeightMappedTest"), TSF_G16,
		EMantlePlaceCoverageMapping::Scale, [](int32, int32) -> uint16 { return 40000; }));

	TUniquePtr<IMantlePlaceArtifactHandler> Handler = MantlePlaceArtifacts::MakeFoliageScatter();
	Handler->Import(Context);
	for (TActorIterator<AMantlePlaceFoliageVolume> It(World); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

AActor* FindLabelled(UWorld* World, const FString& Label)
{
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (IsValid(*It) && It->GetActorLabel() == Label)
		{
			return *It;
		}
	}
	return nullptr;
}

TArray<FVector2D> Locations(UWorld* World, const AActor* Only, const AActor* Except)
{
	TArray<FVector2D> Out;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (!IsValid(*It) || (Only != nullptr && *It != Only) || (Except != nullptr && *It == Except))
		{
			continue;
		}
		TArray<UInstancedStaticMeshComponent*> Components;
		It->GetComponents(Components);
		for (const UInstancedStaticMeshComponent* Component : Components)
		{
			for (int32 Index = 0; Index < Component->GetInstanceCount(); ++Index)
			{
				FTransform Transform;
				Component->GetInstanceTransform(Index, Transform, true);
				Out.Add(FVector2D(FMath::RoundToDouble(Transform.GetLocation().X), FMath::RoundToDouble(Transform.GetLocation().Y)));
			}
		}
	}
	Out.Sort([](const FVector2D& A, const FVector2D& B) { return A.X != B.X ? A.X < B.X : A.Y < B.Y; });
	return Out;
}

TArray<FVector2D> OffWaterTablePoints()
{
	TArray<FVector2D> Out;
	const double Texel = AoiCm / 8.0;
	for (double North = -AoiCm / 2 + 1250.0; North < AoiCm / 2; North += 2500.0)
	{
		for (double East = -AoiCm / 2 + 1250.0; East < AoiCm / 2; East += 2500.0)
		{
			const int32 Row = FMath::FloorToInt32((AoiCm / 2 - North) / Texel);
			const int32 Column = FMath::FloorToInt32((East + AoiCm / 2) / Texel);
			if (!IsWaterTexel(Column, Row))
			{
				Out.Add(FVector2D(North, East));
			}
		}
	}
	Out.Sort([](const FVector2D& A, const FVector2D& B) { return A.X != B.X ? A.X < B.X : A.Y < B.Y; });
	return Out;
}

int32 InFolder(UWorld* World, const FName& Folder)
{
	int32 Count = 0;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		Count += IsValid(*It) && It->GetFolderPath() == Folder ? 1 : 0;
	}
	return Count;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMantlePlaceMappedTreesHandoverTest,
	"MantlePlace.Import.MappedTreesHandover",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMantlePlaceMappedTreesHandoverTest::RunTest(const FString& Parameters)
{
	using namespace MantlePlaceMappedTreesHandoverTest;

	if (GEditor == nullptr || UDataLayerEditorSubsystem::Get() == nullptr)
	{
		AddInfo(TEXT("No editor: the mapped-trees handover needs an editor world. Skipped."));
		return true;
	}

	const TArray<FVector2D> Expected = OffWaterTablePoints();
	const FName OdblFolder(*MantlePlaceImportNaming::OdblFolder(Identity));
	const FString MappedLabel = MantlePlaceImportNaming::ActorLabel(MantlePlaceImportNaming::EActorKind::MappedTrees, Identity);

	for (const bool bPartitioned : { false, true })
	{
		const FString Pass = bPartitioned ? TEXT("partitioned") : TEXT("non-partitioned");
		for (const bool bWithFile : { false, true })
		{
			const FString Case = FString::Printf(TEXT("%s, %s"), *Pass, bWithFile ? TEXT("with mapped trees") : TEXT("without the file"));
			UWorld::InitializationValues IVS;
			IVS.CreateWorldPartition(bPartitioned).EnableWorldPartitionStreaming(bPartitioned);
			UWorld* World = UWorld::CreateWorld(EWorldType::Editor, false,
				FName(*FString::Printf(TEXT("MantlePlaceMappedTreesTestWorld_%s_%s"), bPartitioned ? TEXT("WP") : TEXT("Flat"), bWithFile ? TEXT("Mapped") : TEXT("Plain"))),
				nullptr, true, ERHIFeatureLevel::Num, &IVS);
			if (!TestNotNull(*FString::Printf(TEXT("%s: a throwaway world"), *Case), World))
			{
				return false;
			}

			TArray<FString> Log;
			AMantlePlaceFoliageVolume* Volume = Import(World, bWithFile ? MappedPoints() : TArray<FTreePoint>(), Log);
			if (!TestNotNull(*FString::Printf(TEXT("%s: the scatter spawns its volume (log: %s)"), *Case, *FString::Join(Log, TEXT(" | "))), Volume))
			{
				World->DestroyWorld(false);
				continue;
			}
			TestTrue(*FString::Printf(TEXT("%s: generation finishes"), *Case), PumpUntilGenerated(World, Volume->Pcg));
			AActor* MappedActor = FindLabelled(World, MappedLabel);

			if (!bWithFile)
			{
				TestNull(*FString::Printf(TEXT("%s: no mapped-trees actor"), *Case), MappedActor);
				TestEqual(*FString::Printf(TEXT("%s: the same instances as before: every table point off water, and only those"), *Case),
					Locations(World, nullptr, nullptr), Expected);
				TestEqual(*FString::Printf(TEXT("%s: nothing in the ODbL folder"), *Case), InFolder(World, OdblFolder), 0);
				World->DestroyWorld(false);
				continue;
			}

			if (!TestNotNull(*FString::Printf(TEXT("%s: the mapped trees are placed (log: %s)"), *Case, *FString::Join(Log, TEXT(" | "))), MappedActor))
			{
				World->DestroyWorld(false);
				continue;
			}
			TestTrue(*FString::Printf(TEXT("%s: the mapped trees are tagged ODbL"), *Case), MappedActor->Tags.Contains(MantlePlaceImportNaming::OdblTag()));
			TestEqual(*FString::Printf(TEXT("%s: and sit in the order's ODbL folder"), *Case), MappedActor->GetFolderPath(), OdblFolder);
			TestFalse(*FString::Printf(TEXT("%s: the canopy scatter is not ODbL"), *Case), Volume->Tags.Contains(MantlePlaceImportNaming::OdblTag()));

			const TArray<FVector2D> MappedInstances = Locations(World, MappedActor, nullptr);
			TestEqual(*FString::Printf(TEXT("%s: every mapped point stands, the one on water included"), *Case), MappedInstances.Num(), MappedPoints().Num());
			TestTrue(*FString::Printf(TEXT("%s: a mapped tree stands at its trunk"), *Case), MappedInstances.Contains(FVector2D(-7500.0, -17500.0)));

			TArray<FVector2D> Displaced = { FVector2D(-18750.0, -18750.0), FVector2D(-18750.0, -16250.0) };
			TArray<FVector2D> ExpectedCanopy = Expected;
			for (const FVector2D& Point : Displaced)
			{
				TestTrue(*FString::Printf(TEXT("%s: fixture: (%.0f, %.0f) is a canopy point"), *Case, Point.X, Point.Y), ExpectedCanopy.Remove(Point) == 1);
			}
			TestEqual(*FString::Printf(TEXT("%s: the canopy points within a mapped crown are not placed, and every other is"), *Case),
				Locations(World, nullptr, MappedActor), ExpectedCanopy);

			const FMantlePlaceHandoverReport Report = MantlePlaceHandover::Prepare(World);
			TestTrue(*FString::Printf(TEXT("%s: the mapped trees are removed (%s)"), *Case, *Report.Summary()), Report.Removed.Contains(MappedLabel));
			TestEqual(*FString::Printf(TEXT("%s: the scatter is regenerated"), *Case), Report.Rescattered.Num(), 1);
			TestTrue(*FString::Printf(TEXT("%s: the regeneration finishes"), *Case), PumpUntilGenerated(World, Volume->Pcg));
			TestNull(*FString::Printf(TEXT("%s: no mapped instance remains"), *Case), FindLabelled(World, MappedLabel));
			TestEqual(*FString::Printf(TEXT("%s: the ODbL folder is empty"), *Case), InFolder(World, OdblFolder), 0);
			TestEqual(*FString::Printf(TEXT("%s: the displaced canopy points are placed: every table point off water stands"), *Case),
				Locations(World, nullptr, nullptr), Expected);

			MantlePlaceImportTiming::FTimeline Timeline;
			Timeline.Start();
			MantlePlaceImportOrchestration::ReplacePriorActors(World, Identity, Timeline);
			World->DestroyWorld(false);
		}
	}
	return true;
}

#endif

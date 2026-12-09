// Copyright 2026 Mantle Place LLC. Licensed under the Apache License, Version 2.0.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "MantlePlaceImportManifest.h"
#include "MantlePlaceMappedTreesGpkg.h"
#include "MantlePlaceTreePointsLogic.h"

#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "SQLiteDatabase.h"
#include "SQLitePreparedStatement.h"

namespace MantlePlaceMappedTreesGpkgTest
{
void PutU32(TArray<uint8>& Out, uint32 Value)
{
	for (int32 Index = 0; Index < 4; ++Index)
	{
		Out.Add(static_cast<uint8>((Value >> (8 * Index)) & 0xFF));
	}
}

void PutDouble(TArray<uint8>& Out, double Value)
{
	uint64 Bits = 0;
	FMemory::Memcpy(&Bits, &Value, sizeof(double));
	for (int32 Index = 0; Index < 8; ++Index)
	{
		Out.Add(static_cast<uint8>((Bits >> (8 * Index)) & 0xFF));
	}
}

TArray<uint8> Header(int32 EnvelopeIndicator = 0)
{
	TArray<uint8> Out = { 'G', 'P', 0, static_cast<uint8>(1 | (EnvelopeIndicator << 1)) };
	PutU32(Out, 32615);
	Out.AddZeroed(EnvelopeIndicator == 1 ? 32 : (EnvelopeIndicator == 2 ? 48 : 0));
	return Out;
}

TArray<uint8> PointBlob(const FVector& Point, bool bWithZ, int32 EnvelopeIndicator = 0)
{
	TArray<uint8> Blob = Header(EnvelopeIndicator);
	Blob.Add(1);
	PutU32(Blob, bWithZ ? 1001u : 1u);
	PutDouble(Blob, Point.X);
	PutDouble(Blob, Point.Y);
	if (bWithZ)
	{
		PutDouble(Blob, Point.Z);
	}
	return Blob;
}

TArray<uint8> LineBlob()
{
	TArray<uint8> Blob = Header();
	Blob.Add(1);
	PutU32(Blob, 2u);
	PutU32(Blob, 2u);
	for (const double Value : { 1.0, 2.0, 3.0, 4.0 })
	{
		PutDouble(Blob, Value);
	}
	return Blob;
}

struct FRow
{
	TArray<uint8> Geometry;
	FString LeafType;
	double HeightM = 0.0;
	bool bHeight = false;
};

bool AddLayer(FSQLiteDatabase& Database, const FString& Layer, const TArray<FRow>& Rows, bool bColumns = true)
{
	bool bOk = Database.Execute(*FString::Printf(TEXT("CREATE TABLE \"%s\" (fid INTEGER PRIMARY KEY AUTOINCREMENT, geom BLOB, id TEXT, \"class\" TEXT%s)"),
			*Layer, bColumns ? TEXT(", leaf_type TEXT, height_m REAL") : TEXT("")))
		&& Database.Execute(*FString::Printf(TEXT("INSERT INTO gpkg_contents VALUES ('%s', 'features', '%s', 32615)"), *Layer, *Layer))
		&& Database.Execute(*FString::Printf(TEXT("INSERT INTO gpkg_geometry_columns VALUES ('%s', 'geom', 'POINT', 32615, 1, 0)"), *Layer));
	FSQLitePreparedStatement Insert = Database.PrepareStatement(bColumns
		? *FString::Printf(TEXT("INSERT INTO \"%s\" (geom, leaf_type, height_m) VALUES (?, ?, ?)"), *Layer)
		: *FString::Printf(TEXT("INSERT INTO \"%s\" (geom) VALUES (?)"), *Layer));
	bOk = bOk && Insert.IsValid();
	for (const FRow& Row : Rows)
	{
		if (!bOk)
		{
			break;
		}
		Insert.Reset();
		Insert.ClearBindings();
		bOk = Insert.SetBindingValueByIndex(1, TArrayView<const uint8>(Row.Geometry));
		if (bColumns)
		{
			bOk = bOk && (Row.LeafType.IsEmpty() ? Insert.SetBindingValueByIndex(2) : Insert.SetBindingValueByIndex(2, Row.LeafType))
				&& (Row.bHeight ? Insert.SetBindingValueByIndex(3, Row.HeightM) : Insert.SetBindingValueByIndex(3));
		}
		bOk = bOk && Insert.Execute();
	}
	return bOk;
}

bool BuildGpkg(const FString& Path, TFunctionRef<bool(FSQLiteDatabase&)> Layers)
{
	FSQLiteDatabase Database;
	if (!Database.Open(*Path, ESQLiteDatabaseOpenMode::ReadWriteCreate))
	{
		return false;
	}
	const bool bOk = Database.Execute(TEXT("CREATE TABLE gpkg_contents (table_name TEXT PRIMARY KEY, data_type TEXT NOT NULL, identifier TEXT, srs_id INTEGER)"))
		&& Database.Execute(TEXT("CREATE TABLE gpkg_geometry_columns (table_name TEXT NOT NULL, column_name TEXT NOT NULL, geometry_type_name TEXT NOT NULL, srs_id INTEGER NOT NULL, z TINYINT NOT NULL, m TINYINT NOT NULL)"))
		&& Layers(Database);
	Database.Close();
	return bOk;
}

FString ScratchPath()
{
	return FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectIntermediateDir(), TEXT("MantlePlace"), TEXT("tests"),
		FString::Printf(TEXT("MappedTreesGpkgTest-%s.gpkg"), *FGuid::NewGuid().ToString(EGuidFormats::Digits))));
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMantlePlaceMappedTreesGpkgTest,
	"MantlePlace.Import.MappedTreesGpkg",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMantlePlaceMappedTreesGpkgTest::RunTest(const FString& Parameters)
{
	using namespace MantlePlaceMappedTreesGpkgTest;
	const FString Path = ScratchPath();
	const bool bBuilt = BuildGpkg(Path, [](FSQLiteDatabase& Database)
	{
		return AddLayer(Database, TEXT("trees"), {
				FRow{ PointBlob(FVector(500100.0, 4980200.0, 301.5), true), TEXT("broadleaved"), 14.0, true },
				FRow{ PointBlob(FVector(500050.0, 4980050.0, 0.0), false, 1), TEXT("needleleaved"), 0.0, false },
				FRow{ LineBlob(), FString(), 0.0, false },
				FRow{ PointBlob(FVector(500000.0, 4980000.0, 300.0), true, 2), FString(), -3.0, true } })
			&& AddLayer(Database, TEXT("shrubs"), { FRow{ PointBlob(FVector(499990.0, 4980010.0, 299.0), true), TEXT("mixed"), 1.5, true } })
			&& AddLayer(Database, TEXT("rows"), { FRow{ PointBlob(FVector(500000.0, 4980000.0, 300.0), true) } }, false)
			&& AddLayer(Database, TEXT("areas"), { FRow{ PointBlob(FVector(500000.0, 4980000.0, 300.0), true) } }, false);
	});
	TArray<uint8> Bytes;
	const bool bLoaded = bBuilt && FFileHelper::LoadFileToArray(Bytes, *Path);
	IFileManager::Get().Delete(*Path, false, true, true);
	if (!TestTrue(TEXT("fixture: a GeoPackage with trees, shrubs, rows and areas"), bLoaded))
	{
		return false;
	}

	TArray<FMantlePlaceMappedTreeRow> Rows;
	int32 Unreadable = 0;
	FString Error;
	TestTrue(TEXT("the file reads"), FMantlePlaceMappedTreesGpkg::ReadBytes(Bytes, Rows, Unreadable, Error));
	TestEqual(TEXT("only the trees and shrubs layers' points are read: rows and areas are not placed"), Rows.Num(), 4);
	TestEqual(TEXT("a feature that is not a point is counted, not read"), Unreadable, 1);
	if (Rows.Num() == 4)
	{
		TestEqual(TEXT("easting"), Rows[0].Easting, 500100.0);
		TestEqual(TEXT("northing"), Rows[0].Northing, 4980200.0);
		TestEqual(TEXT("elevation"), Rows[0].Elevation, 301.5);
		TestTrue(TEXT("a 3D point states its ground"), Rows[0].bHasElevation);
		TestEqual(TEXT("leaf type"), Rows[0].LeafType, FString(TEXT("broadleaved")));
		TestEqual(TEXT("height_m"), Rows[0].HeightM, 14.0);
		TestFalse(TEXT("a tree is not a shrub"), Rows[0].bShrub);
		TestFalse(TEXT("a 2D point states no ground"), Rows[1].bHasElevation);
		TestEqual(TEXT("an envelope is skipped"), Rows[1].Easting, 500050.0);
		TestEqual(TEXT("no height_m is no height"), Rows[1].HeightM, 0.0);
		TestEqual(TEXT("a negative height_m is no height"), Rows[2].HeightM, 0.0);
		TestTrue(TEXT("the shrubs layer's points are shrubs"), Rows[3].bShrub);

		const TArray<MantlePlaceFoliageScatterLogic::FTreePoint> Points = FMantlePlaceTreePointsLogic::MappedPoints(
			Rows, 500000.0, 4980000.0, [](const FVector& Local) { return Local + FVector(0.0, 0.0, 7.0); });
		TestEqual(TEXT("one point per row"), Points.Num(), 4);
		TestEqual(TEXT("north becomes X, east Y, both from the origin, in cm"), Points[0].PositionCm, FVector(20000.0, 10000.0, 30150.0 + 7.0));
		TestTrue(TEXT("every point is mapped"), Points[0].bMapped && Points[3].bMapped);
		TestEqual(TEXT("height in cm"), Points[0].HeightCm, 1400.0f);
		TestEqual(TEXT("leaf type read"), Points[0].Leaf, MantlePlaceFoliageScatterLogic::ELeafType::Broadleaved);
		TestEqual(TEXT("needleleaved read"), Points[1].Leaf, MantlePlaceFoliageScatterLogic::ELeafType::Needleleaved);
		TestEqual(TEXT("an unknown leaf type stays unknown"), Points[3].Leaf, MantlePlaceFoliageScatterLogic::ELeafType::Unknown);
		TestTrue(TEXT("a 3D point's ground is known"), Points[0].bGroundKnown);
		TestFalse(TEXT("a 2D point's ground is found in the level"), Points[1].bGroundKnown);
		TestTrue(TEXT("a shrub stays a shrub"), Points[3].bShrub);
	}

	const FString OnlyShrubs = ScratchPath();
	BuildGpkg(OnlyShrubs, [](FSQLiteDatabase& Database)
	{
		return AddLayer(Database, TEXT("shrubs"), { FRow{ PointBlob(FVector(1.0, 2.0, 3.0), true) } });
	});
	TArray<uint8> ShrubBytes;
	FFileHelper::LoadFileToArray(ShrubBytes, *OnlyShrubs);
	IFileManager::Get().Delete(*OnlyShrubs, false, true, true);
	TestTrue(TEXT("a file with no trees layer reads"), FMantlePlaceMappedTreesGpkg::ReadBytes(ShrubBytes, Rows, Unreadable, Error));
	TestEqual(TEXT("and gives its shrubs"), Rows.Num(), 1);

	TArray<uint8> NotGpkg = { 1, 2, 3 };
	TestFalse(TEXT("a file that is not a GeoPackage is refused"), FMantlePlaceMappedTreesGpkg::ReadBytes(NotGpkg, Rows, Unreadable, Error));
	return true;
}

#endif

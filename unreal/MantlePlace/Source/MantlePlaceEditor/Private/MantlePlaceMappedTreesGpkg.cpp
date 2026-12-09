// Copyright 2026 Mantle Place LLC. Licensed under the Apache License, Version 2.0.

#include "MantlePlaceMappedTreesGpkg.h"

#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "SQLiteDatabase.h"
#include "SQLitePreparedStatement.h"

namespace MantlePlaceMappedTreesRead
{
constexpr uint32 WkbPoint = 1;

bool ReadU32(const TArray<uint8>& Blob, int64& Pos, bool bLittle, uint32& Out)
{
	if (Pos + 4 > Blob.Num())
	{
		return false;
	}
	Out = 0;
	for (int32 Index = 0; Index < 4; ++Index)
	{
		Out |= static_cast<uint32>(Blob[Pos + (bLittle ? Index : 3 - Index)]) << (8 * Index);
	}
	Pos += 4;
	return true;
}

bool ReadDouble(const TArray<uint8>& Blob, int64& Pos, bool bLittle, double& Out)
{
	if (Pos + 8 > Blob.Num())
	{
		return false;
	}
	uint64 Bits = 0;
	for (int32 Index = 0; Index < 8; ++Index)
	{
		Bits |= static_cast<uint64>(Blob[Pos + (bLittle ? Index : 7 - Index)]) << (8 * Index);
	}
	Pos += 8;
	FMemory::Memcpy(&Out, &Bits, sizeof(double));
	return true;
}

FString QuoteIdentifier(const FString& Name)
{
	return TEXT("\"") + Name.Replace(TEXT("\""), TEXT("\"\"")) + TEXT("\"");
}

bool FindGeometryColumn(FSQLiteDatabase& Database, const FString& Layer, FString& OutColumn, bool& OutFound, FString& OutError)
{
	OutFound = false;
	FSQLitePreparedStatement Query = Database.PrepareStatement(
		TEXT("SELECT g.table_name, g.column_name FROM gpkg_contents c "
			 "JOIN gpkg_geometry_columns g ON g.table_name = c.table_name WHERE c.data_type = 'features'"));
	if (!Query.IsValid())
	{
		OutError = TEXT("the file is not a GeoPackage (it has no gpkg_contents and gpkg_geometry_columns tables).");
		return false;
	}
	for (;;)
	{
		const ESQLitePreparedStatementStepResult Step = Query.Step();
		if (Step == ESQLitePreparedStatementStepResult::Done)
		{
			return true;
		}
		if (Step != ESQLitePreparedStatementStepResult::Row)
		{
			OutError = TEXT("the GeoPackage's table list could not be read.");
			return false;
		}
		FString Table;
		Query.GetColumnValueByIndex(0, Table);
		if (Table.Equals(Layer, ESearchCase::IgnoreCase))
		{
			Query.GetColumnValueByIndex(1, OutColumn);
			OutFound = true;
			return true;
		}
	}
}

bool ReadLayer(FSQLiteDatabase& Database, const FString& Layer, bool bShrub, TArray<FMantlePlaceMappedTreeRow>& OutRows, int32& OutRowsUnreadable, FString& OutError)
{
	FString GeometryColumn;
	bool bFound = false;
	if (!FindGeometryColumn(Database, Layer, GeometryColumn, bFound, OutError))
	{
		return false;
	}
	if (!bFound)
	{
		return true;
	}
	FSQLitePreparedStatement Rows = Database.PrepareStatement(*FString::Printf(TEXT("SELECT * FROM %s"), *QuoteIdentifier(Layer)));
	if (!Rows.IsValid())
	{
		OutError = FString::Printf(TEXT("layer \"%s\" could not be read."), *Layer);
		return false;
	}
	for (;;)
	{
		const ESQLitePreparedStatementStepResult Step = Rows.Step();
		if (Step == ESQLitePreparedStatementStepResult::Done)
		{
			return true;
		}
		if (Step != ESQLitePreparedStatementStepResult::Row)
		{
			OutError = FString::Printf(TEXT("layer \"%s\" stopped reading partway."), *Layer);
			return false;
		}
		TArray<uint8> Blob;
		FVector Point = FVector::ZeroVector;
		bool bHasZ = false;
		FString GeometryError;
		if (!Rows.GetColumnValueByName(*GeometryColumn, Blob) || !FMantlePlaceMappedTreesGpkg::DecodePoint(Blob, Point, bHasZ, GeometryError))
		{
			++OutRowsUnreadable;
			continue;
		}
		FMantlePlaceMappedTreeRow& Row = OutRows.AddDefaulted_GetRef();
		Row.Easting = Point.X;
		Row.Northing = Point.Y;
		Row.Elevation = Point.Z;
		Row.bHasElevation = bHasZ;
		Row.bShrub = bShrub;
		Rows.GetColumnValueByName(TEXT("leaf_type"), Row.LeafType);
		double Height = 0.0;
		if (Rows.GetColumnValueByName(TEXT("height_m"), Height) && FMath::IsFinite(Height) && Height > 0.0)
		{
			Row.HeightM = Height;
		}
	}
}
}

using namespace MantlePlaceMappedTreesRead;

bool FMantlePlaceMappedTreesGpkg::DecodePoint(const TArray<uint8>& Blob, FVector& OutPoint, bool& OutHasZ, FString& OutError)
{
	OutHasZ = false;
	if (Blob.Num() < 8 || Blob[0] != 'G' || Blob[1] != 'P')
	{
		OutError = TEXT("geometry has no GeoPackage header.");
		return false;
	}
	const uint8 Flags = Blob[3];
	if ((Flags & 0x20) != 0)
	{
		OutError = TEXT("geometry uses the GeoPackage extended binary form, which this reader does not read.");
		return false;
	}
	if ((Flags & 0x10) != 0)
	{
		OutError = TEXT("geometry is empty.");
		return false;
	}
	int64 Pos = 8;
	switch ((Flags >> 1) & 0x07)
	{
	case 0: break;
	case 1: Pos += 32; break;
	case 2:
	case 3: Pos += 48; break;
	case 4: Pos += 64; break;
	default:
		OutError = TEXT("geometry states an envelope this reader does not know.");
		return false;
	}
	if (Pos + 5 > Blob.Num() || Blob[Pos] > 1)
	{
		OutError = TEXT("geometry has no valid byte-order marker.");
		return false;
	}
	const bool bLittle = Blob[Pos] == 1;
	++Pos;
	uint32 RawType = 0;
	ReadU32(Blob, Pos, bLittle, RawType);
	bool bHasZ = (RawType & 0x80000000u) != 0;
	bool bHasM = (RawType & 0x40000000u) != 0;
	const bool bHasSrid = (RawType & 0x20000000u) != 0;
	uint32 Type = RawType & 0x1FFFFFFFu;
	if (Type >= 1000)
	{
		const uint32 Dimension = Type / 1000;
		bHasZ = bHasZ || Dimension == 1 || Dimension == 3;
		bHasM = bHasM || Dimension == 2 || Dimension == 3;
		Type %= 1000;
	}
	if (Type != WkbPoint)
	{
		OutError = FString::Printf(TEXT("geometry type %u is not a point."), RawType);
		return false;
	}
	if (bHasSrid)
	{
		Pos += 4;
	}
	double X = 0.0, Y = 0.0, Z = 0.0;
	if (!ReadDouble(Blob, Pos, bLittle, X) || !ReadDouble(Blob, Pos, bLittle, Y) || (bHasZ && !ReadDouble(Blob, Pos, bLittle, Z)))
	{
		OutError = TEXT("point is cut off before its coordinates.");
		return false;
	}
	if (!FMath::IsFinite(X) || !FMath::IsFinite(Y))
	{
		OutError = TEXT("point is empty.");
		return false;
	}
	OutHasZ = bHasZ && FMath::IsFinite(Z);
	OutPoint = FVector(X, Y, OutHasZ ? Z : 0.0);
	return true;
}

bool FMantlePlaceMappedTreesGpkg::ReadFile(const FString& GpkgFilePath, TArray<FMantlePlaceMappedTreeRow>& OutRows, int32& OutRowsUnreadable, FString& OutError)
{
	OutRows.Reset();
	OutRowsUnreadable = 0;
	FSQLiteDatabase Database;
	if (!Database.Open(*GpkgFilePath, ESQLiteDatabaseOpenMode::ReadOnly))
	{
		OutError = TEXT("the file could not be opened as a SQLite database.");
		return false;
	}
	const bool bRead = ReadLayer(Database, TreesLayer(), false, OutRows, OutRowsUnreadable, OutError)
		&& ReadLayer(Database, ShrubsLayer(), true, OutRows, OutRowsUnreadable, OutError);
	Database.Close();
	if (!bRead)
	{
		OutRows.Reset();
	}
	return bRead;
}

bool FMantlePlaceMappedTreesGpkg::ReadBytes(const TArray<uint8>& GpkgBytes, TArray<FMantlePlaceMappedTreeRow>& OutRows, int32& OutRowsUnreadable, FString& OutError)
{
	const FString ScratchPath = FPaths::ConvertRelativePathToFull(FPaths::Combine(
		FPaths::ProjectIntermediateDir(), TEXT("MantlePlace"),
		FString::Printf(TEXT("MappedTrees-%s.gpkg"), *FGuid::NewGuid().ToString(EGuidFormats::Digits))));
	ON_SCOPE_EXIT
	{
		IFileManager::Get().Delete(*ScratchPath, false, true, true);
	};
	if (!FFileHelper::SaveArrayToFile(GpkgBytes, *ScratchPath))
	{
		OutRows.Reset();
		OutRowsUnreadable = 0;
		OutError = FString::Printf(TEXT("the GeoPackage could not be written to %s to be read."), *ScratchPath);
		return false;
	}
	return ReadFile(ScratchPath, OutRows, OutRowsUnreadable, OutError);
}

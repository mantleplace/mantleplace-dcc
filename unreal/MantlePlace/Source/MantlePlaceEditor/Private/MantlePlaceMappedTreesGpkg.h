// Copyright 2026 Mantle Place LLC. Licensed under the Apache License, Version 2.0.

#pragma once

#include "CoreMinimal.h"

struct FMantlePlaceMappedTreeRow
{
	double Easting = 0.0;
	double Northing = 0.0;
	double Elevation = 0.0;
	bool bHasElevation = false;
	bool bShrub = false;
	FString LeafType;
	double HeightM = 0.0;
};

struct FMantlePlaceMappedTreesGpkg
{
	static const TCHAR* TreesLayer() { return TEXT("trees"); }
	static const TCHAR* ShrubsLayer() { return TEXT("shrubs"); }

	static bool ReadBytes(const TArray<uint8>& GpkgBytes, TArray<FMantlePlaceMappedTreeRow>& OutRows, int32& OutRowsUnreadable, FString& OutError);

	static bool ReadFile(const FString& GpkgFilePath, TArray<FMantlePlaceMappedTreeRow>& OutRows, int32& OutRowsUnreadable, FString& OutError);

	static bool DecodePoint(const TArray<uint8>& Blob, FVector& OutPoint, bool& OutHasZ, FString& OutError);
};

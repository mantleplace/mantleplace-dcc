// Copyright 2026 Mantle Place LLC. Licensed under the Apache License, Version 2.0.

#pragma once

#include "CoreMinimal.h"

#include "MantlePlaceFoliageScatterLogic.h"
#include "MantlePlaceTreeScatterSettings.h"

class AActor;
class AMantlePlaceFoliageVolume;
class UDataTable;
class UPCGGraph;
class UTexture2D;
class UMantlePlaceEditorSettings;
class UWorld;

namespace MantlePlaceFoliageScatter
{
struct FInputs
{
	UDataTable* TreePoints = nullptr;
	UTexture2D* CanopyHeight = nullptr;
	UTexture2D* WaterMask = nullptr;
	UTexture2D* LandCover = nullptr;
	FVector2D AoiSizeCm = FVector2D::ZeroVector;
	double GroundMinZCm = 0.0;
	double GroundMaxZCm = 0.0;
	TArray<FSoftObjectPath> TreeMeshes;
	TArray<FSoftObjectPath> ShrubMeshes;
	TArray<int32> ExcludedLandCoverClasses = { 70, 80 };
	double MinCanopyHeightM = 0.5;
	double FullDensityCanopyHeightM = 3.0;
	double DensityScale = 1.0;
	TArray<MantlePlaceFoliageScatterLogic::FTreePoint> MappedPoints;
	TArray<FMantlePlaceMappedCrown> MappedCrowns;
	TArray<FSoftObjectPath> BroadleavedTreeMeshes;
	TArray<FSoftObjectPath> NeedleleavedTreeMeshes;
	TArray<FSoftObjectPath> BroadleavedShrubMeshes;
	TArray<FSoftObjectPath> NeedleleavedShrubMeshes;
	double MappedTreeDefaultHeightM = 10.0;
	double MappedShrubDefaultHeightM = 2.0;
	double MappedCrownRadiusPerHeight = UMantlePlaceTreeScatterSettings::DefaultMappedCrownRadiusPerHeight;
};

struct FMappedPlacement
{
	AActor* Actor = nullptr;
	TArray<FMantlePlaceMappedCrown> Crowns;
	int32 Placed = 0;
	int32 OutsideAoi = 0;
	int32 NoGround = 0;
	int32 NoMesh = 0;
};

void ApplySettings(FInputs& Inputs, const UMantlePlaceEditorSettings& Settings);

FMappedPlacement PlaceMapped(UWorld* World, const FInputs& Inputs);

bool ReleaseMappedCrowns(AMantlePlaceFoliageVolume* Volume);

UPCGGraph* BuildGraph(const FString& PackagePath, const FString& AssetName, const FInputs& Inputs, FString& OutError);

AMantlePlaceFoliageVolume* SpawnVolume(UWorld* World, const FInputs& Inputs);

void Generate(AMantlePlaceFoliageVolume* Volume, UPCGGraph* Graph);

TArray<AActor*> CleanupGenerated(UWorld* World, const TArray<AActor*>& Actors);

bool HoldsNothing(const AActor* Actor);

int32 DestroyEmptyPartitionActors(UWorld* World, const TArray<AActor*>& PartitionActors);
}

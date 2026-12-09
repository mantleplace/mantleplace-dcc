// Copyright 2026 Mantle Place LLC. Licensed under the Apache License, Version 2.0.

#include "MantlePlaceFoliageScatter.h"

#include "MantlePlaceEditorSettings.h"
#include "MantlePlaceFoliageVolume.h"
#include "MantlePlaceTreeScatterSettings.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Components/BoxComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Elements/IO/PCGDataTableElement.h"
#include "Elements/PCGStaticMeshSpawner.h"
#include "Engine/DataTable.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Grid/PCGPartitionActor.h"
#include "MeshSelectors/PCGMeshSelectorByAttribute.h"
#include "PCGCommon.h"
#include "PCGComponent.h"
#include "PCGGraph.h"
#include "PCGNode.h"
#include "Subsystems/PCGSubsystem.h"
#include "UObject/Package.h"

namespace MantlePlaceFoliageScatter
{
void ApplySettings(FInputs& Inputs, const UMantlePlaceEditorSettings& Settings)
{
	Inputs.TreeMeshes = Settings.FoliageTreeMeshes;
	Inputs.ShrubMeshes = Settings.FoliageShrubMeshes;
	Inputs.ExcludedLandCoverClasses = Settings.FoliageExcludedLandCoverClasses;
	Inputs.MinCanopyHeightM = Settings.FoliageMinCanopyHeightM;
	Inputs.FullDensityCanopyHeightM = Settings.FoliageFullDensityCanopyHeightM;
	Inputs.DensityScale = Settings.FoliageDensityScale;
	Inputs.BroadleavedTreeMeshes = Settings.FoliageBroadleavedTreeMeshes;
	Inputs.NeedleleavedTreeMeshes = Settings.FoliageNeedleleavedTreeMeshes;
	Inputs.BroadleavedShrubMeshes = Settings.FoliageBroadleavedShrubMeshes;
	Inputs.NeedleleavedShrubMeshes = Settings.FoliageNeedleleavedShrubMeshes;
	Inputs.MappedTreeDefaultHeightM = Settings.FoliageMappedTreeDefaultHeightM;
	Inputs.MappedShrubDefaultHeightM = Settings.FoliageMappedShrubDefaultHeightM;
	Inputs.MappedCrownRadiusPerHeight = Settings.FoliageMappedCrownRadiusPerHeight;
}

namespace
{
struct FLoadedMesh
{
	UStaticMesh* Mesh = nullptr;
	FBox Bounds = FBox(ForceInit);
};

TArray<FLoadedMesh> LoadMeshes(const TArray<FSoftObjectPath>& Paths)
{
	TArray<FLoadedMesh> Out;
	for (const FSoftObjectPath& Path : Paths)
	{
		if (UStaticMesh* Mesh = TSoftObjectPtr<UStaticMesh>(Path).LoadSynchronous())
		{
			Out.Add(FLoadedMesh{ Mesh, Mesh->GetBoundingBox() });
		}
	}
	return Out;
}

const TArray<FSoftObjectPath>& MeshPaths(const FInputs& Inputs, MantlePlaceFoliageScatterLogic::EMeshList List)
{
	using MantlePlaceFoliageScatterLogic::EMeshList;
	switch (List)
	{
	case EMeshList::Shrub: return Inputs.ShrubMeshes;
	case EMeshList::BroadleavedTree: return Inputs.BroadleavedTreeMeshes;
	case EMeshList::NeedleleavedTree: return Inputs.NeedleleavedTreeMeshes;
	case EMeshList::BroadleavedShrub: return Inputs.BroadleavedShrubMeshes;
	case EMeshList::NeedleleavedShrub: return Inputs.NeedleleavedShrubMeshes;
	default: return Inputs.TreeMeshes;
	}
}

UMantlePlaceTreeScatterSettings* ScatterNodeOf(UPCGGraph* Graph)
{
	if (Graph == nullptr)
	{
		return nullptr;
	}
	for (UPCGNode* Node : Graph->GetNodes())
	{
		if (UMantlePlaceTreeScatterSettings* Settings = Node != nullptr ? Cast<UMantlePlaceTreeScatterSettings>(Node->GetSettings()) : nullptr)
		{
			return Settings;
		}
	}
	return nullptr;
}
}

FMappedPlacement PlaceMapped(UWorld* World, const FInputs& Inputs)
{
	using namespace MantlePlaceFoliageScatterLogic;
	FMappedPlacement Result;
	if (World == nullptr || Inputs.MappedPoints.IsEmpty())
	{
		return Result;
	}

	MantlePlaceFoliageScatterLogic::FInputs Logic;
	Logic.AoiSizeCm = Inputs.AoiSizeCm;
	FString Why;
	if (Inputs.CanopyHeight != nullptr)
	{
		MantlePlaceTreeScatter::ReadCoverageRaster(TSoftObjectPtr<UTexture2D>(Inputs.CanopyHeight), Logic.CanopyHeight, Why);
	}
	const FParams Params;

	TMap<EMeshList, TArray<FLoadedMesh>> Loaded;
	for (const EMeshList List : { EMeshList::Tree, EMeshList::Shrub, EMeshList::BroadleavedTree, EMeshList::NeedleleavedTree,
			 EMeshList::BroadleavedShrub, EMeshList::NeedleleavedShrub })
	{
		Loaded.Add(List, LoadMeshes(MeshPaths(Inputs, List)));
	}

	TMap<UStaticMesh*, TArray<FTransform>> Instances;
	for (const FTreePoint& Point : Inputs.MappedPoints)
	{
		if (Judge(Point, Logic, Params, nullptr) != EVerdict::Keep)
		{
			++Result.OutsideAoi;
			continue;
		}
		const double DefaultCm = (Point.bShrub ? Inputs.MappedShrubDefaultHeightM : Inputs.MappedTreeDefaultHeightM) * 100.0;
		const double HeightCm = MappedHeightCm(Point, Logic, DefaultCm);
		const EMeshList List = ChooseMeshList(Point.bShrub, Point.Leaf,
			[&Loaded](EMeshList Candidate) { return !Loaded.FindChecked(Candidate).IsEmpty(); });
		const TArray<FLoadedMesh>& Meshes = Loaded.FindChecked(List);
		const int32 Pick = PickMesh(Point.PositionCm, Meshes.Num(), Params.Seed);
		if (Pick == INDEX_NONE || HeightCm <= 0.0)
		{
			++Result.NoMesh;
			continue;
		}
		double GroundZ = Point.PositionCm.Z;
		if (!Point.bGroundKnown)
		{
			FHitResult Hit;
			if (!World->LineTraceSingleByChannel(Hit, FVector(Point.PositionCm.X, Point.PositionCm.Y, 1.0e6),
				FVector(Point.PositionCm.X, Point.PositionCm.Y, -1.0e6), ECC_WorldStatic))
			{
				++Result.NoGround;
				continue;
			}
			GroundZ = Hit.ImpactPoint.Z;
		}
		Instances.FindOrAdd(Meshes[Pick].Mesh).Add(InstanceTransform(Point, HeightCm, GroundZ, Meshes[Pick].Bounds, Params.Seed));
		FMantlePlaceMappedCrown& Crown = Result.Crowns.AddDefaulted_GetRef();
		Crown.PositionCm = FVector2D(Point.PositionCm.X, Point.PositionCm.Y);
		Crown.HeightCm = HeightCm;
		++Result.Placed;
	}
	if (Instances.IsEmpty())
	{
		return Result;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AActor* Actor = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, SpawnParams);
	if (Actor == nullptr)
	{
		Result.Placed = 0;
		Result.Crowns.Reset();
		return Result;
	}
	USceneComponent* Root = NewObject<USceneComponent>(Actor, TEXT("Root"), RF_Transactional);
	Root->SetMobility(EComponentMobility::Static);
	Actor->SetRootComponent(Root);
	Actor->AddInstanceComponent(Root);
	Root->RegisterComponent();
	for (TPair<UStaticMesh*, TArray<FTransform>>& Pair : Instances)
	{
		UHierarchicalInstancedStaticMeshComponent* Component =
			NewObject<UHierarchicalInstancedStaticMeshComponent>(Actor, NAME_None, RF_Transactional);
		Component->SetMobility(EComponentMobility::Static);
		Component->SetStaticMesh(Pair.Key);
		Component->SetupAttachment(Root);
		Actor->AddInstanceComponent(Component);
		Component->RegisterComponent();
		Component->AddInstances(Pair.Value, false, true);
	}
	Result.Actor = Actor;
	return Result;
}

bool ReleaseMappedCrowns(AMantlePlaceFoliageVolume* Volume)
{
	UPCGComponent* Component = Volume != nullptr ? Volume->Pcg.Get() : nullptr;
	UMantlePlaceTreeScatterSettings* Node = Component != nullptr ? ScatterNodeOf(Component->GetGraph()) : nullptr;
	if (Node == nullptr || Node->MappedCrowns.IsEmpty())
	{
		return false;
	}
	Node->Modify();
	Node->MappedCrowns.Empty();
	Node->MarkPackageDirty();
	return true;
}

UPCGGraph* BuildGraph(const FString& PackagePath, const FString& AssetName, const FInputs& Inputs, FString& OutError)
{
	if (Inputs.TreePoints == nullptr)
	{
		OutError = TEXT("no tree-points table to bind");
		return nullptr;
	}
	UPackage* Package = CreatePackage(*(PackagePath / AssetName));
	UPCGGraph* Graph = NewObject<UPCGGraph>(Package, FName(*AssetName), RF_Public | RF_Standalone | RF_Transactional);

	UPCGLoadDataTableSettings* LoadSettings = nullptr;
	UPCGNode* Load = Graph->AddNodeOfType(LoadSettings);
	LoadSettings->DataTable = Inputs.TreePoints;
	LoadSettings->bSynchronousLoad = true;

	UMantlePlaceTreeScatterSettings* ScatterSettings = nullptr;
	UPCGNode* Scatter = Graph->AddNodeOfType(ScatterSettings);
	ScatterSettings->CanopyHeight = Inputs.CanopyHeight;
	ScatterSettings->WaterMask = Inputs.WaterMask;
	ScatterSettings->LandCover = Inputs.LandCover;
	ScatterSettings->AoiSizeCm = Inputs.AoiSizeCm;
	ScatterSettings->ExcludedLandCoverClasses = Inputs.ExcludedLandCoverClasses;
	ScatterSettings->MinCanopyHeightM = Inputs.MinCanopyHeightM;
	ScatterSettings->FullDensityCanopyHeightM = Inputs.FullDensityCanopyHeightM;
	ScatterSettings->DensityScale = Inputs.DensityScale;
	ScatterSettings->MappedCrowns = Inputs.MappedCrowns;
	ScatterSettings->MappedCrownRadiusPerHeight = Inputs.MappedCrownRadiusPerHeight;
	for (const FSoftObjectPath& Path : Inputs.TreeMeshes)
	{
		ScatterSettings->TreeMeshes.Add(TSoftObjectPtr<UStaticMesh>(Path));
	}
	for (const FSoftObjectPath& Path : Inputs.ShrubMeshes)
	{
		ScatterSettings->ShrubMeshes.Add(TSoftObjectPtr<UStaticMesh>(Path));
	}

	UPCGStaticMeshSpawnerSettings* SpawnerSettings = nullptr;
	UPCGNode* Spawner = Graph->AddNodeOfType(SpawnerSettings);
	SpawnerSettings->SetMeshSelectorType(UPCGMeshSelectorByAttribute::StaticClass());
	if (UPCGMeshSelectorByAttribute* Selector = Cast<UPCGMeshSelectorByAttribute>(SpawnerSettings->MeshSelectorParameters))
	{
		Selector->AttributeName = ScatterSettings->MeshAttribute;
	}
	SpawnerSettings->bSynchronousLoad = true;

#if WITH_EDITOR
	Load->SetNodePosition(0, 0);
	Scatter->SetNodePosition(400, 0);
	Spawner->SetNodePosition(800, 0);
#endif

	if (Graph->AddEdge(Load, PCGPinConstants::DefaultOutputLabel, Scatter, PCGPinConstants::DefaultInputLabel) == nullptr
		|| Graph->AddEdge(Scatter, PCGPinConstants::DefaultOutputLabel, Spawner, PCGPinConstants::DefaultInputLabel) == nullptr)
	{
		OutError = TEXT("the graph's nodes did not connect");
		return nullptr;
	}

	FAssetRegistryModule::AssetCreated(Graph);
	Graph->MarkPackageDirty();
	return Graph;
}

AMantlePlaceFoliageVolume* SpawnVolume(UWorld* World, const FInputs& Inputs)
{
	if (World == nullptr)
	{
		return nullptr;
	}
	constexpr double MarginCm = 10000.0;
	const bool bKnownRange = Inputs.GroundMaxZCm > Inputs.GroundMinZCm;
	const double MinZ = bKnownRange ? Inputs.GroundMinZCm - MarginCm : -100000.0;
	const double MaxZ = bKnownRange ? Inputs.GroundMaxZCm + MarginCm : 100000.0;

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AMantlePlaceFoliageVolume* Volume = World->SpawnActor<AMantlePlaceFoliageVolume>(
		FVector(0.0, 0.0, (MinZ + MaxZ) * 0.5), FRotator::ZeroRotator, Params);
	if (Volume == nullptr)
	{
		return nullptr;
	}
	Volume->Bounds->SetBoxExtent(FVector(Inputs.AoiSizeCm.X * 0.5, Inputs.AoiSizeCm.Y * 0.5, (MaxZ - MinZ) * 0.5));
	return Volume;
}

void Generate(AMantlePlaceFoliageVolume* Volume, UPCGGraph* Graph)
{
	if (Volume == nullptr || Volume->Pcg == nullptr || Graph == nullptr)
	{
		return;
	}
	Volume->Pcg->SetIsPartitioned(UWorld::IsPartitionedWorld(Volume->GetWorld()));
	Volume->Pcg->SetGraph(Graph);
	Volume->Pcg->GenerateLocal(true);
}

TArray<AActor*> CleanupGenerated(UWorld* World, const TArray<AActor*>& Actors)
{
	TArray<AActor*> PartitionActors;
	UPCGSubsystem* Subsystem = UPCGSubsystem::GetInstance(World);
	for (AActor* Actor : Actors)
	{
		const AMantlePlaceFoliageVolume* Volume = Cast<AMantlePlaceFoliageVolume>(Actor);
		UPCGComponent* Component = Volume != nullptr ? Volume->Pcg.Get() : nullptr;
		if (Component == nullptr)
		{
			continue;
		}
		if (Subsystem != nullptr)
		{
			for (const TObjectPtr<APCGPartitionActor>& PartitionActor : Subsystem->GetPCGComponentPartitionActorMappings(Component))
			{
				if (PartitionActor != nullptr)
				{
					PartitionActors.AddUnique(PartitionActor.Get());
				}
			}
		}
		Component->CleanupLocalImmediate(true, true);
		for (AActor* PartitionActor : PartitionActors)
		{
			Cast<APCGPartitionActor>(PartitionActor)->RemoveGraphInstance(Component);
		}
	}
	return PartitionActors;
}

bool HoldsNothing(const AActor* Actor)
{
	const APCGPartitionActor* PartitionActor = Cast<APCGPartitionActor>(Actor);
	return IsValid(PartitionActor) && !PartitionActor->HasLocalPCGComponents() && !PartitionActor->HasGraphInstances();
}

int32 DestroyEmptyPartitionActors(UWorld* World, const TArray<AActor*>& PartitionActors)
{
	int32 Destroyed = 0;
	for (AActor* Actor : PartitionActors)
	{
		if (!HoldsNothing(Actor))
		{
			continue;
		}
		World->EditorDestroyActor(Actor, true);
		++Destroyed;
	}
	return Destroyed;
}
}

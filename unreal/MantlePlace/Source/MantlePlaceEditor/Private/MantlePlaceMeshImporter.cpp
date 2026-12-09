// Copyright 2026 Mantle Place LLC. Licensed under the Apache License, Version 2.0.

#include "MantlePlaceMeshImporter.h"

#include "MantlePlaceBuildingSplitLogic.h"
#include "MantlePlaceImportManifest.h"
#include "MantlePlaceImportNaming.h"

#include "AssetImportTask.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetToolsModule.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/CollisionProfile.h"
#include "Engine/World.h"
#include "IAssetTools.h"
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"
#include "Modules/ModuleManager.h"
#include "PhysicsEngine/BodySetup.h"
#include "UObject/Package.h"
#include "UObject/UObjectGlobals.h"

namespace MantlePlaceMeshImporter
{
	static UStaticMesh* ImportGlbAsset(const FString& GlbFile, const FString& DestPath, FString& OutError)
	{
		FAssetToolsModule& Module = FModuleManager::LoadModuleChecked<FAssetToolsModule>(TEXT("AssetTools"));

		UAssetImportTask* Task = NewObject<UAssetImportTask>();
		Task->Filename = GlbFile;
		Task->DestinationPath = DestPath;
		Task->DestinationName = MantlePlaceImportNaming::StaticMeshName(GlbFile);
		Task->bAutomated = true;
		Task->bReplaceExisting = true;
		Task->bSave = false;

		TArray<UAssetImportTask*> Tasks;
		Tasks.Add(Task);
		Module.Get().ImportAssetTasks(Tasks);

		TArray<UObject*> Imported;
		for (const FString& Path : Task->ImportedObjectPaths)
		{
			if (UObject* Obj = LoadObject<UObject>(nullptr, *Path))
			{
				Imported.Add(Obj);
			}
		}
		for (UObject* Obj : Imported)
		{
			MantlePlaceImportNaming::RenameToConvention(Obj);
		}

		for (UObject* Obj : Imported)
		{
			if (UStaticMesh* Mesh = Cast<UStaticMesh>(Obj))
			{
				return Mesh;
			}
		}

		OutError = FString::Printf(TEXT("Interchange imported no StaticMesh from %s."), *GlbFile);
		return nullptr;
	}

	static void SetNaniteSettings(UStaticMesh* Mesh, bool bEnableNanite)
	{
		FMeshNaniteSettings Settings = Mesh->GetNaniteSettings();
		bool bChanged = false;
		if (bEnableNanite && !Settings.bEnabled)
		{
			Settings.bEnabled = true;
			bChanged = true;
		}
		if (Settings.bEnabled
			&& (Settings.FallbackTarget != ENaniteFallbackTarget::PercentTriangles || Settings.FallbackPercentTriangles < 1.0f))
		{
			Settings.FallbackTarget = ENaniteFallbackTarget::PercentTriangles;
			Settings.FallbackPercentTriangles = 1.0f;
			bChanged = true;
		}
		if (bChanged)
		{
			Mesh->Modify();
			Mesh->SetNaniteSettings(Settings);
			Mesh->NotifyNaniteSettingsChanged();
		}
	}

	static void SetSurfaceCollision(UStaticMesh* Mesh)
	{
		Mesh->Modify();
		if (Mesh->GetBodySetup() == nullptr)
		{
			Mesh->CreateBodySetup();
		}
		UBodySetup* Body = Mesh->GetBodySetup();
		if (Body == nullptr)
		{
			return;
		}
		Body->Modify();
		Body->RemoveSimpleCollision();
		Body->CollisionTraceFlag = CTF_UseComplexAsSimple;
		Body->InvalidatePhysicsData();
		Body->CreatePhysicsMeshes();
		Mesh->bCustomizedCollision = true;
	}

	UStaticMesh* ImportMeshAsset(
		const FMantlePlaceVaultManifest& Manifest,
		const FString& GlbFile,
		const FString& DestPackagePath,
		bool bEnableNanite,
		FString& OutError)
	{
		const MantlePlaceImportNaming::ESubfolder Subfolder = bEnableNanite
			? MantlePlaceImportNaming::ESubfolder::Mesh
			: MantlePlaceImportNaming::ESubfolder::Buildings;
		UStaticMesh* Mesh = ImportGlbAsset(
			GlbFile, MantlePlaceImportNaming::SubfolderPath(DestPackagePath, Subfolder), OutError);
		if (Mesh == nullptr)
		{
			return nullptr;
		}

		SetNaniteSettings(Mesh, bEnableNanite && Manifest.Mesh.bNaniteRecommended);
		SetSurfaceCollision(Mesh);
		return Mesh;
	}

	AStaticMeshActor* Import(
		UWorld* World,
		const FMantlePlaceVaultManifest& Manifest,
		UStaticMesh* Mesh,
		FString& OutError)
	{
		if (World == nullptr)
		{
			OutError = TEXT("No editor world to import the mesh into.");
			return nullptr;
		}
		if (Mesh == nullptr)
		{
			OutError = TEXT("No terrain mesh asset to spawn.");
			return nullptr;
		}

		AStaticMeshActor* Actor = World->SpawnActor<AStaticMeshActor>(
			Manifest.GetMeshLocation(), FMantlePlaceVaultManifest::GetMeshRotation());
		if (Actor == nullptr)
		{
			OutError = TEXT("Failed to spawn the StaticMeshActor.");
			return nullptr;
		}

		Actor->SetMobility(EComponentMobility::Static);
		Actor->GetStaticMeshComponent()->SetStaticMesh(Mesh);
		ApplyCollision(Actor, MantlePlaceTerrainCollisionLogic::ForTerrainMesh(false));
		return Actor;
	}

	AStaticMeshActor* ImportBuildings(
		UWorld* World,
		const FMantlePlaceVaultManifest& Manifest,
		UStaticMesh* Mesh,
		FString& OutError)
	{
		if (World == nullptr)
		{
			OutError = TEXT("No editor world to import the buildings into.");
			return nullptr;
		}
		if (Mesh == nullptr)
		{
			OutError = TEXT("No buildings mesh asset to spawn.");
			return nullptr;
		}

		AStaticMeshActor* Actor = World->SpawnActor<AStaticMeshActor>(
			Manifest.GetMeshLocation(), FMantlePlaceVaultManifest::GetMeshRotation());
		if (Actor == nullptr)
		{
			OutError = TEXT("Failed to spawn the buildings StaticMeshActor.");
			return nullptr;
		}

		Actor->SetMobility(EComponentMobility::Static);
		Actor->GetStaticMeshComponent()->SetStaticMesh(Mesh);
		ApplyCollision(Actor, MantlePlaceTerrainCollisionLogic::ForBuildings());
		return Actor;
	}

	static UStaticMesh* BuildBuildingMesh(
		const FMeshDescription& Source, const UStaticMesh* SourceMesh, const TArray<int32>& TriangleComponent,
		int32 Component, const FString& PackagePath, int32 Index)
	{
		FMeshDescription Description;
		FStaticMeshAttributes Target(Description);
		Target.Register();
		const FStaticMeshConstAttributes From(Source);

		TMap<FVertexID, FVertexID> Vertices;
		TMap<FVertexInstanceID, FVertexInstanceID> Instances;
		TMap<FPolygonGroupID, FPolygonGroupID> Groups;
		TArray<FStaticMaterial> Materials;
		const TArray<FStaticMaterial>& SourceMaterials = SourceMesh->GetStaticMaterials();

		int32 Triangle = 0;
		for (const FTriangleID SourceTriangle : Source.Triangles().GetElementIDs())
		{
			if (TriangleComponent[Triangle++] != Component)
			{
				continue;
			}
			const FPolygonGroupID SourceGroup = Source.GetTrianglePolygonGroup(SourceTriangle);
			FPolygonGroupID* Group = Groups.Find(SourceGroup);
			if (Group == nullptr)
			{
				const FPolygonGroupID NewGroup = Description.CreatePolygonGroup();
				const FName Slot = From.GetPolygonGroupMaterialSlotNames()[SourceGroup];
				Target.GetPolygonGroupMaterialSlotNames()[NewGroup] = Slot;
				const int32 MaterialIndex = SourceMaterials.IndexOfByPredicate(
					[&Slot](const FStaticMaterial& Material) { return Material.ImportedMaterialSlotName == Slot; });
				Materials.Add(SourceMaterials.IsValidIndex(MaterialIndex) ? SourceMaterials[MaterialIndex] : FStaticMaterial());
				Group = &Groups.Add(SourceGroup, NewGroup);
			}
			TArray<FVertexInstanceID> Corners;
			for (const FVertexInstanceID SourceInstance : Source.GetTriangleVertexInstances(SourceTriangle))
			{
				FVertexInstanceID* Instance = Instances.Find(SourceInstance);
				if (Instance == nullptr)
				{
					const FVertexID SourceVertex = Source.GetVertexInstanceVertex(SourceInstance);
					FVertexID* Vertex = Vertices.Find(SourceVertex);
					if (Vertex == nullptr)
					{
						const FVertexID NewVertex = Description.CreateVertex();
						Target.GetVertexPositions()[NewVertex] = From.GetVertexPositions()[SourceVertex];
						Vertex = &Vertices.Add(SourceVertex, NewVertex);
					}
					const FVertexInstanceID NewInstance = Description.CreateVertexInstance(*Vertex);
					Target.GetVertexInstanceNormals()[NewInstance] = From.GetVertexInstanceNormals()[SourceInstance];
					Target.GetVertexInstanceTangents()[NewInstance] = From.GetVertexInstanceTangents()[SourceInstance];
					Target.GetVertexInstanceBinormalSigns()[NewInstance] = From.GetVertexInstanceBinormalSigns()[SourceInstance];
					Target.GetVertexInstanceColors()[NewInstance] = From.GetVertexInstanceColors()[SourceInstance];
					Target.GetVertexInstanceUVs().SetNumChannels(From.GetVertexInstanceUVs().GetNumChannels());
					for (int32 Channel = 0; Channel < From.GetVertexInstanceUVs().GetNumChannels(); ++Channel)
					{
						Target.GetVertexInstanceUVs().Set(NewInstance, Channel, From.GetVertexInstanceUVs().Get(SourceInstance, Channel));
					}
					Instance = &Instances.Add(SourceInstance, NewInstance);
				}
				Corners.Add(*Instance);
			}
			TArray<FEdgeID> Edges;
			Description.CreateTriangle(*Group, Corners, Edges);
		}

		const FString Name = MantlePlaceImportNaming::BuildingMeshName(Index);
		UPackage* Package = CreatePackage(*(PackagePath / Name));
		UStaticMesh* Mesh = NewObject<UStaticMesh>(Package, FName(*Name), RF_Public | RF_Standalone | RF_Transactional);
		Mesh->GetStaticMaterials() = Materials;
		TArray<const FMeshDescription*> Descriptions;
		Descriptions.Add(&Description);
		UStaticMesh::FBuildMeshDescriptionsParams Params;
		Params.bBuildSimpleCollision = false;
		Mesh->BuildFromMeshDescriptions(Descriptions, Params);
		SetSurfaceCollision(Mesh);
		FAssetRegistryModule::AssetCreated(Mesh);
		Mesh->MarkPackageDirty();
		return Mesh;
	}

	TArray<AStaticMeshActor*> ImportBuildingActors(
		UWorld* World,
		const FMantlePlaceVaultManifest& Manifest,
		UStaticMesh* Mesh,
		const FString& DestPackagePath,
		bool bSplit,
		FString& OutError)
	{
		TArray<AStaticMeshActor*> Actors;
		const FMeshDescription* Welded = (bSplit && Mesh != nullptr) ? Mesh->GetMeshDescription(0) : nullptr;
		if (Welded != nullptr)
		{
			const FStaticMeshConstAttributes Attributes(*Welded);
			const TVertexAttributesConstRef<FVector3f> Positions = Attributes.GetVertexPositions();
			TArray<FVector> Corners;
			for (const FTriangleID Triangle : Welded->Triangles().GetElementIDs())
			{
				for (const FVertexInstanceID Instance : Welded->GetTriangleVertexInstances(Triangle))
				{
					Corners.Add(FVector(Positions[Welded->GetVertexInstanceVertex(Instance)]));
				}
			}
			const MantlePlaceBuildingSplitLogic::FSplit Split = MantlePlaceBuildingSplitLogic::LabelConnectedTriangles(Corners);
			if (Split.ComponentCount > 1)
			{
				const FString PackagePath =
					MantlePlaceImportNaming::SubfolderPath(DestPackagePath, MantlePlaceImportNaming::ESubfolder::Buildings);
				for (int32 Component = 0; Component < Split.ComponentCount; ++Component)
				{
					UStaticMesh* Building = BuildBuildingMesh(*Welded, Mesh, Split.TriangleComponent, Component, PackagePath, Component);
					AStaticMeshActor* Actor = ImportBuildings(World, Manifest, Building, OutError);
					if (Actor == nullptr)
					{
						break;
					}
					Actors.Add(Actor);
				}
				return Actors;
			}
		}
		if (AStaticMeshActor* Single = ImportBuildings(World, Manifest, Mesh, OutError))
		{
			Actors.Add(Single);
		}
		return Actors;
	}

	void GroupBuildingActors(const TArray<AStaticMeshActor*>& Actors, const FString& ParentFolder)
	{
		const FName Folder(*MantlePlaceImportNaming::BuildingsGroupFolder(ParentFolder));
		for (AStaticMeshActor* Actor : Actors)
		{
			Actor->SetFolderPath(Folder);
		}
	}

	void ApplyCollision(AStaticMeshActor* Actor, EMantlePlaceMeshCollision Collision)
	{
		UStaticMeshComponent* Component = Actor != nullptr ? Actor->GetStaticMeshComponent() : nullptr;
		if (Component == nullptr)
		{
			return;
		}
		Actor->Modify();
		Component->Modify();
		Component->SetCollisionProfileName(Collision == EMantlePlaceMeshCollision::Surface
			? UCollisionProfile::BlockAll_ProfileName
			: UCollisionProfile::NoCollision_ProfileName);
		if (Collision == EMantlePlaceMeshCollision::None)
		{
			Actor->Tags.AddUnique(MantlePlaceImportNaming::CollisionOffTag());
		}
		else
		{
			Actor->Tags.Remove(MantlePlaceImportNaming::CollisionOffTag());
		}
	}

	bool RestoreCollisionTurnedOff(AStaticMeshActor* Actor)
	{
		const UStaticMeshComponent* Component = Actor != nullptr ? Actor->GetStaticMeshComponent() : nullptr;
		if (Component == nullptr || !Actor->Tags.Contains(MantlePlaceImportNaming::CollisionOffTag())
			|| Component->GetCollisionProfileName() != UCollisionProfile::NoCollision_ProfileName)
		{
			return false;
		}
		ApplyCollision(Actor, EMantlePlaceMeshCollision::Surface);
		return true;
	}
}

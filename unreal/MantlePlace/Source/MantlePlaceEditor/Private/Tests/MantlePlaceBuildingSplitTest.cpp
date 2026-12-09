// Copyright 2026 Mantle Place LLC. Licensed under the Apache License, Version 2.0.

#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "MantlePlaceImportManifest.h"
#include "MantlePlaceMeshImporter.h"

#include "Editor.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace MantlePlaceBuildingSplitTest
{
TArray<uint8> ThreePrismsGlb()
{
	TArray<float> Positions;
	TArray<uint16> Indices;
	const float Origins[3][3] = { { 0.f, 0.f, 0.f }, { 20.f, 0.f, 0.f }, { 0.f, 20.f, 0.f } };
	const float Corner[4][3] = { { 0.f, 0.f, 0.f }, { 10.f, 0.f, 0.f }, { 0.f, 10.f, 0.f }, { 0.f, 0.f, 10.f } };
	const uint16 Faces[4][3] = { { 0, 2, 1 }, { 0, 1, 3 }, { 1, 2, 3 }, { 0, 3, 2 } };
	for (int32 Prism = 0; Prism < 3; ++Prism)
	{
		for (const auto& Point : Corner)
		{
			for (int32 Axis = 0; Axis < 3; ++Axis)
			{
				Positions.Add(Point[Axis] + Origins[Prism][Axis]);
			}
		}
		for (const auto& Face : Faces)
		{
			for (const uint16 Index : Face)
			{
				Indices.Add(static_cast<uint16>(Prism * 4 + Index));
			}
		}
	}
	const int32 PositionBytes = Positions.Num() * sizeof(float);
	const int32 IndexBytes = Indices.Num() * sizeof(uint16);
	const FString Json = FString::Printf(TEXT(
		"{\"asset\":{\"version\":\"2.0\"},\"scene\":0,\"scenes\":[{\"nodes\":[0]}],\"nodes\":[{\"mesh\":0}],"
		"\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0},\"indices\":1}]}],"
		"\"buffers\":[{\"byteLength\":%d}],"
		"\"bufferViews\":[{\"buffer\":0,\"byteOffset\":0,\"byteLength\":%d,\"target\":34962},"
		"{\"buffer\":0,\"byteOffset\":%d,\"byteLength\":%d,\"target\":34963}],"
		"\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":%d,\"type\":\"VEC3\",\"min\":[0,0,0],\"max\":[30,30,10]},"
		"{\"bufferView\":1,\"componentType\":5123,\"count\":%d,\"type\":\"SCALAR\"}]}"),
		PositionBytes + IndexBytes, PositionBytes, PositionBytes, IndexBytes, Positions.Num() / 3, Indices.Num());

	TArray<uint8> JsonChunk;
	const FTCHARToUTF8 Utf8(*Json);
	JsonChunk.Append(reinterpret_cast<const uint8*>(Utf8.Get()), Utf8.Length());
	while (JsonChunk.Num() % 4 != 0)
	{
		JsonChunk.Add(' ');
	}
	TArray<uint8> BinChunk;
	BinChunk.Append(reinterpret_cast<const uint8*>(Positions.GetData()), PositionBytes);
	BinChunk.Append(reinterpret_cast<const uint8*>(Indices.GetData()), IndexBytes);
	while (BinChunk.Num() % 4 != 0)
	{
		BinChunk.Add(0);
	}
	TArray<uint8> Out;
	const auto Put32 = [&Out](uint32 Value) { Out.Append(reinterpret_cast<const uint8*>(&Value), 4); };
	Put32(0x46546C67);
	Put32(2);
	Put32(12 + 8 + JsonChunk.Num() + 8 + BinChunk.Num());
	Put32(JsonChunk.Num());
	Put32(0x4E4F534A);
	Out.Append(JsonChunk);
	Put32(BinChunk.Num());
	Put32(0x004E4942);
	Out.Append(BinChunk);
	return Out;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMantlePlaceBuildingSplitTest,
	"MantlePlace.Import.BuildingSplit",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMantlePlaceBuildingSplitTest::RunTest(const FString& Parameters)
{
	if (GEditor == nullptr)
	{
		AddInfo(TEXT("No editor: the buildings split needs the glTF importer. Skipped."));
		return true;
	}
	const FString Glb = FPaths::ConvertRelativePathToFull(
		FPaths::ProjectSavedDir() / TEXT("MantlePlace") / TEXT("BuildingSplitTest") / TEXT("Buildings.glb"));
	if (!TestTrue(TEXT("fixture: the glTF of three disjoint prisms is written"),
			FFileHelper::SaveArrayToFile(MantlePlaceBuildingSplitTest::ThreePrismsGlb(), *Glb)))
	{
		return false;
	}

	const FString Dest = TEXT("/Temp/MantlePlaceBuildingSplitTest");
	FMantlePlaceVaultManifest Manifest;
	FString Error;
	UStaticMesh* Welded = MantlePlaceMeshImporter::ImportMeshAsset(Manifest, Glb, Dest, false, Error);
	if (!TestNotNull(*FString::Printf(TEXT("the welded mesh imports (%s)"), *Error), Welded))
	{
		return false;
	}

	UWorld* World = UWorld::CreateWorld(EWorldType::Editor, false, FName(TEXT("MantlePlaceBuildingSplitTestWorld")));
	if (!TestNotNull(TEXT("a throwaway world"), World))
	{
		return false;
	}

	const TArray<AStaticMeshActor*> Whole =
		MantlePlaceMeshImporter::ImportBuildingActors(World, Manifest, Welded, Dest, false, Error);
	TestEqual(TEXT("with the option off the import is one actor"), Whole.Num(), 1);

	const TArray<AStaticMeshActor*> Split =
		MantlePlaceMeshImporter::ImportBuildingActors(World, Manifest, Welded, Dest, true, Error);
	TestEqual(TEXT("with the option on three disjoint prisms are three actors"), Split.Num(), 3);
	MantlePlaceMeshImporter::GroupBuildingActors(Split, TEXT("MantlePlace/test"));
	TSet<FName> Folders;
	TSet<const UStaticMesh*> Meshes;
	for (const AStaticMeshActor* Actor : Split)
	{
		Folders.Add(Actor->GetFolderPath());
		Meshes.Add(Actor->GetStaticMeshComponent()->GetStaticMesh());
	}
	TestEqual(TEXT("the three actors share one folder"), Folders.Num(), 1);
	TestEqual(TEXT("each actor has its own mesh"), Meshes.Num(), 3);

	World->DestroyWorld(false);
	return true;
}

#endif

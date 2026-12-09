// Copyright 2026 Mantle Place LLC. Licensed under the Apache License, Version 2.0.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "MantlePlaceBuildingSplitLogic.h"

namespace MantlePlaceBuildingSplitLogicTest
{
void AddPrism(TArray<FVector>& Corners, const FVector& Origin)
{
	const FVector P[4] = { Origin, Origin + FVector(100, 0, 0), Origin + FVector(0, 100, 0), Origin + FVector(0, 0, 100) };
	const int32 Faces[4][3] = { { 0, 1, 2 }, { 0, 1, 3 }, { 1, 2, 3 }, { 0, 2, 3 } };
	for (const auto& Face : Faces)
	{
		for (const int32 Index : Face)
		{
			Corners.Add(P[Index]);
		}
	}
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMantlePlaceBuildingSplitLogicTest,
	"MantlePlace.Import.BuildingSplitLogic",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMantlePlaceBuildingSplitLogicTest::RunTest(const FString& Parameters)
{
	using namespace MantlePlaceBuildingSplitLogic;

	{
		TArray<FVector> Corners;
		MantlePlaceBuildingSplitLogicTest::AddPrism(Corners, FVector(0, 0, 0));
		MantlePlaceBuildingSplitLogicTest::AddPrism(Corners, FVector(1000, 0, 0));
		MantlePlaceBuildingSplitLogicTest::AddPrism(Corners, FVector(0, 1000, 0));
		const FSplit Split = LabelConnectedTriangles(Corners);
		TestEqual(TEXT("three disjoint prisms are three buildings"), Split.ComponentCount, 3);
		TestEqual(TEXT("every triangle is labelled"), Split.TriangleComponent.Num(), 12);
		TestEqual(TEXT("the first prism's triangles share a label"), Split.TriangleComponent[0], Split.TriangleComponent[3]);
		TestEqual(TEXT("labels follow first appearance"), Split.TriangleComponent[4], 1);
		TestEqual(TEXT("labels follow first appearance, third"), Split.TriangleComponent[8], 2);
	}

	{
		TArray<FVector> Corners;
		MantlePlaceBuildingSplitLogicTest::AddPrism(Corners, FVector(0, 0, 0));
		MantlePlaceBuildingSplitLogicTest::AddPrism(Corners, FVector(100, 0, 0));
		TestEqual(TEXT("two prisms touching at a vertex are one building"), LabelConnectedTriangles(Corners).ComponentCount, 1);
	}

	{
		TestEqual(TEXT("no triangles, no buildings"), LabelConnectedTriangles(TArray<FVector>()).ComponentCount, 0);
	}

	return true;
}

#endif

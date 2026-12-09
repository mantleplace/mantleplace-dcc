// Copyright 2026 Mantle Place LLC. Licensed under the Apache License, Version 2.0.

#include "MantlePlaceBuildingSplitLogic.h"

namespace
{
int32 FindRoot(TArray<int32>& Parent, int32 Node)
{
	while (Parent[Node] != Node)
	{
		Parent[Node] = Parent[Parent[Node]];
		Node = Parent[Node];
	}
	return Node;
}

FIntVector WeldKey(const FVector& Position)
{
	return FIntVector(
		FMath::RoundToInt(Position.X * 10.0), FMath::RoundToInt(Position.Y * 10.0), FMath::RoundToInt(Position.Z * 10.0));
}
}

namespace MantlePlaceBuildingSplitLogic
{
	FSplit LabelConnectedTriangles(const TArray<FVector>& CornerPositions)
	{
		FSplit Out;
		const int32 TriangleCount = CornerPositions.Num() / 3;
		TMap<FIntVector, int32> Welded;
		TArray<int32> Parent;
		TArray<int32> CornerNode;
		CornerNode.SetNumUninitialized(TriangleCount * 3);
		for (int32 Corner = 0; Corner < TriangleCount * 3; ++Corner)
		{
			const FIntVector Key = WeldKey(CornerPositions[Corner]);
			int32* Existing = Welded.Find(Key);
			if (Existing == nullptr)
			{
				Existing = &Welded.Add(Key, Parent.Num());
				Parent.Add(Parent.Num());
			}
			CornerNode[Corner] = *Existing;
		}
		for (int32 Triangle = 0; Triangle < TriangleCount; ++Triangle)
		{
			const int32 A = FindRoot(Parent, CornerNode[Triangle * 3]);
			for (int32 Corner = 1; Corner < 3; ++Corner)
			{
				const int32 B = FindRoot(Parent, CornerNode[Triangle * 3 + Corner]);
				if (A != B)
				{
					Parent[B] = A;
				}
			}
		}
		TMap<int32, int32> RootToComponent;
		Out.TriangleComponent.SetNumUninitialized(TriangleCount);
		for (int32 Triangle = 0; Triangle < TriangleCount; ++Triangle)
		{
			const int32 Root = FindRoot(Parent, CornerNode[Triangle * 3]);
			int32* Component = RootToComponent.Find(Root);
			if (Component == nullptr)
			{
				Component = &RootToComponent.Add(Root, RootToComponent.Num());
			}
			Out.TriangleComponent[Triangle] = *Component;
		}
		Out.ComponentCount = RootToComponent.Num();
		return Out;
	}
}

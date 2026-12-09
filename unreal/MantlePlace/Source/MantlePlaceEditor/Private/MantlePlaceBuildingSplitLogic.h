// Copyright 2026 Mantle Place LLC. Licensed under the Apache License, Version 2.0.

#pragma once

#include "CoreMinimal.h"

namespace MantlePlaceBuildingSplitLogic
{
	struct FSplit
	{
		TArray<int32> TriangleComponent;
		int32 ComponentCount = 0;
	};

	FSplit LabelConnectedTriangles(const TArray<FVector>& CornerPositions);
}

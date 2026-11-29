#pragma once

#include "Containers/Array.h"
#include "Math/Vector.h"
#include "Math/Vector2.h"
#include "Math/Vector4.h"
#include "Math/Box.h"
#include "Render/Vertex.h"
#include "LandscapeDataAccess.h"

class ULandscapeComponent;

// 이번 단계에서는 LOD 0의 CPU 데이터만
struct FLandscapeRenderData
{
	TArray<FVertex> Vertices;
	TArray<uint32> Indices;

	FBox LocalBounds{ FVector(0.0f, 0.0f, 0.0f), FVector(0.0f, 0.0f, 0.0f)};
};
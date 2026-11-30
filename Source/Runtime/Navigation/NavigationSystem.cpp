#include "EnginePCH.h"
#include "Navigation/NavigationSystem.h"
#include "Navigation/RecastNavMesh.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Landscape/LandscapeProxy.h"

#include <cmath>
#include <limits>

namespace
{
	template <typename FGetWorldVertex>
	bool AppendGeometry(int32 VertexCount, const TArray<uint32>& Indices, bool bFlipWinding,
		FGetWorldVertex GetWorldVertex, TArray<float>& Vertices, TArray<int>& Triangles)
	{
		constexpr int32 MaxArraySize = std::numeric_limits<int32>::max();
		if (VertexCount <= 0 || Indices.IsEmpty() || Indices.Num() % 3 != 0 ||
			VertexCount > (MaxArraySize - Vertices.Num()) / 3 ||
			Indices.Num() > MaxArraySize - Triangles.Num())
			return false;

		for (const uint32 Index : Indices)
			if (Index >= static_cast<uint32>(VertexCount))
				return false;

		const int OldFloatCount = Vertices.Num();
		const int BaseVertex = OldFloatCount / 3;
		for (int32 Index = 0; Index < VertexCount; ++Index)
		{
			const FVector Position = GetWorldVertex(Index);
			if (!std::isfinite(Position.X) || !std::isfinite(Position.Y) || !std::isfinite(Position.Z))
			{
				Vertices.SetNum(OldFloatCount);
				return false;
			}
			Vertices.Add(Position.X);
			Vertices.Add(Position.Z);
			Vertices.Add(Position.Y);
		}
		for (int32 Index = 0; Index < Indices.Num(); Index += 3)
		{
			Triangles.Add(BaseVertex + static_cast<int>(Indices[Index]));
			Triangles.Add(BaseVertex + static_cast<int>(Indices[Index + (bFlipWinding ? 2 : 1)]));
			Triangles.Add(BaseVertex + static_cast<int>(Indices[Index + (bFlipWinding ? 1 : 2)]));
		}
		return true;
	}

	bool AppendStaticMesh(const UStaticMeshComponent& Component, TArray<float>& Vertices, TArray<int>& Triangles)
	{
		const FStaticMeshData* Mesh = Component.GetMeshData();
		if (!Mesh)
			return false;

		const FMatrix World = Component.GetWorldMatrix();
		const float Determinant = World.Determinant();
		if (!std::isfinite(Determinant) || Determinant == 0.0f)
			return false;

		// Y/Z 교환은 면을 뒤집는다. 월드 변환에 미러가 있으면 두 반전이 상쇄된다.
		return AppendGeometry(Mesh->Vertices.Num(), Mesh->Indices, Determinant > 0.0f,
			[&](int32 Index) { return World.TransformPosition(Mesh->Vertices[Index].Position); },
			Vertices, Triangles);
	}

	bool AppendLandscape(const ALandscapeProxy& Actor, TArray<float>& Vertices, TArray<int>& Triangles)
	{
		FLandscapeNavigationGeometry Geometry;
		const USceneComponent* Root = Actor.GetRootComponent();
		if (!Root || !LandscapeDataAccess::ExportNavigationGeometry(Actor.GetHeightfieldData(), Root->GetWorldMatrix(), Geometry))
			return false;

		// 지형 내보내기는 방향을 보존하는 변환만 지원하므로 Y/Z 교환 후 인덱스를 뒤집는다.
		return AppendGeometry(Geometry.WorldVertices.Num(), Geometry.Indices, true,
			[&](int32 Index) { return Geometry.WorldVertices[Index]; }, Vertices, Triangles);
	}
}

UNavigationSystemV1::UNavigationSystemV1()
	: NavMesh(MakeUnique<FRecastNavMesh>())
{
}

UNavigationSystemV1::~UNavigationSystemV1() = default;

UNavigationSystemV1* UNavigationSystemV1::GetCurrent(UWorld* World)
{
	return World ? World->GetNavigationSystem() : nullptr;
}

FNavigationBuildResult UNavigationSystemV1::Build(const FNavAgentProperties& Agent)
{
	Clear();
	const auto* World = Cast<UWorld>(GetOuter());
	if (!World)
	{
		FNavigationBuildResult Result;
		Result.FailedAt = "no navigation world";
		return Result;
	}
	TArray<float> Vertices;
	TArray<int> Triangles;
	FNavigationBuildResult Result;
	for (const ULevel* Level : World->GetLevels())
	{
		if (!Level)
			continue;
		for (const AActor* Actor : Level->GetActors())
		{
			if (!Actor || !Actor->GetActorEnableCollision() || Cast<APawn>(Actor) || World->IsPendingDestroy(Actor))
				continue;
			// 렌더 청크의 현재 LOD와 관계없이 액터의 전체 원본 격자를 한 번만 수집한다.
			if (const auto* Landscape = Cast<ALandscapeProxy>(Actor); Landscape && Landscape->GetHeightfieldData().IsValid())
			{
				if (!AppendLandscape(*Landscape, Vertices, Triangles))
				{
					KRS_LOG(Warning, "[NavMesh] Could not export LOD 0 geometry for landscape '{}'.", Landscape->GetName());
					Result.FailedAt = "landscape LOD 0 geometry";
					Result.TriangleCount = Triangles.Num() / 3;
					return Result;
				}
				++Result.LandscapeCount;
			}
			for (const auto* Component : Actor->GetComponents())
			{
				const auto* Mesh = Cast<UStaticMeshComponent>(Component);
				if (Mesh && Mesh->IsRegistered() && Mesh->CanEverAffectNavigation() &&
					!Mesh->IsEditorIcon() && !Mesh->IsSimulatingPhysics() && AppendStaticMesh(*Mesh, Vertices, Triangles))
					++Result.MeshComponentCount;
			}
		}
	}
	FNavigationBuildResult MeshResult = NavMesh->Build(Vertices.GetData(), Vertices.Num() / 3,
		Triangles.GetData(), Triangles.Num() / 3, Agent, true);
	MeshResult.MeshComponentCount = Result.MeshComponentCount;
	MeshResult.LandscapeCount = Result.LandscapeCount;
	if (!MeshResult.FailedAt && !NavMesh->GatherDebugGeometry(DebugData))
	{
		DebugData = {};
		KRS_LOG(Warning, "[NavMesh] Could not build navigation debug geometry.");
	}
	return MeshResult;
}

FNavigationPathResult UNavigationSystemV1::FindPathToLocationSynchronously(const FVector& Start, const FVector& Goal)
{
	return NavMesh->FindPath(Start, Goal, &DebugData);
}

bool UNavigationSystemV1::IsNavigationBuilt() const
{
	return NavMesh->HasData();
}

const TArray<uint8>& UNavigationSystemV1::GetBuiltTileData() const
{
	return NavMesh->GetTileData();
}

bool UNavigationSystemV1::RestoreBuiltTileData(TArray<uint8>&& Data)
{
	DebugData = {};
	if (!NavMesh->RestoreTileData(std::move(Data)))
		return false;

	if (!NavMesh->GatherDebugGeometry(DebugData))
	{
		DebugData = {};
		KRS_LOG(Warning, "[NavMesh] Could not restore navigation debug geometry.");
	}
	return true;
}

void UNavigationSystemV1::Clear()
{
	NavMesh->Reset();
	DebugData = {};
}

bool UNavigationSystemV1::CopyBuiltDataFrom(const UNavigationSystemV1& Source)
{
	if (!NavMesh->CopyFrom(*Source.NavMesh))
	{
		DebugData = {};
		return false;
	}
	DebugData = {};
	DebugData.SurfaceTriangles = Source.DebugData.SurfaceTriangles;
	DebugData.BoundarySegments = Source.DebugData.BoundarySegments;
	return true;
}

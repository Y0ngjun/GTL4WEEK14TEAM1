#include "EnginePCH.h"
#include "LandscapeProxy.h"

#include "LandscapeComponent.h"
#include "Components/SceneComponent.h"
#include "Render/RenderDevice.h"

bool ALandscapeProxy::Initialize(const FLandscapeHeightfieldData& InHeightfield, int32 InComponentSizeQuads)
{
	return Initialize(InHeightfield, FLandscapeGridConfig{InComponentSizeQuads, 1});
}

bool ALandscapeProxy::Initialize(const FLandscapeHeightfieldData& InHeightfield, const FLandscapeGridConfig& Config)
{
	if (!Config.IsSupported())
		return false;
	const int32 InComponentSizeQuads = Config.GetComponentSizeQuads();
	if (!InHeightfield.IsValid() || InComponentSizeQuads <= 0)
	{
		return false;
	}

	// 언리얼 Import처럼 빈 지형에 최초 생성하는 경우만 지원한다.
	if (!LandscapeComponents.IsEmpty())
	{
		return false;
	}

	// 정상 객체 생성 완료 후 호출해야 한다.
	if (!GetRootComponent())
	{
		return false;
	}

	TSharedPtr<const FLandscapeSharedBuffers> Grid;
	TSharedPtr<const FLandscapeHeightmapResource> Heightmap;
	if (FRenderDevice* Device = FRenderDevice::Get())
	{
		Grid = Device->GetLandscapeSharedBufferCache().GetOrCreate(Config);
		Heightmap = FLandscapeHeightmapResource::Create(Device->GetDevice(), InHeightfield);
		if (!Grid || !Heightmap)
			return false;
	}

	const int32 NumQuadsX = InHeightfield.SizeX - 1;
	const int32 NumQuadsY = InHeightfield.SizeY - 1;

	if (NumQuadsX % InComponentSizeQuads != 0 || NumQuadsY % InComponentSizeQuads != 0)
	{
		return false;
	}

	const int32 NumComponentsX = NumQuadsX / InComponentSizeQuads;

	const int32 NumComponentsY = NumQuadsY / InComponentSizeQuads;

	TArray<ULandscapeComponent*> NewComponents;
	NewComponents.Reserve(NumComponentsX * NumComponentsY);

	LandscapeComponents.Reserve(NumComponentsX * NumComponentsY);

	auto CleanupNewComponents = [&]()
	{
		for (ULandscapeComponent* Component : NewComponents)
		{
			// 성공한 청크는 Initialize 안에서 지형 목록에 추가
			LandscapeComponents.Remove(Component);

			// 액터 소유 목록에서 제거하고 객체도 삭제
			DestroyComponent(Component);
		}

		NewComponents.Reset();
	};

	for (int32 Y = 0; Y < NumComponentsY; ++Y)
	{
		for (int32 X = 0; X < NumComponentsX; ++X)
		{
			const int32 BaseX = X * InComponentSizeQuads;
			const int32 BaseY = Y * InComponentSizeQuads;

			ULandscapeComponent* Component = NewObject<ULandscapeComponent>(this, MakeUniqueObjectName(this, ULandscapeComponent::StaticClass()));

			if (!Component)
			{
				CleanupNewComponents();
				return false;
			}

			// 액터 소유 관계를 연결
			Component->SetOwner(this);
			Components.Add(Component);

			// 초기화가 실패한 컴포넌트도 정리 대상에 포함
			NewComponents.Add(Component);

			Component->SetMobility(EComponentMobility::Static);

			// 내부에서 높이 복사, 루트 연결, 지형 목록 추가
			if (!Component->Initialize(InHeightfield, BaseX, BaseY, InComponentSizeQuads))
			{
				CleanupNewComponents();
				return false;
			}
			Component->SetRenderResources(Grid, Heightmap);
		}
	}

	// 모든 청크의 초기화가 성공한 뒤 전체 지형 데이터를 확정한다.
	Heightfield = InHeightfield;
	ComponentSizeQuads = InComponentSizeQuads;

	// 완성된 청크들을 월드에 등록
	RegisterAllComponents();

	return true;
}

#pragma once

#include "Core/Types.h"
#include "Containers/Array.h"
#include <unordered_map>

struct ID3D11Device;
class FVertexBuffer;
class FIndexBuffer;

// UE Landscape와 같은 격자 좌표. 높이와 노멀은 이후 높이맵에서 읽는다.
struct FLandscapeVertex
{
	uint8 VertexX;
	uint8 VertexY;
	uint8 SubX;
	uint8 SubY;
};
static_assert(sizeof(FLandscapeVertex) == 4);

struct FLandscapeGridConfig
{
	int32 SubsectionSizeQuads = 63;
	int32 NumSubsections = 1;

	// 첫 구현은 63셀, subsection 1개, LOD 0만 지원한다.
	bool IsSupported() const { return SubsectionSizeQuads == 63 && NumSubsections == 1; }
	uint32 GetKey() const { return (uint32(NumSubsections) << 16) | uint32(SubsectionSizeQuads); }
};

namespace LandscapeRender
{
	// GPU 업로드 전의 임시 데이터. 실패하면 두 배열 모두 비운다.
	bool BuildGrid(const FLandscapeGridConfig& Config, TArray<FLandscapeVertex>& OutVertices, TArray<uint32>& OutIndices);
}

// 높이 데이터와 무관한 불변 LOD 0 GPU 리소스. 동일 구성의 청크들이 공유한다.
class FLandscapeSharedBuffers
{
public:
	~FLandscapeSharedBuffers();
	FLandscapeSharedBuffers(const FLandscapeSharedBuffers&) = delete;
	FLandscapeSharedBuffers& operator=(const FLandscapeSharedBuffers&) = delete;

	const FLandscapeGridConfig& GetConfig() const { return Config; }
	uint32 GetNumVertices() const { return NumVertices; }
	FVertexBuffer* GetVertexBuffer() const { return VertexBuffer.get(); }
	FIndexBuffer* GetIndexBuffer() const { return IndexBuffer.get(); }

private:
	friend class FLandscapeSharedBufferCache;
	FLandscapeSharedBuffers() = default;
	FLandscapeGridConfig Config;
	uint32 NumVertices = 0;
	TUniquePtr<FVertexBuffer> VertexBuffer;
	TUniquePtr<FIndexBuffer> IndexBuffer;
};

// FRenderDevice가 소유한다. 렌더 리소스 생성과 같은 스레드에서 사용한다.
// 캐시는 약한 참조만 가지며, 최종 사용자가 놓으면 GPU 버퍼도 해제된다.
class FLandscapeSharedBufferCache
{
public:
	explicit FLandscapeSharedBufferCache(ID3D11Device* InDevice) : Device(InDevice) {}
	TSharedPtr<const FLandscapeSharedBuffers> GetOrCreate(const FLandscapeGridConfig& Config = {});

private:
	// 소유하는 FRenderDevice보다 오래 사용하면 안 된다.
	ID3D11Device* Device;
	std::unordered_map<uint32, TWeakPtr<const FLandscapeSharedBuffers>> Entries;
};

#include "EnginePCH.h"
#include "LandscapeRender.h"

#include "Render/Buffer.h"

bool LandscapeRender::BuildGrid(const FLandscapeGridConfig& Config, TArray<FLandscapeVertex>& OutVertices, TArray<uint32>& OutIndices)
{
	OutVertices.Reset();
	OutIndices.Reset();
	if (!Config.IsSupported())
		return false;

	const int32 SizeVerts = Config.SubsectionSizeQuads + 1;
	OutVertices.Reserve(SizeVerts * SizeVerts);
	for (int32 SubY = 0; SubY < Config.NumSubsections; ++SubY)
		for (int32 SubX = 0; SubX < Config.NumSubsections; ++SubX)
			for (int32 Y = 0; Y < SizeVerts; ++Y)
				for (int32 X = 0; X < SizeVerts; ++X)
					OutVertices.Add(FLandscapeVertex{
					    uint8(X), uint8(Y), uint8(SubX), uint8(SubY)});

	// LandscapeDataAccess와 같은 Z-up 삼각형 방향. 높이/컴포넌트에는 의존하지 않는다.
	OutIndices.Reserve(Config.SubsectionSizeQuads * Config.SubsectionSizeQuads * 6);
	for (int32 Y = 0; Y < Config.SubsectionSizeQuads; ++Y)
	{
		for (int32 X = 0; X < Config.SubsectionSizeQuads; ++X)
		{
			const uint32 A = uint32(Y * SizeVerts + X);
			const uint32 B = A + 1;
			const uint32 C = A + SizeVerts;
			const uint32 D = C + 1;
			OutIndices.Add(A);
			OutIndices.Add(B);
			OutIndices.Add(D);
			OutIndices.Add(A);
			OutIndices.Add(D);
			OutIndices.Add(C);
		}
	}
		
	return true;
}

FLandscapeSharedBuffers::~FLandscapeSharedBuffers() = default;

TSharedPtr<const FLandscapeSharedBuffers> FLandscapeSharedBufferCache::GetOrCreate(const FLandscapeGridConfig& Config)
{
	if (!Config.IsSupported() || !Device)
		return nullptr;

	const uint32 Key = Config.GetKey();
	if (auto It = Entries.find(Key); It != Entries.end())
	{
		if (auto Existing = It->second.lock())
			return Existing;
		Entries.erase(It);
	}

	TArray<FLandscapeVertex> Vertices;
	TArray<uint32> Indices;
	if (!LandscapeRender::BuildGrid(Config, Vertices, Indices))
		return nullptr;

	TSharedPtr<FLandscapeSharedBuffers> Buffers(new FLandscapeSharedBuffers());
	Buffers->Config = Config;
	Buffers->NumVertices = Vertices.Num();
	D3D11_BUFFER_DESC VertexDesc{};
	VertexDesc.Usage = D3D11_USAGE_IMMUTABLE;
	VertexDesc.ByteWidth = uint32(Vertices.Num() * sizeof(FLandscapeVertex));
	VertexDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	Buffers->VertexBuffer = MakeUnique<FVertexBuffer>(Device, VertexDesc, uint32(sizeof(FLandscapeVertex)), Vertices.GetData());

	// 지원 격자는 정점 4096개다. 기존 RenderDevice 생성 경로와 같이 16비트로 압축한다.
	TArray<uint16> CompactIndices;
	CompactIndices.Reserve(Indices.Num());
	for (uint32 Index : Indices)
		CompactIndices.Add(uint16(Index));
	D3D11_BUFFER_DESC IndexDesc{};
	IndexDesc.Usage = D3D11_USAGE_IMMUTABLE;
	IndexDesc.ByteWidth = uint32(CompactIndices.Num() * sizeof(uint16));
	IndexDesc.BindFlags = D3D11_BIND_INDEX_BUFFER;
	Buffers->IndexBuffer = MakeUnique<FIndexBuffer>(Device, IndexDesc, Indices.Num(), CompactIndices.GetData(), DXGI_FORMAT_R16_UINT);
	if (!Buffers->VertexBuffer || !Buffers->VertexBuffer->GetBuffer() || !Buffers->IndexBuffer || !Buffers->IndexBuffer->GetBuffer())
	{
		KRS_LOG(Error, "Landscape: failed to create shared grid GPU buffers");
		return nullptr;
	}

	Entries.emplace(Key, Buffers);
	return Buffers;
}

#include "EnginePCH.h"
#include "LandscapeRender.h"

#include "Render/Buffer.h"

int32 FLandscapeGridConfig::GetNumLODs() const
{
	if (!IsSupported())
		return 0;
	int32 Count = 0;
	for (int32 V = SubsectionSizeQuads + 1; V > 1; V >>= 1)
		++Count;
	return Count;
}

int32 LandscapeRender::SelectLOD(float Distance, float ComponentRadius, int32 NumLODs, int32 ForcedLOD)
{
	if (NumLODs <= 1)
		return 0;
	if (ForcedLOD >= 0)
		return std::min(ForcedLOD, NumLODs - 1);
	float Threshold = std::max(ComponentRadius, 1.0f) * 4.0f;
	int32 LOD = 0;
	while (LOD + 1 < NumLODs && Distance > Threshold)
	{
		++LOD;
		Threshold *= 2.0f;
	}
	return LOD;
}

bool LandscapeRender::BuildLODIndices(const FLandscapeGridConfig& Config, int32 LOD, TArray<uint32>& OutIndices)
{
	OutIndices.Reset();
	if (!Config.IsSupported() || LOD < 0 || LOD >= Config.GetNumLODs())
		return false;
	const int32 Q = Config.SubsectionSizeQuads, V = Q + 1;
	const int32 CoarseQuads = (V >> LOD) - 1;
	// Every subsection boundary retains LOD 0 samples. Adjacent components can
	// choose any LOD independently without cracks, including curved heightfields.
	for (int32 SY = 0; SY < Config.NumSubsections; ++SY)
		for (int32 SX = 0; SX < Config.NumSubsections; ++SX)
		{
			const uint32 Base = (SY * Config.NumSubsections + SX) * V * V;
			auto Index = [&](int32 X, int32 Y)
			{
				return Base + uint32(Y * V + X);
			};
			auto Triangle = [&](uint32 A, uint32 B, uint32 C)
			{
				OutIndices.Add(A);
				OutIndices.Add(B);
				OutIndices.Add(C);
			};
			for (int32 Y = 0; Y < CoarseQuads; ++Y)
				for (int32 X = 0; X < CoarseQuads; ++X)
				{
					const int32 X0 = X * Q / CoarseQuads, X1 = (X + 1) * Q / CoarseQuads;
					const int32 Y0 = Y * Q / CoarseQuads, Y1 = (Y + 1) * Q / CoarseQuads;
					if (LOD == 0 || (X0 > 0 && Y0 > 0 && X1 < Q && Y1 < Q))
					{
						Triangle(Index(X0, Y0), Index(X1, Y0), Index(X1, Y1));
						Triangle(Index(X0, Y0), Index(X1, Y1), Index(X0, Y1));
						continue;
					}
					// A fan subdivides only exterior edges; interior edges remain coarse.
					const uint32 Center = Index((X0 + X1) / 2, (Y0 + Y1) / 2);
					TArray<uint32> Ring;
					Ring.Add(Index(X0, Y0));
					if (Y0 == 0)
						for (int32 I = X0 + 1; I < X1; ++I)
							Ring.Add(Index(I, Y0));
					Ring.Add(Index(X1, Y0));
					if (X1 == Q)
						for (int32 I = Y0 + 1; I < Y1; ++I)
							Ring.Add(Index(X1, I));
					Ring.Add(Index(X1, Y1));
					if (Y1 == Q)
						for (int32 I = X1 - 1; I > X0; --I)
							Ring.Add(Index(I, Y1));
					Ring.Add(Index(X0, Y1));
					if (X0 == 0)
						for (int32 I = Y1 - 1; I > Y0; --I)
							Ring.Add(Index(X0, I));
					for (int32 I = 0; I < Ring.Num(); ++I)
						Triangle(Center, Ring[I], Ring[(I + 1) % Ring.Num()]);
				}
		}
	return true;
}

bool LandscapeRender::BuildGrid(const FLandscapeGridConfig& Config, TArray<FLandscapeVertex>& OutVertices, TArray<uint32>& OutIndices)
{
	OutVertices.Reset();
	OutIndices.Reset();
	if (!Config.IsSupported())
		return false;
	const int32 V = Config.SubsectionSizeQuads + 1;
	OutVertices.Reserve(V * V * Config.NumSubsections * Config.NumSubsections);
	for (int32 SY = 0; SY < Config.NumSubsections; ++SY)
		for (int32 SX = 0; SX < Config.NumSubsections; ++SX)
			for (int32 Y = 0; Y < V; ++Y)
				for (int32 X = 0; X < V; ++X)
					OutVertices.Add({uint8(X), uint8(Y), uint8(SX), uint8(SY)});
	return BuildLODIndices(Config, 0, OutIndices);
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

	for (int32 LOD = 0; LOD < Config.GetNumLODs(); ++LOD)
	{
		if (!LandscapeRender::BuildLODIndices(Config, LOD, Indices))
			return nullptr;
		TArray<uint16> Compact;
		// Keep the reserved 0xffff index out of 16-bit draw calls.
		const bool Use16 = Vertices.Num() < 65536;
		if (Use16)
			for (uint32 I : Indices)
				Compact.Add(uint16(I));
		D3D11_BUFFER_DESC Desc{};
		Desc.Usage = D3D11_USAGE_IMMUTABLE;
		Desc.ByteWidth = uint32(Indices.Num() * (Use16 ? sizeof(uint16) : sizeof(uint32)));
		Desc.BindFlags = D3D11_BIND_INDEX_BUFFER;
		auto Buffer = MakeUnique<FIndexBuffer>(Device, Desc, Indices.Num(),
		                                       Use16 ? static_cast<const void*>(Compact.GetData()) : static_cast<const void*>(Indices.GetData()),
		                                       Use16 ? DXGI_FORMAT_R16_UINT : DXGI_FORMAT_R32_UINT);
		if (!Buffers->VertexBuffer->GetBuffer() || !Buffer->GetBuffer())
			return nullptr;
		Buffers->IndexBuffers.Add(std::move(Buffer));
	}

	Entries.emplace(Key, Buffers);
	return Buffers;
}

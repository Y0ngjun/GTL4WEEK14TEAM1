#include "EnginePCH.h"
#include "LandscapeHeightmap.h"
#include <cmath>
#include <algorithm>

bool LandscapeRender::PackHeightmap(const FLandscapeHeightfieldData& Source, TArray<FLandscapeHeightmapTexel>& OutTexels)
{
	OutTexels.Reset();
	if (!Source.IsValid())
		return false;
	OutTexels.SetNum(Source.Heights.Num());
	for (int32 Y = 0; Y < Source.SizeY; ++Y)
		for (int32 X = 0; X < Source.SizeX; ++X)
		{
			const uint16 Height = Source.GetRawHeight(X, Y);
			FVector TX, TY, N;
			LandscapeDataAccess::GetLocalTangentVectors(Source, X, Y, TX, TY, N);
			auto Encode = [](float Value) { return uint8(std::lround(std::clamp(Value * 0.5f + 0.5f, 0.0f, 1.0f) * 255.0f)); };
			OutTexels[Y * Source.SizeX + X] = {uint8(Height >> 8), uint8(Height & 255), Encode(N.X), Encode(N.Y)};
		}
	return true;
}

TSharedPtr<const FLandscapeHeightmapResource> FLandscapeHeightmapResource::Create(ID3D11Device* Device, const FLandscapeHeightfieldData& Source)
{
	if (!Device || !Source.IsValid() || Source.SizeX > D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION ||
	    Source.SizeY > D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION)
		return nullptr;
	TArray<FLandscapeHeightmapTexel> Texels;
	if (!LandscapeRender::PackHeightmap(Source, Texels))
		return nullptr;
	auto Resource = MakeShared<FLandscapeHeightmapResource>();
	D3D11_TEXTURE2D_DESC Desc{};
	Desc.Width = Source.SizeX;
	Desc.Height = Source.SizeY;
	Desc.MipLevels = Desc.ArraySize = Desc.SampleDesc.Count = 1;
	Desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	Desc.Usage = D3D11_USAGE_IMMUTABLE;
	Desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
	D3D11_SUBRESOURCE_DATA Data{Texels.GetData(), uint32(Source.SizeX * sizeof(FLandscapeHeightmapTexel)), 0};
	if (FAILED(Device->CreateTexture2D(&Desc, &Data, &Resource->Texture)) ||
	    FAILED(Device->CreateShaderResourceView(Resource->Texture.Get(), nullptr, &Resource->SRV)))
	{
		KRS_LOG(Error, "Landscape: failed to upload heightmap texture");
		return nullptr;
	}
	Resource->SizeX = Source.SizeX;
	Resource->SizeY = Source.SizeY;
	return Resource;
}

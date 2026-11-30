#pragma once

#include "LandscapeDataAccess.h"
#include <d3d11.h>
#include <wrl/client.h>

// 메모리 순서 RGBA. R/G는 uint16 높이, B/A는 노멀 X/Y이다. sRGB로 해석하지 않는다.
struct FLandscapeHeightmapTexel
{
	uint8 HeightHigh, HeightLow, NormalX, NormalY;
};
static_assert(sizeof(FLandscapeHeightmapTexel) == 4);

namespace LandscapeRender
{
	bool PackHeightmap(const FLandscapeHeightfieldData& Source, TArray<FLandscapeHeightmapTexel>& OutTexels);
}

// LOD 0 전체 원본 텍스처. 청크들은 같은 리소스를 공유하며 원본 좌표로 조회한다.
class FLandscapeHeightmapResource
{
public:
	static TSharedPtr<const FLandscapeHeightmapResource> Create(ID3D11Device* Device, const FLandscapeHeightfieldData& Source);
	ID3D11ShaderResourceView* GetSRV() const { return SRV.Get(); }
	ID3D11Texture2D* GetTexture() const { return Texture.Get(); }
	uint32 GetSizeX() const { return SizeX; }
	uint32 GetSizeY() const { return SizeY; }

private:
	uint32 SizeX = 0, SizeY = 0;
	Microsoft::WRL::ComPtr<ID3D11Texture2D> Texture;
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> SRV;
};

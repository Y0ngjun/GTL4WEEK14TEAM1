#pragma once

#include "Core/Types.h"
#include <array>

class UTexture2D;
class FConstantBuffer;

inline constexpr uint32 LandscapeLayerCount = 4;          // SplatMap의 레이어 갯수. (RGBA = 4개)
inline constexpr uint32 LandscapeSplatTextureSlot = 17;   // SplatMap을 t17 슬롯에 할당. t18~21: Diffuse, t22~25: Normal
inline constexpr uint32 LandscapeSplatConstantsSlot = 13; // 상수 버퍼는 b13 슬롯에 할당.
inline constexpr uint32 LandscapeSplatSamplerSlot = 4;    // Splat (Clamp) 샘플러는 s4 슬롯에 할당.
inline constexpr uint32 LandscapeLayerSamplerSlot = 5;    // Splat (Wrap) 샘플러는 s5 슬롯에 할당.

// LandscapeSplat.hlsli의 cbuffer와 같은 배치
struct alignas(16) FLandscapeSplatParameters
{
	float TileScale = 0.0f; // 1 / TileSize
	uint32 bEnabled = 0;
	uint32 bFlipSplatV = 0;
	uint32 bFlipNormalY = 0;
};

static_assert(sizeof(FLandscapeSplatParameters) == 16);

// 스플래팅을 위해 C++에서 사용하는 구조체.
struct FLandscapeSplatDesc
{
	UTexture2D* SplatMap = nullptr;
	std::array<UTexture2D*, LandscapeLayerCount> Diffuse{};
	std::array<UTexture2D*, LandscapeLayerCount> Normal{};
	float TileSize = 500.0f;
	bool bFlipSplatV = false;
	bool bFlipNormalY = false;
};

// 지형 하나의 모든 청크가 공유한다. 설정이 바뀌면 새로 만들어 교체한다.
class FLandscapeSplatResources
{
public:
	static TSharedPtr<const FLandscapeSplatResources> Create(const FLandscapeSplatDesc& Desc);
	~FLandscapeSplatResources();

	// 리소스를 바인딩합니다.
	void Bind() const;

private:
	FLandscapeSplatResources();

	// t17부터의 슬롯 순서와 같다. SplatMap, Diffuse x4, Normal x4
	std::array<UTexture2D*, 1 + LandscapeLayerCount * 2> Textures{};
	TUniquePtr<FConstantBuffer> Parameters;
};
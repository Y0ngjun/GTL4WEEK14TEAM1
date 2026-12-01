#include "EnginePCH.h"
#include "LandscapeSplat.h"

#include "Asset/AssetManager.h"
#include "Render/Buffer.h"
#include "Render/RenderCommand.h"
#include "Render/Texture2D.h"
#include <algorithm>

static bool HasSRV(const UTexture2D* Texture)
{
	return Texture && Texture->GetResource() && Texture->GetResource()->GetSRV();
}

FLandscapeSplatResources::FLandscapeSplatResources() = default;
FLandscapeSplatResources::~FLandscapeSplatResources() = default;

TSharedPtr<const FLandscapeSplatResources> FLandscapeSplatResources::Create(const FLandscapeSplatDesc& Desc)
{
	// shared로 감싼 새로운 스마트 포인터 생성
	TSharedPtr<FLandscapeSplatResources> Result(new FLandscapeSplatResources());

	// 상수 버퍼를 새로 만든다.
	Result->Parameters = RenderCommand::CreateConstantBuffer(sizeof(FLandscapeSplatParameters));

	if (!Result->Parameters || !Result->Parameters->GetBuffer())
		return nullptr;

	// 기본값으로 사용할 텍스쳐 포인터를 미리 받아온다.
	UTexture2D* White = UAssetManager::GetAssetByPath<UTexture2D>("WhiteTexture");
	UTexture2D* FlatNormal = UAssetManager::GetAssetByPath<UTexture2D>("FlatNormalTexture");

	// SplatMap을 등록한다.
	const bool bEnabled = HasSRV(Desc.SplatMap);
	Result->Textures[0] = bEnabled ? Desc.SplatMap : nullptr;

	// Diffuse, Normal을 등록한다. 없으면 기본값을 사용.
	for (uint32 Layer = 0; Layer < LandscapeLayerCount; ++Layer)
	{
		Result->Textures[1 + Layer] = HasSRV(Desc.Diffuse[Layer]) ? Desc.Diffuse[Layer] : White;
		Result->Textures[1 + LandscapeLayerCount + Layer] = HasSRV(Desc.Normal[Layer]) ? Desc.Normal[Layer] : FlatNormal;
	}

	// 상수 버퍼에 필요한 값들을 적재한다.
	FLandscapeSplatParameters Data;
	Data.TileScale = 1.0f / std::max(Desc.TileSize, 1.0f);
	Data.bEnabled = bEnabled ? 1u : 0u;
	Data.bFlipSplatV = Desc.bFlipSplatV ? 1u : 0u;
	Data.bFlipNormalY = Desc.bFlipNormalY ? 1u : 0u;
	RenderCommand::UpdateBufferData(Result->Parameters.get(), &Data, sizeof(Data));
	return Result;
}

void FLandscapeSplatResources::Bind() const
{
	for (uint32 Index = 0; Index < Textures.size(); ++Index)
		RenderCommand::BindShaderResource(LandscapeSplatTextureSlot + Index, Textures[Index], EShaderBindFlagBits::Pixel);

	RenderCommand::BindConstantBuffer(LandscapeSplatConstantsSlot, Parameters.get(), EShaderBindFlagBits::Pixel);
	RenderCommand::BindSamplerState(LandscapeSplatSamplerSlot, ESamplerState::LinearClamp, EShaderBindFlagBits::Pixel);
	RenderCommand::BindSamplerState(LandscapeLayerSamplerSlot, ESamplerState::LinearWrap, EShaderBindFlagBits::Pixel);
}
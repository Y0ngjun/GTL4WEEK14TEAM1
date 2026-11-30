#pragma once

#include "Engine/PrimitiveSceneProxy.h"
#include "LandscapeVertexFactory.h"
#include "LandscapeSplat.h"

class ULandscapeComponent;

class FLandscapeComponentSceneProxy : public FPrimitiveSceneProxy
{
public:
	explicit FLandscapeComponentSceneProxy(ULandscapeComponent* Component);
	void UpdateRenderState() override;
	bool HasDynamicMeshElements() const override { return true; }
	void GetDynamicMeshElements(FRenderQueue& Queue, const FViewContext& View) override;

private:
	TArray<TUniquePtr<FLandscapeVertexFactory>> VertexFactories;
	TSharedPtr<const FLandscapeSplatResources> SplatResources;
	int32 ForcedLOD = -1;
	bool bReady = false;
};

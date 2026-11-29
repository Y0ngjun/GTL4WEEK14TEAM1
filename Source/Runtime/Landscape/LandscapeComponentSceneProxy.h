#pragma once

#include "Engine/PrimitiveSceneProxy.h"
#include "LandscapeVertexFactory.h"

class ULandscapeComponent;

class FLandscapeComponentSceneProxy : public FPrimitiveSceneProxy
{
public:
	explicit FLandscapeComponentSceneProxy(ULandscapeComponent* Component);
	void UpdateRenderState() override;
	bool HasDynamicMeshElements() const override { return true; }
	void GetDynamicMeshElements(FRenderQueue& Queue, const FViewContext& View) override;

private:
	FLandscapeVertexFactory VertexFactory;
	bool bReady = false;
};

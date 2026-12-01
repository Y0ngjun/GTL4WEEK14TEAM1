#include "EnginePCH.h"
#include "Render/Buffer.h"
#include "LandscapeComponentSceneProxy.h"
#include "LandscapeComponent.h"
#include "Render/RenderPacket.h"

FLandscapeComponentSceneProxy::FLandscapeComponentSceneProxy(ULandscapeComponent* Component)
    : FPrimitiveSceneProxy(Component)
{
}

void FLandscapeComponentSceneProxy::UpdateRenderState()
{
	UpdateCommonFlags();
	RenderState.reset();
	bReady = false;
	auto* Component = static_cast<ULandscapeComponent*>(GetComponent());
	UMaterial* Material = Component->GetMaterial(0);
	VertexFactories.Reset();
	ForcedLOD = Component->GetForcedLOD();
	SplatResources = Component->GetSplatResources();
	if (!Material || !Component->GetSharedBuffers())
		return;
	for (int32 LOD = 0; LOD < Component->GetSharedBuffers()->GetNumLODs(); ++LOD)
	{
		auto Factory = MakeUnique<FLandscapeVertexFactory>();
		if (!Factory->Init(Component->GetSharedBuffers(), Component->GetHeightmapResource(),
		                   Component->GetSectionBaseX(), Component->GetSectionBaseY(), LOD))
			return;
		VertexFactories.Add(std::move(Factory));
	}

	auto State = MakeShared<FMeshRenderState>();
	State->Sections.Add({Material, 0, Component->GetSharedBuffers()->GetIndexBuffer()->GetIndexCount()});
	RenderState = std::move(State);
	bReady = true;
}

void FLandscapeComponentSceneProxy::GetDynamicMeshElements(FRenderQueue& Queue, const FViewContext& View)
{
	if (!bReady || !RenderState)
		return;
	FRenderPacket& Packet = Queue.AddDefaulted_GetRef();
	Packet.Proxy = this;
	const FVector Delta = GetBounds().Center - View.CameraPosition;
	const int32 LOD = LandscapeRender::SelectLOD(Delta.Length(), GetBounds().Extent.Length(),
	                                             VertexFactories.Num(), View.bOrthographic && ForcedLOD < 0 ? 0 : ForcedLOD);
	Packet.VertexFactory = VertexFactories[LOD].get();
	Packet.LandscapeLOD = LOD;
	Packet.Material = GetSection(0).Material;
	Packet.LandscapeSplat = SplatResources.get();
	Packet.IndexCount = Packet.VertexFactory->GetIndexBuffer()->GetIndexCount();
	Packet.CameraToParticleDistance = Delta.Dot(Delta);
}

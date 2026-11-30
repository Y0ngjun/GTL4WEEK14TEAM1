// Shared full-resolution vertices; LOD index buffers select samples.
Texture2D<float4> LandscapeHeightmap : register(t16);
cbuffer LandscapeVertexParameters : register(b12)
{
    uint2 LandscapeSectionBase;
    uint2 LandscapeHeightmapSize;
    uint LandscapeSubsectionSizeQuads;
    uint3 LandscapePadding;
};

struct FVertexFactoryInput
{
    uint4 Grid : POSITION;
};

FVFIntermediates VF_GetIntermediates(FVertexFactoryInput Input, float4x4 World, float4x4 NormalMatrix)
{
    uint2 Local = Input.Grid.xy + Input.Grid.zw * LandscapeSubsectionSizeQuads;
    uint2 Source = Local + LandscapeSectionBase;
    float4 Sample = LandscapeHeightmap.Load(int3(Source, 0));
    uint2 HeightBytes = uint2(round(saturate(Sample.rg) * 255.0));
    float Height = (float((HeightBytes.x << 8) | HeightBytes.y) - 32768.0) / 128.0;
    float2 Nxy = Sample.ba * 2.0 - 1.0;
    float3 N = normalize(float3(Nxy, sqrt(saturate(1.0 - dot(Nxy, Nxy)))));
    float3 T = float3(N.z, 0.0, -N.x);
    T = dot(T, T) > 1e-8 ? normalize(T) : float3(1, 0, 0);
    float2 UV = float2(Source) / float2(LandscapeHeightmapSize - 1);
    return VF_LocalToWorld(float3(Local, Height), N, float4(T, 1), UV, float4(1, 1, 1, 1), World, NormalMatrix);
}

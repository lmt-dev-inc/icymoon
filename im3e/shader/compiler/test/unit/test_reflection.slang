// Shader compiled by the tests of im3e_shader_compiler to verify shader reflection including entry point names and
// push constants.

struct PushConstants
{
    float4x4 transform;
    // Offset float4x4 = 4x4 elements of size 4 bytes = 64 bytes
    float3 color;
    // Offset float4x4 + float3 = 64 + 3*4 = 76 bytes
    float opacity;
    // Offset float4x4 + float3 + float = 64 + 12 + 4 = 80 bytes
    float3 color2;
    // Offset float4x4 + float3 + float + float3 = 80 + 3*4 = 92 bytes
    // But, with the default memory layout in slang, float3 memory offset must be 16 byte aligned so offset becomes
    // 96 bytes
    float4 tint;
};

[vk::push_constant]
uniform PushConstants constants;

static const float2 Corners[3] = {
    float2(0.0, -0.5),
    float2(0.5, 0.5),
    float2(-0.5, 0.5),
};

[shader("vertex")]
float4 projectCorner(uint vertexId: SV_VertexID) : SV_Position
{
    return mul(constants.transform, float4(Corners[vertexId], 0.0, 1.0));
}

[shader("fragment")]
float4 shaderFlat() : SV_Target
{
    return float4(1.0, 1.0, 0.0, 1.0);
}

[shader("fragment")]
float4 shaderTint(): SV_Target
{
    return constants.tint;
}

[shader("compute")]
[numthreads(8, 8, 1)]
void clearData(uint3 threadId : SV_DispatchThreadID)
{}

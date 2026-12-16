static const float3 Positions[4] = {
    float3(-0.5f, 0.0f, +0.5f),
    float3(-0.5f, 0.0f, -0.5f),
    float3(+0.5f, 0.0f, -0.5f),
    float3(+0.5f, 0.0f, +0.5f),
};

struct PushConstants
{
    float4x4 modelViewProjectionMatrix;
    float4 color;
};

[[vk::push_constant]]
ConstantBuffer<PushConstants> pushConstants;

[shader("vertex")]
float4 vertexMain(uint vertexId : SV_VulkanVertexID) : SV_Position
{
    float4 inputPos = float4(Positions[vertexId], 1.0f);
    return mul(pushConstants.modelViewProjectionMatrix, inputPos);
}

[shader("fragment")]
float4 fragmentMain() : SV_Target
{
    return pushConstants.color;
}

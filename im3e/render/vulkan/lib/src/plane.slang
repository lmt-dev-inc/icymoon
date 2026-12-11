static const float3 Positions[4] = {
    float3(-0.5f, 0.0f, +0.5f),
    float3(-0.5f, 0.0f, -0.5f),
    float3(+0.5f, 0.0f, -0.5f),
    float3(+0.5f, 0.0f, +0.5f),
};

static const float4 Color = float4(0.161f, 0.275f, 0.357f, 1.0f);

struct PushConstants
{
    float4x4 viewProjectionMatrix;
    float4x4 transformMatrix;
};

[[vk::push_constant]]
ConstantBuffer<PushConstants> pushConstants;

[shader("vertex")]
float4 vertexMain(uint vertexId : SV_VulkanVertexID) : SV_Position
{
    float4 inputPos = float4(Positions[vertexId], 1.0f);
    float4x4 mvpMatrix = mul(pushConstants.viewProjectionMatrix, pushConstants.transformMatrix);
    return mul(mvpMatrix, inputPos);
}

[shader("fragment")]
float4 fragmentMain() : SV_Target
{
    return Color;
}

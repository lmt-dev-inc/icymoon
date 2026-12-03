// Triangle drawn by the frame pipeline, with its vertices hard-coded in the vertex shader: it is drawn with
// vkCmdDraw(3, 1, 0, 0), without vertex input. Positions are in view space, where +Y points up, at z = -1 in front of
// the camera, and are projected by the matrix of the push constants. They are listed counter-clockwise as seen from the
// camera, so that the triangle is a front face with VK_FRONT_FACE_COUNTER_CLOCKWISE.

static const float2 Positions[3] = {
    float2(0.0, 0.5),
    float2(-0.5, -0.5),
    float2(0.5, -0.5),
};

static const float4 Color = float4(1.0, 0.5, 0.0, 1.0);

struct PushConstants
{
    float4x4 projection;
};

[[vk::push_constant]]
ConstantBuffer<PushConstants> pushConstants;

[shader("vertex")]
float4 vertexMain(uint vertexId: SV_VulkanVertexID) : SV_Position
{
    float4 inputPos = float4(Positions[vertexId], -1.0, 1.0);
    return mul(pushConstants.projection, inputPos);
}

[shader("fragment")]
float4 fragmentMain() : SV_Target
{
    return Color;
}

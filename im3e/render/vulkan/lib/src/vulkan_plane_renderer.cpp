#include "vulkan_plane_renderer.h"

#include "plane.slang.h"

#include <im3e/shader/compiled_shader.h>
#include <im3e/utils/core/throw_utils.h>
#include <im3e/vulkan/shader_utils.h>
#include <im3e/vulkan/utils.h>

using namespace im3e;

namespace {

struct PushConstants
{
    glm::mat4 modelViewProjectionMatrix;
    glm::vec4 color;
};

class VulkanPlaneRenderer : public IVulkanPlaneRenderer
{
public:
    VulkanPlaneRenderer(std::shared_ptr<IDevice> device, const VulkanRenderTargetFormat& format)
      : m_device(throwIfArgNull(std::move(device), "Vulkan plane renderer requires a device"))
      , m_shader(shaders::getPlaneShader())
      , m_vkPipelineLayout(createVkPipelineLayout(*m_device, m_shader))
      , m_vkPipeline(createVkGraphicsPipeline(*m_device, m_vkPipelineLayout.get(), m_shader,
                                              GraphicsPipelineConfig{
                                                  .vkColorFormat = format.vkColorFormat,
                                                  .vkDepthFormat = format.vkDepthFormat,
                                                  .vkPrimitiveTopology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_FAN,
                                                  .vkSampleCount = format.vkSampleCount,
                                              }))
    {
    }

    void prepareExecution(const ICommandBuffer& commandBuffer, const Context& context,
                          const std::vector<std::shared_ptr<IPlane>>& planes) override
    {
        const auto vkCommandBuffer = commandBuffer.getVkCommandBuffer();
        auto& fcts = m_device->getFcts();
        const auto& reflection = m_shader.getReflection();

        fcts.vkCmdBindPipeline(vkCommandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, m_vkPipeline.get());

        const auto& pushConstantsReflection = reflection.pushConstants.value();
        const auto vkShaderStages = convertToVkShaderStageFlags(pushConstantsReflection.shaderStages);

        PushConstants pushConstants{};

        for (auto& plane : planes)
        {
            pushConstants.modelViewProjectionMatrix = context.viewProjectionMatrix * plane->getTransformMatrix();
            pushConstants.color = plane->getColor().toVec4();

            fcts.vkCmdPushConstants(vkCommandBuffer, m_vkPipelineLayout.get(), vkShaderStages,
                                    pushConstantsReflection.offset, pushConstantsReflection.size, &pushConstants);
            fcts.vkCmdDraw(vkCommandBuffer, 4U, 1U, 0U, 0U);
        }
    }

private:
    std::shared_ptr<IDevice> m_device;

    const CompiledShader& m_shader;
    VkUniquePtr<VkPipelineLayout> m_vkPipelineLayout;
    VkUniquePtr<VkPipeline> m_vkPipeline;
};

}  // namespace

auto im3e::createVulkanPlaneRenderer(std::shared_ptr<IDevice> device, const VulkanRenderTargetFormat& format)
    -> std::unique_ptr<IVulkanPlaneRenderer>
{
    return std::make_unique<VulkanPlaneRenderer>(std::move(device), format);
}

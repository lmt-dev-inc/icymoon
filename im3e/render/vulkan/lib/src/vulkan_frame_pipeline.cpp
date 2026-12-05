#include "vulkan_frame_pipeline.h"

#include "triangle.slang.h"

#include <im3e/utils/core/throw_utils.h>
#include <im3e/utils/loggers.h>
#include <im3e/vulkan/image.h>
#include <im3e/vulkan/shader_utils.h>
#include <im3e/vulkan/utils.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <cstdint>
#include <utility>

using namespace im3e;

namespace {

constexpr auto ColorVkFormat = VK_FORMAT_R8G8B8A8_UNORM;

auto calculatePerspectiveMatrix(const ICamera& camera, float aspectRatio) -> glm::mat4
{
    // GLM builds OpenGL's clip space, where y points up. Flipping y gives Vulkan's, which is the project's convention
    // (see "Projection matrices" in docs/standards/math_conventions.md).
    auto matrix = glm::perspective(camera.getFovY(), aspectRatio, camera.getNear(), camera.getFar());
    matrix[1][1] *= -1.0F;
    return matrix;
}

class VulkanFramePipeline : public IFramePipeline
{
public:
    explicit VulkanFramePipeline(std::shared_ptr<IVulkanRenderContext> context, std::shared_ptr<ICamera> camera)
      : m_context(throwIfArgNull(std::move(context), "Vulkan frame pipeline requires a context"))
      , m_device(m_context->getDevice())
      , m_logger(m_device->createLogger("VulkanFramePipeline"))
      , m_camera(throwIfArgNull(std::move(camera), "Vulkan frame pipeline requires a camera"))
      , m_shader(shaders::getTriangleShader())
      , m_vkPipelineLayout(createVkPipelineLayout(*m_device, m_shader))
      , m_vkPipeline(createVkGraphicsPipeline(*m_device, m_vkPipelineLayout.get(), m_shader,
                                              GraphicsPipelineConfig{
                                                  .vkColorFormat = ColorVkFormat,
                                              }))
    {
    }

    void prepareExecution(const ICommandBuffer& commandBuffer, const VkExtent2D& vkViewportSize,
                          std::shared_ptr<IImage> outputImage) override
    {
        {
            auto barrier = commandBuffer.startScopedBarrier("barrierBeforeRendering");
            barrier->addImageBarrier(*m_image, ImageBarrierConfig{
                                                   .vkDstStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                                                   .vkDstAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
                                                   .vkLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                                               });
        }

        const auto vkCommandBuffer = commandBuffer.getVkCommandBuffer();
        auto& fcts = m_device->getFcts();
        const auto& reflection = m_shader.getReflection();
        {
            const VkRenderingAttachmentInfo vkColorAttachmentInfo{
                .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
                .imageView = m_imageView->getVkImageView(),
                .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
                .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
                .clearValue = VkClearValue{},
            };
            const VkRenderingInfo vkRenderingInfo{
                .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
                .renderArea = VkRect2D{.extent = vkViewportSize},
                .layerCount = 1U,
                .colorAttachmentCount = 1U,
                .pColorAttachments = &vkColorAttachmentInfo,
            };
            fcts.vkCmdBeginRendering(vkCommandBuffer, &vkRenderingInfo);
            fcts.vkCmdBindPipeline(vkCommandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, m_vkPipeline.get());

            const VkViewport vkViewport{
                .width = static_cast<float>(vkViewportSize.width),
                .height = static_cast<float>(vkViewportSize.height),
                .minDepth = 0.0F,
                .maxDepth = 1.0F,
            };
            fcts.vkCmdSetViewport(vkCommandBuffer, 0U, 1U, &vkViewport);

            const VkRect2D vkScissor{.extent = vkViewportSize};
            fcts.vkCmdSetScissor(vkCommandBuffer, 0U, 1U, &vkScissor);

            throwIfFalse<std::logic_error>(reflection.pushConstants.has_value(),
                                           "Unexpected error: shader expected to have push constant");
            {
                const auto aspectRatio = static_cast<float>(vkViewportSize.width) /
                                         static_cast<float>(vkViewportSize.height);
                const auto viewMatrix = m_camera->getViewMatrix();
                const auto perspectiveMatrix = calculatePerspectiveMatrix(*m_camera, aspectRatio);
                const auto viewProjectionMatrix = perspectiveMatrix * viewMatrix;

                const auto& pushConstantsReflection = reflection.pushConstants.value();
                const auto vkShaderStages = convertToVkShaderStageFlags(pushConstantsReflection.shaderStages);
                fcts.vkCmdPushConstants(vkCommandBuffer, m_vkPipelineLayout.get(), vkShaderStages,
                                        pushConstantsReflection.offset, pushConstantsReflection.size,
                                        &viewProjectionMatrix);
            }
            fcts.vkCmdDraw(vkCommandBuffer, 3U, 1U, 0U, 0U);

            fcts.vkCmdEndRendering(vkCommandBuffer);
        }

        {
            auto barrier = commandBuffer.startScopedBarrier("barrierAfterRendering");
            barrier->addImageBarrier(*m_image, ImageBarrierConfig{
                                                   .vkDstStageMask = VK_PIPELINE_STAGE_2_BLIT_BIT,
                                                   .vkDstAccessMask = VK_ACCESS_2_TRANSFER_READ_BIT,
                                                   .vkLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                                               });
            barrier->addImageBarrier(*outputImage, ImageBarrierConfig{
                                                       .vkDstStageMask = VK_PIPELINE_STAGE_2_BLIT_BIT,
                                                       .vkDstAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT,
                                                       .vkLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                                                   });
        }

        const VkOffset3D vkEndOffset{
            .x = static_cast<int32_t>(vkViewportSize.width),
            .y = static_cast<int32_t>(vkViewportSize.height),
            .z = 1,
        };
        const VkImageBlit vkRegion{
            .srcSubresource = m_image->getVkSubresourceLayers(),
            .srcOffsets = {VkOffset3D{}, vkEndOffset},
            .dstSubresource = outputImage->getVkSubresourceLayers(),
            .dstOffsets = {VkOffset3D{}, vkEndOffset},
        };
        fcts.vkCmdBlitImage(vkCommandBuffer, m_image->getVkImage(), VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                            outputImage->getVkImage(), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1U, &vkRegion,
                            VK_FILTER_NEAREST);
    }

    void resize(const VkExtent2D& vkExtent, [[maybe_unused]] uint32_t frameInFlightCount) override
    {
        m_image = m_device->getImageFactory()->createImage(ImageConfig{
            .name = "VulkanPipelineImage",
            .vkExtent = vkExtent,
            .vkFormat = ColorVkFormat,
            .vkUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
        });
        m_imageView = m_image->createView();
    }

    auto getDevice() const -> std::shared_ptr<const IDevice> override { return m_device; }

private:
    std::shared_ptr<IVulkanRenderContext> m_context;
    std::shared_ptr<IDevice> m_device;
    std::unique_ptr<ILogger> m_logger;
    std::shared_ptr<ICamera> m_camera;

    const CompiledShader& m_shader;
    VkUniquePtr<VkPipelineLayout> m_vkPipelineLayout;
    VkUniquePtr<VkPipeline> m_vkPipeline;
    std::unique_ptr<IImage> m_image;
    std::unique_ptr<IImageView> m_imageView;
};

}  // namespace

auto im3e::createVulkanFramePipeline(std::shared_ptr<IVulkanRenderContext> context, std::shared_ptr<ICamera> camera)
    -> std::unique_ptr<IFramePipeline>
{
    return std::make_unique<VulkanFramePipeline>(std::move(context), std::move(camera));
}

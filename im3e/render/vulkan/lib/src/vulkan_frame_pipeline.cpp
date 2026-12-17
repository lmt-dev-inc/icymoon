#include "vulkan_frame_pipeline.h"

#include "vulkan_plane_renderer.h"

#include <im3e/utils/core/throw_utils.h>
#include <im3e/utils/loggers.h>
#include <im3e/vulkan/image.h>
#include <im3e/vulkan/shader_utils.h>
#include <im3e/vulkan/utils.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <cstdint>
#include <stdexcept>
#include <utility>

using namespace im3e;

namespace {

constexpr auto ColorVkFormat = VK_FORMAT_R8G8B8A8_UNORM;
constexpr auto DepthVkFormat = VK_FORMAT_D32_SFLOAT;

auto calculateViewProjectionMatrix(const VkExtent2D& vkViewportSize, const ICamera& camera)
{
    const auto aspectRatio = static_cast<float>(vkViewportSize.width) / static_cast<float>(vkViewportSize.height);
    const auto viewMatrix = camera.getViewMatrix();
    const auto perspectiveMatrix = calculatePerspectiveProjection(camera, aspectRatio);
    return perspectiveMatrix * viewMatrix;
}

auto createViewportFromExtent(const VkExtent2D& vkViewportSize)
{
    return VkViewport{
        .width = static_cast<float>(vkViewportSize.width),
        .height = static_cast<float>(vkViewportSize.height),
        .minDepth = 0.0F,
        .maxDepth = 1.0F,
    };
}

auto createImageBlitRegion(const VkExtent2D& vkViewportSize, const IImage& srcImage, const IImage& dstImage)
{
    const VkOffset3D vkEndOffset{
        .x = static_cast<int32_t>(vkViewportSize.width),
        .y = static_cast<int32_t>(vkViewportSize.height),
        .z = 1,
    };
    return VkImageBlit{
        .srcSubresource = srcImage.getVkSubresourceLayers(),
        .srcOffsets = {VkOffset3D{}, vkEndOffset},
        .dstSubresource = dstImage.getVkSubresourceLayers(),
        .dstOffsets = {VkOffset3D{}, vkEndOffset},
    };
}

class VulkanFramePipeline : public IFramePipeline
{
public:
    explicit VulkanFramePipeline(std::shared_ptr<IVulkanRenderContext> context, std::shared_ptr<IScene> scene,
                                 std::shared_ptr<ICamera> camera)
      : m_context(throwIfArgNull(std::move(context), "Vulkan frame pipeline requires a context"))
      , m_device(m_context->getDevice())
      , m_logger(m_device->createLogger("VulkanFramePipeline"))
      , m_scene(throwIfArgNull(std::move(scene), "Vulkan frame pipeline requires a scene"))
      , m_camera(throwIfArgNull(std::move(camera), "Vulkan frame pipeline requires a camera"))
      , m_planeRenderer(createVulkanPlaneRenderer(m_device, ColorVkFormat, DepthVkFormat))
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
            barrier->addImageBarrier(*m_depthBuffer,
                                     ImageBarrierConfig{
                                         .vkDstStageMask = VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT |
                                                           VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT,
                                         .vkDstAccessMask = VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT |
                                                            VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
                                         .vkLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
                                     });
        }

        const auto vkCommandBuffer = commandBuffer.getVkCommandBuffer();
        auto& fcts = m_device->getFcts();
        {
            const VkRenderingAttachmentInfo vkColorAttachmentInfo{
                .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
                .imageView = m_imageView->getVkImageView(),
                .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
                .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
                .clearValue = VkClearValue{},
            };
            const VkRenderingAttachmentInfo vkDepthAttachmentInfo{
                .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
                .imageView = m_depthBufferView->getVkImageView(),
                .imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
                .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
                .storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
                .clearValue = VkClearValue{.depthStencil{.depth = 0.0F}},
            };
            const VkRenderingInfo vkRenderingInfo{
                .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
                .renderArea = VkRect2D{.extent = vkViewportSize},
                .layerCount = 1U,
                .colorAttachmentCount = 1U,
                .pColorAttachments = &vkColorAttachmentInfo,
                .pDepthAttachment = &vkDepthAttachmentInfo,
            };
            fcts.vkCmdBeginRendering(vkCommandBuffer, &vkRenderingInfo);

            const auto vkViewport = createViewportFromExtent(vkViewportSize);
            fcts.vkCmdSetViewport(vkCommandBuffer, 0U, 1U, &vkViewport);

            const VkRect2D vkScissor{.extent = vkViewportSize};
            fcts.vkCmdSetScissor(vkCommandBuffer, 0U, 1U, &vkScissor);

            const auto viewProjectionMatrix = calculateViewProjectionMatrix(vkViewportSize, *m_camera);
            m_planeRenderer->prepareExecution(commandBuffer,
                                              IVulkanPlaneRenderer::Context{
                                                  .viewProjectionMatrix = viewProjectionMatrix,
                                              },
                                              m_scene->getPlanes());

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

        const auto vkRegion = createImageBlitRegion(vkViewportSize, *m_image, *outputImage);
        fcts.vkCmdBlitImage(vkCommandBuffer, m_image->getVkImage(), VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                            outputImage->getVkImage(), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1U, &vkRegion,
                            VK_FILTER_NEAREST);
    }

    void resize(const VkExtent2D& vkExtent, [[maybe_unused]] uint32_t frameInFlightCount) override
    {
        auto imageFactory = m_device->getImageFactory();

        m_image = imageFactory->createImage(ImageConfig{
            .name = "VulkanPipelineImage",
            .vkExtent = vkExtent,
            .vkFormat = ColorVkFormat,
            .vkUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
        });
        m_imageView = m_image->createView();

        m_depthBuffer = imageFactory->createImage(ImageConfig{
            .name = "VulkanPipelineDepthBuffer",
            .vkExtent = vkExtent,
            .vkFormat = DepthVkFormat,
            .vkUsage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
        });
        m_depthBufferView = m_depthBuffer->createView();
    }

    auto getDevice() const -> std::shared_ptr<const IDevice> override { return m_device; }

private:
    std::shared_ptr<IVulkanRenderContext> m_context;
    std::shared_ptr<IDevice> m_device;
    std::unique_ptr<ILogger> m_logger;
    std::shared_ptr<IScene> m_scene;
    std::shared_ptr<ICamera> m_camera;

    std::unique_ptr<IVulkanPlaneRenderer> m_planeRenderer;

    std::unique_ptr<IImage> m_image;
    std::unique_ptr<IImageView> m_imageView;

    std::unique_ptr<IImage> m_depthBuffer;
    std::unique_ptr<IImageView> m_depthBufferView;
};

}  // namespace

auto im3e::createVulkanFramePipeline(std::shared_ptr<IVulkanRenderContext> context, std::shared_ptr<IScene> scene,
                                     std::shared_ptr<ICamera> camera) -> std::unique_ptr<IFramePipeline>
{
    return std::make_unique<VulkanFramePipeline>(std::move(context), std::move(scene), std::move(camera));
}

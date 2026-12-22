#include "vulkan_render_target.h"

#include <im3e/utils/core/throw_utils.h>
#include <im3e/vulkan/image.h>

#include <cstdint>
#include <stdexcept>
#include <utility>

using namespace im3e;

namespace {

auto throwIfFormatInvalid(VulkanRenderTargetFormat format) -> VulkanRenderTargetFormat
{
    throwIfFalse<std::invalid_argument>(format.vkColorFormat != VK_FORMAT_UNDEFINED,
                                        "Vulkan render target requires a defined color format");
    throwIfFalse<std::invalid_argument>(format.vkDepthFormat != VK_FORMAT_UNDEFINED,
                                        "Vulkan render target requires a defined depth format");
    return format;
}

void setupPreRenderBarriers(const ICommandBuffer& commandBuffer, IImage& image, IImage& depthBuffer,
                            IImage& outputImage)
{
    auto barrier = commandBuffer.startScopedBarrier("barrierBeforeRendering");
    barrier->addImageBarrier(image, ImageBarrierConfig{
                                        .vkDstStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                                        .vkDstAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
                                        .vkLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                                    });
    barrier->addImageBarrier(depthBuffer, ImageBarrierConfig{
                                              .vkDstStageMask = VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT |
                                                                VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT,
                                              .vkDstAccessMask = VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT |
                                                                 VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
                                              .vkLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
                                          });
    if (image.getConfig().vkSampleCount != VK_SAMPLE_COUNT_1_BIT)
    {
        barrier->addImageBarrier(outputImage, ImageBarrierConfig{
                                                  .vkDstStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                                                  .vkDstAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
                                                  .vkLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                                              });
    }
}

auto createColorAttachmentInfo(const IImage& colorImage, const IImage& outputImage) -> VkRenderingAttachmentInfo
{
    VkRenderingAttachmentInfo vkColorAttachmentInfo{
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .imageView = colorImage.getView()->getVkImageView(),
        .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
        // When not multisampled, the image must be stored so that it can be later blit into the output image:
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
        .clearValue = VkClearValue{.color{.float32{0.0F, 0.0F, 0.0F, 1.0F}}},
    };
    if (colorImage.getConfig().vkSampleCount != VK_SAMPLE_COUNT_1_BIT)
    {
        // When multisampled, the image never needs to store as we resolve directly into the output image view:
        vkColorAttachmentInfo.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        vkColorAttachmentInfo.resolveMode = VK_RESOLVE_MODE_AVERAGE_BIT;
        const auto outputImageView = throwIfNull<std::invalid_argument>(
            outputImage.getView(),
            "Vulkan render target requires an output image with the color attachment usage to resolve into");
        vkColorAttachmentInfo.resolveImageView = outputImageView->getVkImageView();
        vkColorAttachmentInfo.resolveImageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    }
    return vkColorAttachmentInfo;
}

auto createDepthAttachmentInfo(const IImageView& depthBufferView) -> VkRenderingAttachmentInfo
{
    return VkRenderingAttachmentInfo{
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .imageView = depthBufferView.getVkImageView(),
        .imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
        .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
        .storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
        .clearValue = VkClearValue{.depthStencil{.depth = 0.0F}},
    };
}

auto createRenderingInfo(const VkExtent2D& vkViewportSize, const VkRenderingAttachmentInfo& vkColorAttachmentInfo,
                         const VkRenderingAttachmentInfo& vkDepthAttachmentInfo) -> VkRenderingInfo
{
    return VkRenderingInfo{
        .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
        .renderArea = VkRect2D{.extent = vkViewportSize},
        .layerCount = 1U,
        .colorAttachmentCount = 1U,
        .pColorAttachments = &vkColorAttachmentInfo,
        .pDepthAttachment = &vkDepthAttachmentInfo,
    };
}

auto createViewportFromExtent(const VkExtent2D& vkViewportSize) -> VkViewport
{
    return VkViewport{
        .width = static_cast<float>(vkViewportSize.width),
        .height = static_cast<float>(vkViewportSize.height),
        .minDepth = 0.0F,
        .maxDepth = 1.0F,
    };
}

void setupPreBlitBarriers(const ICommandBuffer& commandBuffer, IImage& image, IImage& outputImage)
{
    auto barrier = commandBuffer.startScopedBarrier("barrierAfterRendering");
    barrier->addImageBarrier(image, ImageBarrierConfig{
                                        .vkDstStageMask = VK_PIPELINE_STAGE_2_BLIT_BIT,
                                        .vkDstAccessMask = VK_ACCESS_2_TRANSFER_READ_BIT,
                                        .vkLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                                    });
    barrier->addImageBarrier(outputImage, ImageBarrierConfig{
                                              .vkDstStageMask = VK_PIPELINE_STAGE_2_BLIT_BIT,
                                              .vkDstAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT,
                                              .vkLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                                          });
}

auto createImageBlitRegion(const VkExtent2D& vkViewportSize, const IImage& srcImage, const IImage& dstImage)
    -> VkImageBlit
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

class VulkanRenderTarget : public IVulkanRenderTarget
{
public:
    VulkanRenderTarget(std::shared_ptr<IDevice> device, VulkanRenderTargetFormat format, VkExtent2D vkExtent)
      : m_device(throwIfArgNull(std::move(device), "Vulkan render target requires a device"))
      , m_imageFactory(m_device->getImageFactory())
      , m_format(throwIfFormatInvalid(std::move(format)))
      , m_vkExtent(std::move(vkExtent))

      , m_image(m_imageFactory->createImage(ImageConfig{
            .name = "VulkanPipelineImage",
            .vkExtent = vkExtent,
            .vkFormat = m_format.vkColorFormat,
            .vkUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
            .vkSampleCount = format.vkSampleCount,
        }))
      , m_depthBuffer(m_imageFactory->createImage(ImageConfig{
            .name = "VulkanPipelineDepthBuffer",
            .vkExtent = vkExtent,
            .vkFormat = m_format.vkDepthFormat,
            .vkUsage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
            .vkSampleCount = format.vkSampleCount,
        }))
    {
    }

    auto startScopedRendering(const ICommandBuffer& commandBuffer, const VkExtent2D& vkViewportSize,
                              std::shared_ptr<IImage> outputImage) -> UniquePtrWithDeleter<void> override
    {
        const auto vkCommandBuffer = commandBuffer.getVkCommandBuffer();
        auto& fcts = m_device->getFcts();

        setupPreRenderBarriers(commandBuffer, *m_image, *m_depthBuffer, *outputImage);
        {
            // The images are color and depth attachments, so they have views:
            const auto vkColorAttachmentInfo = createColorAttachmentInfo(*m_image, *outputImage);
            const auto vkDepthAttachmentInfo = createDepthAttachmentInfo(*m_depthBuffer->getView());
            const auto vkRenderingInfo = createRenderingInfo(vkViewportSize, vkColorAttachmentInfo,
                                                             vkDepthAttachmentInfo);
            fcts.vkCmdBeginRendering(vkCommandBuffer, &vkRenderingInfo);
        }

        const auto vkViewport = createViewportFromExtent(vkViewportSize);
        fcts.vkCmdSetViewport(vkCommandBuffer, 0U, 1U, &vkViewport);

        const VkRect2D vkScissor{.extent = vkViewportSize};
        fcts.vkCmdSetScissor(vkCommandBuffer, 0U, 1U, &vkScissor);

        return UniquePtrWithDeleter<void>(
            this, [this, &commandBuffer, vkViewportSize, outputImage = std::move(outputImage)](auto*) {
                _endRendering(commandBuffer, vkViewportSize, std::move(outputImage));
            });
    }

    auto getFormat() const -> const VulkanRenderTargetFormat& override { return m_format; }
    auto getExtent() const -> const VkExtent2D& override { return m_vkExtent; }

private:
    void _endRendering(const ICommandBuffer& commandBuffer, const VkExtent2D& vkViewportSize,
                       std::shared_ptr<IImage> outputImage)
    {
        const auto vkCommandBuffer = commandBuffer.getVkCommandBuffer();
        auto& fcts = m_device->getFcts();

        fcts.vkCmdEndRendering(vkCommandBuffer);

        if (m_image->getConfig().vkSampleCount == VK_SAMPLE_COUNT_1_BIT)
        {
            setupPreBlitBarriers(commandBuffer, *m_image, *outputImage);

            const auto vkRegion = createImageBlitRegion(vkViewportSize, *m_image, *outputImage);
            fcts.vkCmdBlitImage(vkCommandBuffer, m_image->getVkImage(), VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                                outputImage->getVkImage(), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1U, &vkRegion,
                                VK_FILTER_NEAREST);
        }
    }

    std::shared_ptr<IDevice> m_device;
    std::shared_ptr<const IImageFactory> m_imageFactory;

    VulkanRenderTargetFormat m_format;
    VkExtent2D m_vkExtent;

    std::unique_ptr<IImage> m_image;
    std::unique_ptr<IImage> m_depthBuffer;
};

}  // namespace

auto im3e::createVulkanRenderTarget(std::shared_ptr<IDevice> device, VulkanRenderTargetFormat format,
                                    VkExtent2D vkExtent) -> std::unique_ptr<IVulkanRenderTarget>
{
    return std::make_unique<VulkanRenderTarget>(std::move(device), std::move(format), std::move(vkExtent));
}

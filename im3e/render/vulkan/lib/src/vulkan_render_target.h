#pragma once

#include "vulkan_render_target_format.h"

#include <im3e/utils/core/types.h>
#include <im3e/vulkan/command_buffer.h>
#include <im3e/vulkan/device.h>

#include <memory>

namespace im3e {

/// @brief Color image and depth buffer that renderers draw into, whose result is written to an output image.
class IVulkanRenderTarget
{
public:
    virtual ~IVulkanRenderTarget() = default;

    /// @brief Begin rendering into the render target, until the returned object is destroyed.
    ///
    /// Renderers record their draws between this call and the destruction of the returned object. At the end of the
    /// scope, the result is in the output image: resolved into it when multisampled, blitted to it otherwise.
    ///
    /// @pre The command buffer and the render target outlive the returned object.
    /// @param commandBuffer Command buffer the rendering commands are recorded into.
    /// @param vkViewportSize Size of the content to render, from the top-left corner. Width and height must be greater
    /// than zero, and not larger than the extent of the render target, nor than the output image.
    /// @param outputImage Image the result is written to. Its format must be the color format of the render target:
    /// a multisampled image is resolved into it, which doesn't convert formats. It must have
    /// `VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT` when the render target is multisampled, as it is resolved into through its
    /// view, and `VK_IMAGE_USAGE_TRANSFER_DST_BIT` otherwise, as it is the destination of a blit.
    /// @return Object that ends rendering when destroyed.
    virtual auto startScopedRendering(const ICommandBuffer& commandBuffer, const VkExtent2D& vkViewportSize,
                                      std::shared_ptr<IImage> outputImage) -> UniquePtrWithDeleter<void> = 0;

    virtual auto getFormat() const -> const VulkanRenderTargetFormat& = 0;
    virtual auto getExtent() const -> const VkExtent2D& = 0;
};

auto createVulkanRenderTarget(std::shared_ptr<IDevice> device, VulkanRenderTargetFormat format, VkExtent2D vkExtent)
    -> std::unique_ptr<IVulkanRenderTarget>;

}  // namespace im3e

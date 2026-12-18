#pragma once

#include "vulkan_render_context.h"
#include "vulkan_render_target_format.h"

#include <im3e/utils/core/types.h>
#include <im3e/vulkan/command_buffer.h>

#include <memory>

namespace im3e {

class IVulkanRenderTarget
{
public:
    virtual ~IVulkanRenderTarget() = default;

    virtual auto startScopedRendering(const ICommandBuffer& commandBuffer, const VkExtent2D& vkViewportSize,
                                      std::shared_ptr<IImage> outputImage) -> UniquePtrWithDeleter<void> = 0;

    virtual auto getFormat() const -> const VulkanRenderTargetFormat& = 0;
    virtual auto getExtent() const -> const VkExtent2D& = 0;
};

auto createVulkanRenderTarget(std::shared_ptr<IDevice> device, VulkanRenderTargetFormat format, VkExtent2D vkExtent)
    -> std::unique_ptr<IVulkanRenderTarget>;

}  // namespace im3e

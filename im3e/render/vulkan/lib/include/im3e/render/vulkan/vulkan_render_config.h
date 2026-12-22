#pragma once

#include <vulkan/vulkan.h>

namespace im3e {

struct VulkanRenderConfig
{
    VkSampleCountFlagBits vkSampleCount = VK_SAMPLE_COUNT_4_BIT;

    auto operator==(const VulkanRenderConfig&) const -> bool = default;
};

}  // namespace im3e

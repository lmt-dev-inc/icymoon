#pragma once

#include <vulkan/vulkan.h>

namespace im3e {

struct VulkanRenderTargetFormat
{
    VkFormat vkColorFormat{};
    VkFormat vkDepthFormat{};
    VkSampleCountFlagBits vkSampleCount = VK_SAMPLE_COUNT_1_BIT;
};

}  // namespace im3e

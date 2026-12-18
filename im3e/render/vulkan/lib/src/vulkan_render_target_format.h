#pragma once

#include <vulkan/vulkan.h>

namespace im3e {

struct VulkanRenderTargetFormat
{
    VkFormat vkColorFormat{};
    VkFormat vkDepthFormat{};
};

}  // namespace im3e

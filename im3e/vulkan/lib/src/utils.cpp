#include <im3e/vulkan/utils.h>

#include <fmt/format.h>

#include <bit>
#include <cstdint>
#include <stdexcept>

using namespace im3e;

auto im3e::getFormatProperties(VkFormat vkFormat) -> FormatProperties
{
    switch (vkFormat)
    {
        case VK_FORMAT_B8G8R8_SRGB:
        case VK_FORMAT_B8G8R8_UNORM:
        case VK_FORMAT_B8G8R8_SNORM:
        case VK_FORMAT_R8G8B8_SRGB:
        case VK_FORMAT_R8G8B8_UNORM:
        case VK_FORMAT_R8G8B8_SNORM:
            return FormatProperties{.sizeInBytes = 3U, .componentSizeInBytes = 1U, .componentCount = 3U};

        case VK_FORMAT_B8G8R8A8_SRGB:
        case VK_FORMAT_B8G8R8A8_UNORM:
        case VK_FORMAT_B8G8R8A8_SNORM:
        case VK_FORMAT_R8G8B8A8_SRGB:
        case VK_FORMAT_R8G8B8A8_UNORM:
        case VK_FORMAT_R8G8B8A8_SNORM:
            return FormatProperties{.sizeInBytes = 4U, .componentSizeInBytes = 1U, .componentCount = 4U};

        case VK_FORMAT_R32G32_SFLOAT:
            return FormatProperties{.sizeInBytes = 8U, .componentSizeInBytes = 4U, .componentCount = 2U};
        case VK_FORMAT_R32G32B32_SFLOAT:
            return FormatProperties{.sizeInBytes = 12U, .componentSizeInBytes = 4U, .componentCount = 3U};
        case VK_FORMAT_R32G32B32A32_SFLOAT:
            return FormatProperties{.sizeInBytes = 16U, .componentSizeInBytes = 4U, .componentCount = 4U};
        case VK_FORMAT_BC1_RGB_SRGB_BLOCK:
            return FormatProperties{.sizeInBytes = 0U, .componentSizeInBytes = 0U, .componentCount = 0U};
        default:
            throw std::invalid_argument(
                fmt::format("Could not get VkFormat properties for {}: not supported", static_cast<int>(vkFormat)));
    }
}

auto im3e::getUnormFormat(VkFormat vkFormat) -> VkFormat
{
    switch (vkFormat)
    {
        case VK_FORMAT_R8_SRGB: return VK_FORMAT_R8_UNORM;
        case VK_FORMAT_R8G8_SRGB: return VK_FORMAT_R8G8_UNORM;
        case VK_FORMAT_R8G8B8_SRGB: return VK_FORMAT_R8G8B8_UNORM;
        case VK_FORMAT_B8G8R8_SRGB: return VK_FORMAT_B8G8R8_UNORM;
        case VK_FORMAT_R8G8B8A8_SRGB: return VK_FORMAT_R8G8B8A8_UNORM;
        case VK_FORMAT_B8G8R8A8_SRGB: return VK_FORMAT_B8G8R8A8_UNORM;
        case VK_FORMAT_A8B8G8R8_SRGB_PACK32: return VK_FORMAT_A8B8G8R8_UNORM_PACK32;
        default: return vkFormat;
    }
}

auto im3e::isSrgb(VkFormat vkFormat) -> bool
{
    // VkFormat values have no bit or pattern that marks sRGB formats, so they are listed.
    switch (vkFormat)
    {
        case VK_FORMAT_R8_SRGB:
        case VK_FORMAT_R8G8_SRGB:
        case VK_FORMAT_R8G8B8_SRGB:
        case VK_FORMAT_B8G8R8_SRGB:
        case VK_FORMAT_R8G8B8A8_SRGB:
        case VK_FORMAT_B8G8R8A8_SRGB:
        case VK_FORMAT_A8B8G8R8_SRGB_PACK32:
        case VK_FORMAT_BC1_RGB_SRGB_BLOCK:
        case VK_FORMAT_BC1_RGBA_SRGB_BLOCK:
        case VK_FORMAT_BC2_SRGB_BLOCK:
        case VK_FORMAT_BC3_SRGB_BLOCK:
        case VK_FORMAT_BC7_SRGB_BLOCK:
        case VK_FORMAT_ETC2_R8G8B8_SRGB_BLOCK:
        case VK_FORMAT_ETC2_R8G8B8A1_SRGB_BLOCK:
        case VK_FORMAT_ETC2_R8G8B8A8_SRGB_BLOCK:
        case VK_FORMAT_ASTC_4x4_SRGB_BLOCK:
        case VK_FORMAT_ASTC_5x4_SRGB_BLOCK:
        case VK_FORMAT_ASTC_5x5_SRGB_BLOCK:
        case VK_FORMAT_ASTC_6x5_SRGB_BLOCK:
        case VK_FORMAT_ASTC_6x6_SRGB_BLOCK:
        case VK_FORMAT_ASTC_8x5_SRGB_BLOCK:
        case VK_FORMAT_ASTC_8x6_SRGB_BLOCK:
        case VK_FORMAT_ASTC_8x8_SRGB_BLOCK:
        case VK_FORMAT_ASTC_10x5_SRGB_BLOCK:
        case VK_FORMAT_ASTC_10x6_SRGB_BLOCK:
        case VK_FORMAT_ASTC_10x8_SRGB_BLOCK:
        case VK_FORMAT_ASTC_10x10_SRGB_BLOCK:
        case VK_FORMAT_ASTC_12x10_SRGB_BLOCK:
        case VK_FORMAT_ASTC_12x12_SRGB_BLOCK:
        case VK_FORMAT_PVRTC1_2BPP_SRGB_BLOCK_IMG:
        case VK_FORMAT_PVRTC1_4BPP_SRGB_BLOCK_IMG:
        case VK_FORMAT_PVRTC2_2BPP_SRGB_BLOCK_IMG:
        case VK_FORMAT_PVRTC2_4BPP_SRGB_BLOCK_IMG: return true;
        default: return false;
    }
}

auto im3e::getSupportedSampleCount(const VkPhysicalDeviceLimits& vkLimits, VkSampleCountFlagBits vkRequestedCount)
    -> VkSampleCountFlagBits
{
    // We assume that both color and depth attachments are used, which must share the same sample count:
    const auto vkSupportedCounts = vkLimits.framebufferColorSampleCounts & vkLimits.framebufferDepthSampleCounts;

    // Each count is a single bit whose value is the count, so the candidates are the powers of two from the requested
    // count down to 2:
    for (auto count = std::bit_floor(static_cast<uint32_t>(vkRequestedCount)); count > 1U; count >>= 1U)
    {
        if (vkFlagsContain(vkSupportedCounts, count))
        {
            return static_cast<VkSampleCountFlagBits>(count);
        }
    }
    return VK_SAMPLE_COUNT_1_BIT;
}

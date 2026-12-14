#pragma once

#include <im3e/vulkan/device.h>
#include <im3e/vulkan/frame_pipeline.h>
#include <im3e/vulkan/image.h>
#include <im3e/vulkan/utils.h>

#include <GLFW/glfw3.h>

namespace im3e {

/// @brief Vulkan back-end for rendering ImGui.
/// @note An ImguiContext must be made active while using the back-end.
class ImguiVulkanBackend
{
public:
    /// @param vkOutputViewFormat Format ImGui renders with into the output image. ImGui colors are sRGB-encoded: to
    /// store them as they are, render to an `_SRGB` image through an `_UNORM` view.
    /// @pre The output image is created with `VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT` when `vkOutputViewFormat` differs
    /// from its format.
    ImguiVulkanBackend(std::shared_ptr<const IDevice> pDevice, std::shared_ptr<IImage> pOutputImage,
                       VkFormat vkOutputViewFormat, uint32_t frameInFlightCount, GLFWwindow* pGlfwWindow);
    ~ImguiVulkanBackend();

    void prepareExecution(const ICommandBuffer& rCommandBuffer);

private:
    std::shared_ptr<const IDevice> m_pDevice;
    std::shared_ptr<IImage> m_pOutputImage;
    std::unique_ptr<IImageView> m_pOutputImageView;
    GLFWwindow* m_pGlfwWindow{};

    std::unique_ptr<ILogger> m_pLogger;
    VkUniquePtr<VkRenderPass> m_pVkRenderPass;
    VkUniquePtr<VkDescriptorPool> m_pVkDescriptorPool;
    VkUniquePtr<VkFramebuffer> m_pVkFramebuffer;
};

}  // namespace im3e
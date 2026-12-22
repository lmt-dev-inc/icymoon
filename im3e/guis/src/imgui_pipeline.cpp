#include "imgui_pipeline.h"

#include "imgui_theme.h"

#include <im3e/resources/resources.h>
#include <im3e/utils/core/path_utils.h>
#include <im3e/utils/core/throw_utils.h>
#include <im3e/vulkan/utils.h>

#include <fmt/format.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_vulkan.h>

#include <algorithm>
#include <iterator>

using namespace im3e;

namespace {

// ImGui colors and blending are designed for sRGB-encoded values. ImGui renders to an sRGB image through a UNORM view
// (see getUnormFormat), which stores its colors as they are and blends them in sRGB space. Blitting the image to the
// output decodes it to linear, as the output of any frame pipeline, and the output image encodes it again if its
// format is sRGB. Panels receive this format, to display their images in the same encoding.
constexpr VkFormat FrameFormat = VK_FORMAT_R8G8B8A8_SRGB;

auto getUiScale(const ILogger& rLogger, GLFWwindow* pGlfwWindow)
{
    float xScale{1.0F}, yScale{1.0F};
    if (pGlfwWindow)
    {
        glfwGetWindowContentScale(pGlfwWindow, &xScale, &yScale);
    }
    rLogger.info(fmt::format("UI scaling detected to be {}", yScale));
    return yScale;
}

void loadFont(ImGuiIO& rIo, float uiScale)
{
    const auto FontSize = 14.0F;

    const auto fontPathStr = path::toUtf8(getGuiFontPath());
    auto pFont = rIo.Fonts->AddFontFromFileTTF(fontPathStr.c_str(), uiScale * FontSize);
    pFont->Scale = 1.0F / uiScale;

    rIo.FontGlobalScale = uiScale;
}

void initializeImguiStyle(float uiScale)
{
    auto& rStyle = ImGui::GetStyle();
    rStyle.IndentSpacing = 10.0F;
    rStyle.FramePadding.x = 8.0F;
    rStyle.FramePadding.y = 6.0F;
    rStyle.ItemSpacing.y = 3.0F;
    rStyle.CellPadding.x = 6.0F;
    rStyle.CellPadding.y = 3.0F;
    rStyle.FrameBorderSize = 1.0F;
    rStyle.WindowBorderSize = 1.0F;
    rStyle.ChildBorderSize = 1.0F;
    rStyle.PopupBorderSize = 1.0F;
    rStyle.DockingSeparatorSize = 1.0F;
    rStyle.FrameRounding = 4.0F;
    rStyle.GrabRounding = 4.0F;
    rStyle.ScaleAllSizes(uiScale);

    std::ranges::copy(createImguiColors(createDefaultImguiThemeConfig()), std::begin(rStyle.Colors));
}

inline void blitToOutputImage(const VulkanDeviceFcts& rFcts, VkCommandBuffer vkCommandBuffer, const IImage& rSrcImage,
                              IImage& rDstImage)
{
    const auto vkExtent = rDstImage.getVkExtent();

    const VkImageSubresourceLayers vkSubresourceLayers{.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .layerCount = 1U};
    const VkOffset3D vkStartOffset{};
    const VkOffset3D vkEndOffset{
        .x = vkStartOffset.x + static_cast<int32_t>(vkExtent.width),
        .y = vkStartOffset.y + static_cast<int32_t>(vkExtent.height),
        .z = 1,
    };

    VkImageBlit vkImageBlit{
        .srcSubresource = vkSubresourceLayers,
        .srcOffsets{vkStartOffset, vkEndOffset},
        .dstSubresource = vkSubresourceLayers,
        .dstOffsets{vkStartOffset, vkEndOffset},
    };

    rFcts.vkCmdBlitImage(vkCommandBuffer, rSrcImage.getVkImage(), VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                         rDstImage.getVkImage(), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1U, &vkImageBlit,
                         VK_FILTER_NEAREST);
}

}  // namespace

ImguiPipeline::ImguiPipeline(std::shared_ptr<const IDevice> pDevice, GLFWwindow* pGlfwWindow,
                             std::shared_ptr<ImguiWorkspace> pWorkspace, std::optional<std::string> iniFilename)
  : m_pDevice(throwIfArgNull(std::move(pDevice), "ImGui Pipeline requires a device"))
  , m_pLogger(m_pDevice->createLogger("ImGui Pipeline"))
  , m_pGlfwWindow(pGlfwWindow)
  , m_iniFilename(iniFilename)
  , m_pContext(std::make_unique<ImguiContext>())
  , m_pWorkspace(throwIfArgNull(std::move(pWorkspace), "ImGui Pipeline requires a workspace"))
{
    auto pContextGuard = m_pContext->makeCurrent();

    auto& rIo = ImGui::GetIO();
    rIo.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
    rIo.ConfigFlags |= ImGuiConfigFlags_DockingEnable;

    rIo.IniFilename = iniFilename.has_value() ? m_iniFilename.value().c_str() : nullptr;

    const auto uiScale = getUiScale(*m_pLogger, m_pGlfwWindow);
    loadFont(rIo, uiScale);
    initializeImguiStyle(uiScale);

    m_pLogger->debug("Successfully initialized");
}

ImguiPipeline::~ImguiPipeline()
{
    // The backend requires the context to be active while destroying it:
    auto pContextGuard = m_pContext->makeCurrent();
    // The workspace depends on the backend so it should be destroyed before the backend is destroyed:
    m_pWorkspace.reset();
    m_pBackend.reset();
}

void ImguiPipeline::prepareExecution(const ICommandBuffer& rCommandBuffer, const VkExtent2D& rVkViewportSize,
                                     std::shared_ptr<IImage> pOutputImage)
{
    auto pContextGuard = m_pContext->makeCurrent();

    ImGui_ImplVulkan_NewFrame();
    if (m_pGlfwWindow)
    {
        ImGui_ImplGlfw_NewFrame();
    }
    else
    {
        // When there is no Glfw window, we must initialize the display size ourselves
        auto& rIo = ImGui::GetIO();
        rIo.DisplaySize.x = rVkViewportSize.width;
        rIo.DisplaySize.y = rVkViewportSize.height;
    }
    ImGui::NewFrame();

    m_pWorkspace->draw(rCommandBuffer);

    ImGui::Render();
    m_pBackend->prepareExecution(rCommandBuffer);
    {
        auto pBarrier = rCommandBuffer.startScopedBarrier("finalizeImage");
        pBarrier->addImageBarrier(*m_pFrame, ImageBarrierConfig{
                                                 .vkDstStageMask = VK_PIPELINE_STAGE_2_BLIT_BIT,
                                                 .vkDstAccessMask = VK_ACCESS_2_TRANSFER_READ_BIT,
                                                 .vkLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                                             });
        pBarrier->addImageBarrier(*pOutputImage, ImageBarrierConfig{
                                                     .vkDstStageMask = VK_PIPELINE_STAGE_2_BLIT_BIT,
                                                     .vkDstAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT,
                                                     .vkLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                                                 });
    }
    blitToOutputImage(m_pDevice->getFcts(), rCommandBuffer.getVkCommandBuffer(), *m_pFrame, *pOutputImage);
}

void ImguiPipeline::resize(const VkExtent2D& rVkExtent, VkFormat, uint32_t frameInFlightCount)
{
    // ImGui renders in FrameFormat whatever the output format: the blit to the output image converts it.
    auto pContextGuard = m_pContext->makeCurrent();

    m_pFrame = m_pDevice->getImageFactory()->createImage(ImageConfig{
        .name = "ImguiPipelineImage",
        .vkExtent = rVkExtent,
        .vkFormat = FrameFormat,
        .vkUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
        .vkCreateFlags = VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT,
    });

    m_pBackend.reset();  // reset first, to avoid having more than one backend at a time
    m_pBackend = std::make_unique<ImguiVulkanBackend>(m_pDevice, m_pFrame, getUnormFormat(FrameFormat),
                                                      frameInFlightCount, m_pGlfwWindow);

    m_pWorkspace->onWindowResized(rVkExtent, FrameFormat, frameInFlightCount);
}

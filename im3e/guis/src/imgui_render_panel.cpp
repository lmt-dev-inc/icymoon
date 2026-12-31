#include "imgui_render_panel.h"

#include <im3e/utils/throw_utils.h>
#include <im3e/vulkan/utils.h>

#include <imgui.h>
#include <imgui_impl_vulkan.h>
#include <glm/glm.hpp>

#include <array>
#include <cstdint>

using namespace im3e;

namespace {

constexpr auto RenderOutputFinalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

auto getWindowContentRegionSize()
{
    const auto imguiContentRegionMin = ImGui::GetWindowContentRegionMin();
    const auto imguiContentRegionMax = ImGui::GetWindowContentRegionMax();
    return ImVec2{
        ceilf(imguiContentRegionMax.x - imguiContentRegionMin.x),
        ceilf(imguiContentRegionMax.y - imguiContentRegionMin.y),
    };
}

auto toVkExtent2D(const ImVec2& rImVec2)
{
    return VkExtent2D{
        .width = static_cast<uint32_t>(rImVec2.x),
        .height = static_cast<uint32_t>(rImVec2.y),
    };
}

auto createRenderOutputSampler(const IDevice& rDevice)
{
    const auto vkDevice = rDevice.getVkDevice();
    const auto& rVkFcts = rDevice.getFcts();

    VkSamplerCreateInfo vkSamplerInfo{
        .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
        .magFilter = VK_FILTER_LINEAR,
        .minFilter = VK_FILTER_LINEAR,
    };

    VkSampler vkSampler{};
    throwIfVkFailed(rVkFcts.vkCreateSampler(vkDevice, &vkSamplerInfo, nullptr, &vkSampler),
                    "Failed to create sampler for render panel output");

    return makeVkUniquePtr<VkSampler>(vkDevice, vkSampler, rVkFcts.vkDestroySampler);
}

auto convertPosFromPixelsToNdc(const ImVec2& rPixels, const ImVec2& rViewportPos, const ImVec2& rViewportSize)
{
    // ImGui pixels and NDC both have y pointing down: the conversion is a scale and an offset.
    return glm::vec2{
        -1.0f + (rPixels.x - rViewportPos.x) * 2.0F / static_cast<float>(rViewportSize.x),
        -1.0f + (rPixels.y - rViewportPos.y) * 2.0F / static_cast<float>(rViewportSize.y),
    };
}

auto convertVecFromPixelsToNdc(const ImVec2& rPixels, const ImVec2& rViewportSize)
{
    // ImGui pixels and NDC both have y pointing down: the conversion is a scale.
    return glm::vec2{
        rPixels.x * 2.0F / static_cast<float>(rViewportSize.x),
        rPixels.y * 2.0F / static_cast<float>(rViewportSize.y),
    };
}

auto createMouseButtonsFromIo(const ImGuiIO& rIo)
{
    MouseButtons mouseButtons{};
    if (rIo.MouseDown[0])
    {
        mouseButtons |= MouseButton::Left;
    }
    if (rIo.MouseDown[1])
    {
        mouseButtons |= MouseButton::Right;
    }
    if (rIo.MouseDown[2])
    {
        mouseButtons |= MouseButton::Middle;
    }
    return mouseButtons;
}

auto createKeyModifiersFromIo(const ImGuiIO& rIo)
{
    KeyModifiers keyModifiers;
    if (rIo.KeyShift)
    {
        keyModifiers |= KeyModifier::Shift;
    }
    if (rIo.KeyCtrl)
    {
        keyModifiers |= KeyModifier::Ctrl;
    }
    if (rIo.KeyAlt)
    {
        keyModifiers |= KeyModifier::Alt;
    }
    if (rIo.KeySuper)
    {
        keyModifiers |= KeyModifier::Super;
    }
    return keyModifiers;
}

void dispatchEvents(ImGuiIO& rIo, const ImVec2& imViewportSize, IGuiEventListener& rEventListener)
{
    if (ImGui::IsItemHovered() && rIo.MouseWheel)
    {
        rEventListener.onMouseWheel(rIo.MouseWheel);
    }

    if (ImGui::IsItemActive() && (rIo.MouseDelta.x || rIo.MouseDelta.y))
    {
        const auto imViewportPos = ImGui::GetItemRectMin();
        rEventListener.onMouseMove(IGuiEventListener::MouseMoveEvent{
            .ndcPrevPosition = convertPosFromPixelsToNdc(rIo.MousePosPrev, imViewportPos, imViewportSize),
            .ndcCurrPosition = convertPosFromPixelsToNdc(rIo.MousePos, imViewportPos, imViewportSize),
            .ndcOffset = convertVecFromPixelsToNdc(rIo.MouseDelta, imViewportSize),
            .viewportSize = glm::uvec2{static_cast<uint32_t>(imViewportSize.x),
                                       static_cast<uint32_t>(imViewportSize.y)},
            .mouseButtons = createMouseButtonsFromIo(rIo),
            .keyModifiers = createKeyModifiersFromIo(rIo),
        });
    }
}

}  // namespace

ImguiRenderPanel::ImguiRenderPanel(std::string_view name, std::unique_ptr<IFramePipeline> pFramePipeline,
                                   std::shared_ptr<IGuiEventListener> pEventListener)
  : m_name(name)
  , m_pFramePipeline(throwIfArgNull(std::move(pFramePipeline), "ImGui render panel requires a frame pipeline"))
  , m_pDevice(m_pFramePipeline->getDevice())
  , m_pRenderOutputSampler(createRenderOutputSampler(*m_pDevice))
  , m_pEventListener(std::move(pEventListener))
{
}

void ImguiRenderPanel::draw(const ICommandBuffer& rCommandBuffer)
{
    if (!m_pRenderOutput)
    {
        return;
    }

    const auto imViewportSize = getWindowContentRegionSize();
    if (imViewportSize.x == 0 || imViewportSize.y == 0)
    {
        return;
    }

    m_pFramePipeline->prepareExecution(rCommandBuffer, toVkExtent2D(imViewportSize), m_pRenderOutput);
    {
        auto pBarrierRecorder = rCommandBuffer.startScopedBarrier(fmt::format("barrierToDrawIn{}", m_name));
        pBarrierRecorder->addImageBarrier(*m_pRenderOutput,
                                          ImageBarrierConfig{
                                              .vkDstStageMask = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
                                              .vkDstAccessMask = VK_ACCESS_2_SHADER_READ_BIT,
                                              .vkLayout = RenderOutputFinalLayout,
                                          });
    }

    const auto imagePos = ImGui::GetCursorScreenPos();
    const auto renderOutputSize = m_pRenderOutput->getVkExtent();
    const ImVec2 maxUV{
        imViewportSize.x / static_cast<float>(renderOutputSize.width),
        imViewportSize.y / static_cast<float>(renderOutputSize.height),
    };

    ImGui::SetNextItemAllowOverlap();
    ImGui::Image(reinterpret_cast<ImTextureID>(m_vkRenderOutputSet), imViewportSize, ImVec2{}, maxUV);
    ImGui::SetCursorScreenPos(imagePos);
    ImGui::InvisibleButton(fmt::format("{}_mouseArea", m_name).c_str(), imViewportSize,
                           ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonMiddle);
    ImGui::SetItemKeyOwner(ImGuiKey_MouseWheelY);

    if (m_pEventListener)
    {
        dispatchEvents(ImGui::GetIO(), imViewportSize, *m_pEventListener);
    }
}

void ImguiRenderPanel::onWindowResized(const VkExtent2D& rVkWindowSize, VkFormat vkFormat, uint32_t frameInFlightCount)
{
    m_pFramePipeline->resize(rVkWindowSize, vkFormat, frameInFlightCount);

    // The render output has the format ImGui composes in. The frame pipeline blits its linear output to it, which
    // encodes it if the format is sRGB, and ImGui samples it through a UNORM view, which reads the encoded values as
    // they are, in the same encoding as the image ImGui renders to.
    const auto vkViewFormat = getUnormFormat(vkFormat);
    m_pRenderOutput = m_pDevice->getImageFactory()->createImage(ImageConfig{
        .name = fmt::format("{}.RenderOutput", m_name),
        .vkExtent = rVkWindowSize,
        .vkFormat = vkFormat,
        .vkUsage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
        .vkCreateFlags = (vkViewFormat != vkFormat) ? VkImageCreateFlags{VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT}
                                                    : VkImageCreateFlags{},
    });
    m_pRenderOutputView = m_pRenderOutput->createView(vkViewFormat);

    // The descriptor set is allocated from the descriptor pool of the ImGui Vulkan backend, and is never released here:
    // ImguiPipeline recreates the backend, and its pool, before every resize, and destroying the previous pool frees
    // all the sets allocated from it.
    m_vkRenderOutputSet = ImGui_ImplVulkan_AddTexture(m_pRenderOutputSampler.get(),
                                                      m_pRenderOutputView->getVkImageView(), RenderOutputFinalLayout);
}

auto im3e::createImguiRenderPanel(std::string_view name, std::unique_ptr<IFramePipeline> pFramePipeline,
                                  std::shared_ptr<IGuiEventListener> pEventListener) -> std::shared_ptr<IGuiPanel>
{
    return std::make_shared<ImguiRenderPanel>(name, std::move(pFramePipeline), std::move(pEventListener));
}

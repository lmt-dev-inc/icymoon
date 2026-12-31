#pragma once

#include <im3e/utils/flags.h>
#include <im3e/vulkan/command_buffer.h>

#include <glm/glm.hpp>

#include <memory>
#include <string>

namespace im3e {

class IGuiPanel
{
public:
    virtual ~IGuiPanel() = default;

    virtual void draw(const ICommandBuffer& rCommandBuffer) = 0;

    /// @brief Called whenever the window this panel belongs to is resized.
    /// @param[in] rWindowSize New window size
    /// @param[in] vkFormat Format of the image the workspace composes its panels in. Panels create the images they
    /// display with this format, so that they are sampled in the same encoding: for an `_SRGB` format, through a view
    /// with the matching `_UNORM` format (see getUnormFormat).
    /// @param[in] frameInFlightCount Number of frames that can be in flight for rendering at a time.
    virtual void onWindowResized([[maybe_unused]] const VkExtent2D& rWindowSize, [[maybe_unused]] VkFormat vkFormat,
                                 [[maybe_unused]] uint32_t frameInFlightCount)
    {
    }

    virtual auto getName() const -> std::string = 0;

    /// @brief Determine whether the panel should be rendered with padding inside.
    /// @details The GUI system creates panels with padding inside by default. However, some panels may want to render
    /// inside the entire usable area without padding (e.g. render panel). The function allows the panel to request no
    /// padding to the GUI system.
    /// @return True if the panel wants padding, false otherwise.
    virtual auto hasPadding() const -> bool { return true; }
};

class IGuiWorkspace : public IGuiPanel
{
public:
    virtual ~IGuiWorkspace() = default;

    enum class Location
    {
        Top,
        Bottom,
        Center,
        Left,
        Right
    };
    virtual void addPanel(Location location, std::shared_ptr<IGuiPanel> pPanel, float fraction = 0.25F) = 0;
};

enum class MouseButton : uint32_t
{
    Left = 1 << 0U,
    Right = 1U << 1U,
    Middle = 1U << 2U,
};
template <>
inline constexpr bool IsFlagEnum<MouseButton> = true;
using MouseButtons = Flags<MouseButton>;

enum class KeyModifier : uint32_t
{
    Shift = 1U << 0U,
    Ctrl = 1U << 1U,
    Alt = 1U << 2U,
    Super = 1U << 3U,
};
template <>
inline constexpr bool IsFlagEnum<KeyModifier> = true;
using KeyModifiers = Flags<KeyModifier>;

class IGuiEventListener
{
public:
    virtual ~IGuiEventListener() = default;

    /// @brief Mouse movement over a render panel. Positions and offset are in the NDC of the panel, with y pointing
    /// down (see docs/standards/math_conventions.md).
    struct MouseMoveEvent
    {
        glm::vec2 ndcPrevPosition;
        glm::vec2 ndcCurrPosition;
        glm::vec2 ndcOffset;

        glm::uvec2 viewportSize;

        MouseButtons mouseButtons;
        KeyModifiers keyModifiers;
    };
    virtual void onMouseMove(const MouseMoveEvent& rEvent) = 0;
    virtual void onMouseWheel(float scrollSteps) = 0;
};

}  // namespace im3e

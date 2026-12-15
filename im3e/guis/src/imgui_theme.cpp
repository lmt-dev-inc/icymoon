#include "imgui_theme.h"

#include <im3e/utils/core/color_utils.h>

#include <glm/vec4.hpp>

#include <algorithm>
#include <limits>

using namespace im3e;

namespace {

// Chroma of the neutral palettes, in OKLCH: low enough to look gray, high enough to take the primary hue.
constexpr float NeutralChroma = 0.01F;
constexpr float NeutralVariantChroma = 0.02F;

// State layers: hovered and pressed elements are mixed with the color of their content.
constexpr float HoveredMix = 0.08F;
constexpr float PressedMix = 0.12F;

// Iterations of the binary search on OKLCH lightness: each one halves the interval, so 20 iterations are precise to
// about 1e-6, well below what 8-bit colors can show.
constexpr int ToneSearchIterations = 20;

/// Convert a tone (CIELAB lightness L*, from 0 to 100) to a relative luminance (CIE Y, from 0 to 1).
auto convertToneToLuminance(float tone) -> float
{
    // Inverse of the CIELAB lightness function (CIE 1976):
    constexpr float Kappa = 24389.0F / 27.0F;
    constexpr float KappaEpsilon = 8.0F;

    if (tone <= KappaEpsilon)
    {
        return tone / Kappa;
    }
    const auto fy = (tone + 16.0F) / 116.0F;
    return fy * fy * fy;
}

/// Colors of the same hue and chroma, at any tone.
class TonalPalette
{
public:
    TonalPalette(float hue, float chroma)
      : m_hue(hue)
      , m_chroma(chroma)
    {
    }

    /// Get the color with the palette's hue and chroma whose luminance matches a tone. When the chroma doesn't fit in
    /// the sRGB gamut at that tone, the color takes the highest chroma that does.
    auto getColor(float tone, float alpha = 1.0F) const -> Color
    {
        const auto targetLuminance = convertToneToLuminance(tone);

        // Luminance grows with OKLCH lightness for a given hue and chroma: search the lightness that reaches it.
        float minLightness = 0.0F;
        float maxLightness = 1.0F;
        for (int i = 0; i < ToneSearchIterations; i++)
        {
            const auto lightness = (minLightness + maxLightness) / 2.0F;
            if (color::computeLuminance(_getColorInGamut(lightness)) < targetLuminance)
            {
                minLightness = lightness;
            }
            else
            {
                maxLightness = lightness;
            }
        }

        auto color = _getColorInGamut((minLightness + maxLightness) / 2.0F);
        color.a = alpha;
        return color;
    }

private:
    auto _getColorInGamut(float lightness) const -> Color
    {
        const auto oklch = color::clampToSrgbGamut(color::OklchColor{.l = lightness, .c = m_chroma, .h = m_hue});
        const auto linear = color::convertOklchToLinear(oklch);

        // Remove the rounding errors of the conversions, which can leave components slightly outside [0, 1]:
        return Color{
            .r = std::clamp(linear.r, 0.0F, 1.0F),
            .g = std::clamp(linear.g, 0.0F, 1.0F),
            .b = std::clamp(linear.b, 0.0F, 1.0F),
        };
    }

    float m_hue{};
    float m_chroma{};
};

/// Roles of a Material 3 color scheme, as used by the ImGui theme. Colors are linear.
struct ColorScheme
{
    Color surface;
    Color surfaceContainerLowest;
    Color surfaceContainerLow;
    Color surfaceContainer;
    Color surfaceContainerHigh;
    Color surfaceContainerHighest;
    Color onSurface;
    Color onSurfaceVariant;
    Color outline;
    Color outlineVariant;
    Color primary;
    Color primaryHighlight;
    Color primaryContainer;
    Color secondary;
    Color secondaryHighlight;
    Color secondaryContainer;
    Color scrim;
};

/// Create a dark scheme, with the tones of Material 3.
auto createDarkScheme(const ImguiThemeConfig& config) -> ColorScheme
{
    const auto primarySeed = color::convertLinearToOklch(config.primary);
    const auto secondarySeed = color::convertLinearToOklch(config.secondary);

    // Neutral palettes take the primary hue, without being more colorful than the primary itself (gray seeds give
    // gray neutrals):
    const TonalPalette primary(primarySeed.h, primarySeed.c);
    const TonalPalette secondary(secondarySeed.h, secondarySeed.c);
    const TonalPalette neutral(primarySeed.h, std::min(NeutralChroma, primarySeed.c));
    const TonalPalette neutralVariant(primarySeed.h, std::min(NeutralVariantChroma, primarySeed.c));

    return ColorScheme{
        .surface = neutral.getColor(6.0F),
        .surfaceContainerLowest = neutral.getColor(4.0F),
        .surfaceContainerLow = neutral.getColor(10.0F),
        .surfaceContainer = neutral.getColor(12.0F),
        .surfaceContainerHigh = neutral.getColor(17.0F),
        .surfaceContainerHighest = neutral.getColor(22.0F),
        .onSurface = neutral.getColor(90.0F),
        .onSurfaceVariant = neutralVariant.getColor(80.0F),
        .outline = neutralVariant.getColor(60.0F),
        .outlineVariant = neutralVariant.getColor(30.0F),
        .primary = primary.getColor(80.0F),
        .primaryHighlight = primary.getColor(90.0F),
        .primaryContainer = primary.getColor(30.0F),
        .secondary = secondary.getColor(80.0F),
        .secondaryHighlight = secondary.getColor(90.0F),
        .secondaryContainer = secondary.getColor(30.0F),
        .scrim = Color::Black,
    };
}

auto createColorWithAlpha(Color color, float alpha) -> Color
{
    color.a = alpha;
    return color;
}

auto toImVec4(const Color& linear) -> ImVec4
{
    const auto srgb = color::convertLinearToSrgb(linear);
    return ImVec4{srgb.x, srgb.y, srgb.z, srgb.w};
}

}  // namespace

auto im3e::createDefaultImguiThemeConfig() -> ImguiThemeConfig
{
    return ImguiThemeConfig{
        .primary = color::convertSrgbToLinear(glm::vec4{0.21F, 0.49F, 0.86F, 1.0F}),
        .secondary = color::convertSrgbToLinear(glm::vec4{0.23F, 0.37F, 0.59F, 1.0F}),
    };
}

auto im3e::createImguiColors(const ImguiThemeConfig& config) -> std::array<ImVec4, ImGuiCol_COUNT>
{
    const auto scheme = createDarkScheme(config);
    const Color transparent{.a = 0.0F};

    auto hovered = [&](const Color& base) { return color::mixInOklab(base, scheme.onSurface, HoveredMix); };
    auto pressed = [&](const Color& base) { return color::mixInOklab(base, scheme.onSurface, PressedMix); };

    // Colors start as NaN, so that a color this function forgets to set is detectable, rather than silently black:
    constexpr auto NaN = std::numeric_limits<float>::quiet_NaN();
    std::array<ImVec4, ImGuiCol_COUNT> colors{};
    colors.fill(ImVec4{NaN, NaN, NaN, NaN});

    auto set = [&colors](ImGuiCol index, const Color& linear) {
        colors[static_cast<size_t>(index)] = toImVec4(linear);
    };

    set(ImGuiCol_Text, scheme.onSurface);
    set(ImGuiCol_TextDisabled, createColorWithAlpha(scheme.onSurfaceVariant, 0.6F));

    set(ImGuiCol_WindowBg, scheme.surface);
    set(ImGuiCol_ChildBg, transparent);
    set(ImGuiCol_PopupBg, scheme.surfaceContainerHigh);
    set(ImGuiCol_MenuBarBg, scheme.surfaceContainer);

    set(ImGuiCol_Border, scheme.outlineVariant);
    set(ImGuiCol_BorderShadow, transparent);

    set(ImGuiCol_FrameBg, scheme.surfaceContainerHighest);
    set(ImGuiCol_FrameBgHovered, hovered(scheme.surfaceContainerHighest));
    set(ImGuiCol_FrameBgActive, pressed(scheme.surfaceContainerHighest));

    // The title bar of the focused window takes the primary color, to stand out from other windows and the menu bar:
    set(ImGuiCol_TitleBg, scheme.surfaceContainerLow);
    set(ImGuiCol_TitleBgActive, scheme.primaryContainer);
    set(ImGuiCol_TitleBgCollapsed, createColorWithAlpha(scheme.surface, 0.5F));

    set(ImGuiCol_ScrollbarBg, transparent);
    set(ImGuiCol_ScrollbarGrab, scheme.outlineVariant);
    set(ImGuiCol_ScrollbarGrabHovered, scheme.outline);
    set(ImGuiCol_ScrollbarGrabActive, scheme.primary);

    set(ImGuiCol_CheckMark, scheme.primary);
    set(ImGuiCol_SliderGrab, scheme.primary);
    set(ImGuiCol_SliderGrabActive, scheme.primaryHighlight);

    set(ImGuiCol_Button, scheme.secondaryContainer);
    set(ImGuiCol_ButtonHovered, hovered(scheme.secondaryContainer));
    set(ImGuiCol_ButtonActive, pressed(scheme.secondaryContainer));

    set(ImGuiCol_Header, scheme.secondaryContainer);
    set(ImGuiCol_HeaderHovered, hovered(scheme.secondaryContainer));
    set(ImGuiCol_HeaderActive, pressed(scheme.secondaryContainer));

    set(ImGuiCol_Separator, scheme.outlineVariant);
    set(ImGuiCol_SeparatorHovered, scheme.primary);
    set(ImGuiCol_SeparatorActive, scheme.primaryHighlight);

    set(ImGuiCol_ResizeGrip, createColorWithAlpha(scheme.outlineVariant, 0.5F));
    set(ImGuiCol_ResizeGripHovered, scheme.primary);
    set(ImGuiCol_ResizeGripActive, scheme.primaryHighlight);

    // The selected tab has the color of the window below it, so that they look joined:
    set(ImGuiCol_TabHovered, hovered(scheme.surfaceContainer));
    set(ImGuiCol_Tab, scheme.surfaceContainer);
    set(ImGuiCol_TabSelected, scheme.surface);
    set(ImGuiCol_TabSelectedOverline, scheme.primary);
    set(ImGuiCol_TabDimmed, scheme.surfaceContainerLow);
    set(ImGuiCol_TabDimmedSelected, scheme.surface);
    set(ImGuiCol_TabDimmedSelectedOverline, scheme.outline);

    set(ImGuiCol_DockingPreview, createColorWithAlpha(scheme.primary, 0.7F));
    set(ImGuiCol_DockingEmptyBg, scheme.surfaceContainerLowest);

    set(ImGuiCol_PlotLines, scheme.primary);
    set(ImGuiCol_PlotLinesHovered, scheme.primaryHighlight);
    set(ImGuiCol_PlotHistogram, scheme.secondary);
    set(ImGuiCol_PlotHistogramHovered, scheme.secondaryHighlight);

    set(ImGuiCol_TableHeaderBg, scheme.surfaceContainerHigh);
    set(ImGuiCol_TableBorderStrong, scheme.outlineVariant);
    set(ImGuiCol_TableBorderLight, scheme.surfaceContainerHighest);
    set(ImGuiCol_TableRowBg, transparent);
    set(ImGuiCol_TableRowBgAlt, createColorWithAlpha(scheme.onSurface, 0.03F));

    set(ImGuiCol_TextLink, scheme.primary);
    set(ImGuiCol_TextSelectedBg, createColorWithAlpha(scheme.primary, 0.35F));
    set(ImGuiCol_DragDropTarget, scheme.secondary);
    set(ImGuiCol_NavCursor, scheme.primary);
    set(ImGuiCol_NavWindowingHighlight, createColorWithAlpha(scheme.onSurface, 0.7F));
    set(ImGuiCol_NavWindowingDimBg, createColorWithAlpha(scheme.scrim, 0.2F));
    set(ImGuiCol_ModalWindowDimBg, createColorWithAlpha(scheme.scrim, 0.35F));

    return colors;
}

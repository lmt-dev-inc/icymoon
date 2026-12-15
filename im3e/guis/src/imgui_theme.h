#pragma once

#include <im3e/utils/core/color.h>

#include <imgui.h>

#include <array>

namespace im3e {

/// @brief Seed colors of an ImGui theme. Only their hue and chroma (colorfulness) are used: the theme chooses the
/// lightness of each color, so that text and controls keep enough contrast with any seeds.
struct ImguiThemeConfig
{
    /// Accent of interactive elements: check marks, slider grabs, focus, links, selected tab overline. It also tints
    /// the grays of backgrounds, text and borders.
    Color primary;

    /// Containers of buttons and selections: headers, selected items.
    Color secondary;
};

/// @brief Create the default theme: blue accent, blue-gray containers.
auto createDefaultImguiThemeConfig() -> ImguiThemeConfig;

/// @brief Compute all ImGui style colors from seed colors, as Material 3 derives a dark color scheme
/// (https://m3.material.io/styles/color/system/how-the-system-works).
/// @details Each seed gives a tonal palette: colors with its hue and chroma, at tones from 0 (black) to 100 (white).
/// A tone is a perceived lightness (CIELAB L*) and sets the luminance of the color, so the contrast between two
/// tones doesn't depend on the seeds. Roles (background, text, border, accent...) take fixed tones from these
/// palettes, and ImGui colors take the color of a role.
/// @return Colors indexed by ImGuiCol_, sRGB-encoded as ImGui expects, ready to copy to ImGuiStyle::Colors.
auto createImguiColors(const ImguiThemeConfig& config) -> std::array<ImVec4, ImGuiCol_COUNT>;

}  // namespace im3e

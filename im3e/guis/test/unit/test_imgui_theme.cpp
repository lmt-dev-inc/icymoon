#include "imgui_theme.h"

#include <im3e/test_utils/test_utils.h>
#include <im3e/utils/core/color_utils.h>

#include <fmt/format.h>
#include <imgui.h>
#include <glm/vec4.hpp>

#include <array>
#include <string>
#include <vector>

using namespace im3e;
using ::testing::FloatNear;

namespace {

auto createSeed(float r, float g, float b) -> Color
{
    return color::convertSrgbToLinear(glm::vec4{r, g, b, 1.0F});
}

struct NamedConfig
{
    std::string name;
    ImguiThemeConfig config;
};

// Seeds of every kind: grays, saturated, light, dark, and the default theme.
auto createTestConfigs() -> std::array<NamedConfig, 5U>
{
    return {
        NamedConfig{"default", createDefaultImguiThemeConfig()},
        NamedConfig{"gray", {.primary = createSeed(0.5F, 0.5F, 0.5F), .secondary = createSeed(0.3F, 0.3F, 0.3F)}},
        NamedConfig{"saturated", {.primary = createSeed(0.0F, 1.0F, 0.0F), .secondary = createSeed(1.0F, 0.0F, 1.0F)}},
        NamedConfig{"light", {.primary = createSeed(1.0F, 0.95F, 0.6F), .secondary = createSeed(0.9F, 1.0F, 1.0F)}},
        NamedConfig{"dark", {.primary = createSeed(0.4F, 0.05F, 0.05F), .secondary = createSeed(0.05F, 0.1F, 0.2F)}},
    };
}

/// Get a theme color as a linear color, to measure it.
auto getLinearColor(const std::array<ImVec4, ImGuiCol_COUNT>& colors, ImGuiCol index) -> Color
{
    const auto& srgb = colors[static_cast<size_t>(index)];
    return color::convertSrgbToLinear(glm::vec4{srgb.x, srgb.y, srgb.z, srgb.w});
}

void expectContrast(const std::array<ImVec4, ImGuiCol_COUNT>& colors, ImGuiCol foreground,
                    const std::vector<ImGuiCol>& backgrounds, float minRatio, const std::string& configName)
{
    const auto foregroundColor = getLinearColor(colors, foreground);
    for (const auto background : backgrounds)
    {
        const auto backgroundColor = getLinearColor(colors, background);
        ASSERT_THAT(backgroundColor.a, FloatEq(1.0F)) << "Contrast is only measured on opaque backgrounds";
        EXPECT_THAT(color::computeContrastRatio(foregroundColor, backgroundColor), Ge(minRatio))
            << fmt::format("{} on {}, with the {} theme", ImGui::GetStyleColorName(foreground),
                           ImGui::GetStyleColorName(background), configName);
    }
}

}  // namespace

TEST(ImguiThemeTest, createImguiColors)
{
    for (const auto& [name, config] : createTestConfigs())
    {
        const auto colors = createImguiColors(config);
        for (size_t i = 0U; i < colors.size(); i++)
        {
            const auto& c = colors[i];
            const auto message = fmt::format("{} with the {} theme", ImGui::GetStyleColorName(static_cast<ImGuiCol>(i)),
                                             name);

            // Every color is set (none is left as NaN), and in [0, 1]:
            for (const auto component : {c.x, c.y, c.z, c.w})
            {
                EXPECT_THAT(component, AllOf(Ge(0.0F), Le(1.0F))) << message;
            }
        }
    }
}

TEST(ImguiThemeTest, createImguiColors_textContrast)
{
    // WCAG 2 requires 4.5 for text:
    constexpr float TextContrast = 4.5F;
    const std::vector<ImGuiCol> textBackgrounds{
        ImGuiCol_WindowBg,          ImGuiCol_PopupBg,       ImGuiCol_MenuBarBg,
        ImGuiCol_TitleBg,           ImGuiCol_TitleBgActive, ImGuiCol_FrameBg,
        ImGuiCol_FrameBgHovered,    ImGuiCol_FrameBgActive, ImGuiCol_Button,
        ImGuiCol_ButtonHovered,     ImGuiCol_ButtonActive,  ImGuiCol_Header,
        ImGuiCol_HeaderHovered,     ImGuiCol_HeaderActive,  ImGuiCol_Tab,
        ImGuiCol_TabHovered,        ImGuiCol_TabSelected,   ImGuiCol_TabDimmed,
        ImGuiCol_TabDimmedSelected, ImGuiCol_TableHeaderBg, ImGuiCol_DockingEmptyBg,
    };

    for (const auto& [name, config] : createTestConfigs())
    {
        const auto colors = createImguiColors(config);
        expectContrast(colors, ImGuiCol_Text, textBackgrounds, TextContrast, name);
        expectContrast(colors, ImGuiCol_TextLink, {ImGuiCol_WindowBg, ImGuiCol_PopupBg}, TextContrast, name);
    }
}

TEST(ImguiThemeTest, createImguiColors_controlContrast)
{
    // WCAG 2 requires 3 for graphical objects that users need to see to operate a control:
    constexpr float ControlContrast = 3.0F;
    const std::vector<ImGuiCol> frames{ImGuiCol_FrameBg, ImGuiCol_FrameBgHovered, ImGuiCol_FrameBgActive};

    for (const auto& [name, config] : createTestConfigs())
    {
        const auto colors = createImguiColors(config);
        expectContrast(colors, ImGuiCol_CheckMark, frames, ControlContrast, name);
        expectContrast(colors, ImGuiCol_SliderGrab, frames, ControlContrast, name);
        expectContrast(colors, ImGuiCol_SliderGrabActive, frames, ControlContrast, name);
    }
}

TEST(ImguiThemeTest, createImguiColors_accentTakesPrimaryHue)
{
    const auto primary = createSeed(0.9F, 0.4F, 0.1F);
    const auto colors = createImguiColors({.primary = primary, .secondary = createSeed(0.3F, 0.3F, 0.5F)});

    const auto primaryHue = color::convertLinearToOklch(primary).h;
    for (const auto index : {ImGuiCol_CheckMark, ImGuiCol_SliderGrab, ImGuiCol_TabSelectedOverline})
    {
        const auto oklch = color::convertLinearToOklch(getLinearColor(colors, index));
        EXPECT_THAT(oklch.h, FloatNear(primaryHue, 1.0F)) << ImGui::GetStyleColorName(index);
        EXPECT_THAT(oklch.c, Gt(0.05F)) << ImGui::GetStyleColorName(index);
    }
}

TEST(ImguiThemeTest, createImguiColors_ignoresSeedLightness)
{
    // A dark and a light seed of the same hue and chroma give the same theme:
    const auto darkSeed = color::convertOklchToLinear({.l = 0.4F, .c = 0.08F, .h = 200.0F});
    const auto lightSeed = color::convertOklchToLinear({.l = 0.8F, .c = 0.08F, .h = 200.0F});

    const auto darkColors = createImguiColors({.primary = darkSeed, .secondary = darkSeed});
    const auto lightColors = createImguiColors({.primary = lightSeed, .secondary = lightSeed});
    for (size_t i = 0U; i < darkColors.size(); i++)
    {
        const auto message = ImGui::GetStyleColorName(static_cast<ImGuiCol>(i));
        EXPECT_THAT(darkColors[i].x, FloatNear(lightColors[i].x, 1e-3F)) << message;
        EXPECT_THAT(darkColors[i].y, FloatNear(lightColors[i].y, 1e-3F)) << message;
        EXPECT_THAT(darkColors[i].z, FloatNear(lightColors[i].z, 1e-3F)) << message;
        EXPECT_THAT(darkColors[i].w, FloatNear(lightColors[i].w, 1e-3F)) << message;
    }
}

TEST(ImguiThemeTest, createImguiColors_graySeedsGiveGrays)
{
    const auto gray = createSeed(0.5F, 0.5F, 0.5F);
    const auto colors = createImguiColors({.primary = gray, .secondary = gray});

    for (size_t i = 0U; i < colors.size(); i++)
    {
        const auto& c = colors[i];
        const auto message = ImGui::GetStyleColorName(static_cast<ImGuiCol>(i));
        EXPECT_THAT(c.y, FloatNear(c.x, 1e-3F)) << message;
        EXPECT_THAT(c.z, FloatNear(c.x, 1e-3F)) << message;
    }
}

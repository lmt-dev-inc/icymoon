#pragma once

#include <im3e/utils/core/color.h>

#include <glm/ext/vector_uint4_sized.hpp>
#include <glm/vec4.hpp>

#include <algorithm>
#include <cstdint>

// Color conversions and measures, for colors with linear sRGB components (Color).
namespace im3e::color {

/// @brief Color in the Oklab perceptual color space (https://bottosson.github.io/posts/oklab/), where distances match
/// perceived differences, so that mixing colors in it gives perceptually even steps.
struct OklabColor
{
    float l{};  ///< Perceived lightness: 0 for black, 1 for white.
    float a{};  ///< Green (negative) to red (positive) axis.
    float b{};  ///< Blue (negative) to yellow (positive) axis.
};

/// @brief Color in OKLCH, the polar form of Oklab: lightness, chroma and hue, like the CSS `oklch()` function.
/// Changing the lightness keeps the hue and the colorfulness as perceived, which makes it suitable to derive
/// lighter and darker tones of a color.
struct OklchColor
{
    float l{};  ///< Perceived lightness: 0 for black, 1 for white.
    float c{};  ///< Chroma (colorfulness): 0 for grays, up to about 0.37 for the most saturated sRGB colors.
    float h{};  ///< Hue angle in degrees, in [0, 360): about 29 for red, 142 for green and 264 for blue.
};

/// @brief Convert a linear color to Oklab. Alpha is ignored.
auto convertLinearToOklab(const Color& linear) -> OklabColor;

/// @brief Convert an Oklab color to a linear color, with an alpha of 1.
/// The result may be outside [0, 1] when the color is outside the sRGB gamut.
auto convertOklabToLinear(const OklabColor& oklab) -> Color;

/// @brief Convert a linear color to OKLCH. Alpha is ignored. Grays get a hue of 0.
auto convertLinearToOklch(const Color& linear) -> OklchColor;

/// @brief Convert an OKLCH color to a linear color, with an alpha of 1.
/// The result may be outside [0, 1] when the color is outside the sRGB gamut (see clampToSrgbGamut).
auto convertOklchToLinear(const OklchColor& oklch) -> Color;

/// @brief Mix two colors in Oklab, for perceptually even transitions.
/// @param from Color returned when `t` is 0.
/// @param to Color returned when `t` is 1.
/// @param t Proportion of `to`, in [0, 1].
/// @return The mixed color. Alpha is mixed linearly.
auto mixInOklab(const Color& from, const Color& to, float t) -> Color;

/// @brief Compute the relative luminance of a linear color, as defined by WCAG 2: 0 for black, 1 for white.
/// Alpha is ignored.
auto computeLuminance(const Color& linear) -> float;

/// @brief Compute the WCAG 2 contrast ratio between two linear colors, e.g. text and its background.
/// WCAG requires at least 4.5 for text and 3 for large text and graphical objects. Alpha is ignored.
/// @return The ratio, from 1 (same luminance) to 21 (black and white), whatever the order of the colors.
auto computeContrastRatio(const Color& linear1, const Color& linear2) -> float;

/// @brief Check whether a linear color can be displayed in sRGB: red, green and blue are in [0, 1], within a small
/// tolerance for rounding errors of conversions. Alpha is ignored.
auto isInSrgbGamut(const Color& linear) -> bool;

/// @brief Reduce the chroma of an OKLCH color until it is in the sRGB gamut, keeping its lightness and hue.
/// @pre `oklch.l` is in [0, 1].
/// @return The color with the highest chroma in the sRGB gamut, up to its own chroma.
auto clampToSrgbGamut(const OklchColor& oklch) -> OklchColor;

// Conversions between linear colors and the sRGB encoding, which UIs, image files and color pickers use.
// They apply the exact piecewise sRGB transfer function, not the gamma 2.2 approximation.
// Values outside [0, 1] are allowed, as in Color: values above 1 follow the same curve, and negative values are
// converted as their opposite, then negated back (extended sRGB).

/// @brief Decode one sRGB-encoded component to linear.
auto convertSrgbToLinear(float srgb) -> float;

/// @brief Encode one linear component to sRGB.
auto convertLinearToSrgb(float linear) -> float;

/// @brief Decode an sRGB-encoded color to a linear Color.
/// @param srgb Red, green, blue and alpha in x, y, z and w. Red, green and blue are sRGB-encoded, alpha is linear.
/// @return The linear color, with the same alpha.
auto convertSrgbToLinear(const glm::vec4& srgb) -> Color;

/// @brief Encode a linear Color to sRGB.
/// @param linear Linear color.
/// @return Red, green, blue and alpha in x, y, z and w. Red, green and blue are sRGB-encoded, alpha is unchanged.
auto convertLinearToSrgb(const Color& linear) -> glm::vec4;

constexpr auto quantizeToU8(const glm::vec4& input) -> glm::u8vec4
{
    auto toU8 = [](float value) { return static_cast<uint8_t>(std::clamp(value, 0.0F, 1.0F) * 255.0F + 0.5F); };
    return {toU8(input.x), toU8(input.y), toU8(input.z), toU8(input.w)};
}

}  // namespace im3e::color

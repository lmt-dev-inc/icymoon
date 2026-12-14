#pragma once

#include <im3e/utils/core/color.h>

#include <glm/vec4.hpp>

// Conversions between linear colors and the sRGB encoding, which UIs, image files and color pickers use.
// They apply the exact piecewise sRGB transfer function, not the gamma 2.2 approximation.
// Values outside [0, 1] are allowed, as in Color: values above 1 follow the same curve, and negative values are
// converted as their opposite, then negated back (extended sRGB).
namespace im3e::color {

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

}  // namespace im3e::color

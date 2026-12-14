#include <im3e/utils/core/color_utils.h>

#include <cmath>

using namespace im3e;

namespace {

// Constants of the sRGB transfer function (IEC 61966-2-1).
constexpr float SrgbLinearThreshold = 0.04045F;
constexpr float LinearLinearThreshold = 0.0031308F;
constexpr float LinearSlope = 12.92F;
constexpr float Offset = 0.055F;
constexpr float Gamma = 2.4F;

/// Apply a curve defined for non-negative values to any value, by mirroring it for negative values.
template <typename Fct>
auto applyMirrored(float value, Fct curveFct) -> float
{
    return std::copysign(curveFct(std::abs(value)), value);
}

}  // namespace

auto im3e::color::convertSrgbToLinear(float srgb) -> float
{
    return applyMirrored(srgb, [](float value) {
        return value <= SrgbLinearThreshold ? value / LinearSlope : std::pow((value + Offset) / (1.0F + Offset), Gamma);
    });
}

auto im3e::color::convertLinearToSrgb(float linear) -> float
{
    return applyMirrored(linear, [](float value) {
        return value <= LinearLinearThreshold ? value * LinearSlope
                                              : (1.0F + Offset) * std::pow(value, 1.0F / Gamma) - Offset;
    });
}

auto im3e::color::convertSrgbToLinear(const glm::vec4& srgb) -> Color
{
    return Color{
        .r = convertSrgbToLinear(srgb.x),
        .g = convertSrgbToLinear(srgb.y),
        .b = convertSrgbToLinear(srgb.z),
        .a = srgb.w,
    };
}

auto im3e::color::convertLinearToSrgb(const Color& linear) -> glm::vec4
{
    return glm::vec4{
        convertLinearToSrgb(linear.r),
        convertLinearToSrgb(linear.g),
        convertLinearToSrgb(linear.b),
        linear.a,
    };
}

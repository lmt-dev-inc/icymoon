#include <im3e/utils/core/color_utils.h>

#include <algorithm>
#include <cmath>
#include <numbers>

using namespace im3e;

namespace {

// Chroma below which a color is considered gray, so that rounding errors don't give it a random hue.
constexpr float GrayChroma = 1e-5F;

// Tolerance on linear components for the sRGB gamut check, for rounding errors of conversions: white converted to
// Oklab and back is not exactly 1.
constexpr float GamutTolerance = 1e-4F;

// Iterations of the binary search on chroma in clampToSrgbGamut: each one halves the interval, so 20 iterations
// are precise to about 1e-7 for the largest chroma (0.37), well below what 8-bit colors can show.
constexpr int GamutSearchIterations = 20;

constexpr float DegreesPerRadian = 180.0F / std::numbers::pi_v<float>;

auto convertOklabToOklch(const color::OklabColor& oklab) -> color::OklchColor
{
    const auto chroma = std::hypot(oklab.a, oklab.b);
    if (chroma < GrayChroma)
    {
        return color::OklchColor{.l = oklab.l};
    }

    auto hue = std::atan2(oklab.b, oklab.a) * DegreesPerRadian;
    if (hue < 0.0F)
    {
        hue += 360.0F;
    }
    // Adding 360 to a tiny negative angle rounds to 360 in float, outside of [0, 360).
    if (hue >= 360.0F)
    {
        hue = 0.0F;
    }
    return color::OklchColor{.l = oklab.l, .c = chroma, .h = hue};
}

auto convertOklchToOklab(const color::OklchColor& oklch) -> color::OklabColor
{
    const auto hueInRadians = oklch.h / DegreesPerRadian;
    return color::OklabColor{
        .l = oklch.l,
        .a = oklch.c * std::cos(hueInRadians),
        .b = oklch.c * std::sin(hueInRadians),
    };
}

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

// Matrices from https://bottosson.github.io/posts/oklab/, for linear sRGB components.

auto im3e::color::convertLinearToOklab(const Color& linear) -> OklabColor
{
    const auto l = std::cbrt(0.4122214708F * linear.r + 0.5363325363F * linear.g + 0.0514459929F * linear.b);
    const auto m = std::cbrt(0.2119034982F * linear.r + 0.6806995451F * linear.g + 0.1073969566F * linear.b);
    const auto s = std::cbrt(0.0883024619F * linear.r + 0.2817188376F * linear.g + 0.6299787005F * linear.b);

    return OklabColor{
        .l = 0.2104542553F * l + 0.7936177850F * m - 0.0040720468F * s,
        .a = 1.9779984951F * l - 2.4285922050F * m + 0.4505937099F * s,
        .b = 0.0259040371F * l + 0.7827717662F * m - 0.8086757660F * s,
    };
}

auto im3e::color::convertOklabToLinear(const OklabColor& oklab) -> Color
{
    const auto lRoot = oklab.l + 0.3963377774F * oklab.a + 0.2158037573F * oklab.b;
    const auto mRoot = oklab.l - 0.1055613458F * oklab.a - 0.0638541728F * oklab.b;
    const auto sRoot = oklab.l - 0.0894841775F * oklab.a - 1.2914855480F * oklab.b;

    const auto l = lRoot * lRoot * lRoot;
    const auto m = mRoot * mRoot * mRoot;
    const auto s = sRoot * sRoot * sRoot;

    return Color{
        .r = 4.0767416621F * l - 3.3077115913F * m + 0.2309699292F * s,
        .g = -1.2684380046F * l + 2.6097574011F * m - 0.3413193965F * s,
        .b = -0.0041960863F * l - 0.7034186147F * m + 1.7076147010F * s,
    };
}

auto im3e::color::convertLinearToOklch(const Color& linear) -> OklchColor
{
    return convertOklabToOklch(convertLinearToOklab(linear));
}

auto im3e::color::convertOklchToLinear(const OklchColor& oklch) -> Color
{
    return convertOklabToLinear(convertOklchToOklab(oklch));
}

auto im3e::color::mixInOklab(const Color& from, const Color& to, float t) -> Color
{
    const auto fromOklab = convertLinearToOklab(from);
    const auto toOklab = convertLinearToOklab(to);

    auto mixed = convertOklabToLinear(OklabColor{
        .l = std::lerp(fromOklab.l, toOklab.l, t),
        .a = std::lerp(fromOklab.a, toOklab.a, t),
        .b = std::lerp(fromOklab.b, toOklab.b, t),
    });
    mixed.a = std::lerp(from.a, to.a, t);
    return mixed;
}

auto im3e::color::computeLuminance(const Color& linear) -> float
{
    return 0.2126F * linear.r + 0.7152F * linear.g + 0.0722F * linear.b;
}

auto im3e::color::computeContrastRatio(const Color& linear1, const Color& linear2) -> float
{
    // The offset of 0.05 accounts for the ambient light reflected by the screen (WCAG 2).
    constexpr float Flare = 0.05F;

    const auto luminance1 = computeLuminance(linear1);
    const auto luminance2 = computeLuminance(linear2);
    return (std::max(luminance1, luminance2) + Flare) / (std::min(luminance1, luminance2) + Flare);
}

auto im3e::color::isInSrgbGamut(const Color& linear) -> bool
{
    auto isInRange = [](float value) { return value >= -GamutTolerance && value <= 1.0F + GamutTolerance; };
    return isInRange(linear.r) && isInRange(linear.g) && isInRange(linear.b);
}

auto im3e::color::clampToSrgbGamut(const OklchColor& oklch) -> OklchColor
{
    if (isInSrgbGamut(convertOklchToLinear(oklch)))
    {
        return oklch;
    }

    // Grays (chroma 0) are in the gamut for any lightness in [0, 1]: search the highest chroma that still is.
    float inGamutChroma = 0.0F;
    float outOfGamutChroma = oklch.c;
    for (int i = 0; i < GamutSearchIterations; i++)
    {
        const auto chroma = (inGamutChroma + outOfGamutChroma) / 2.0F;
        if (isInSrgbGamut(convertOklchToLinear(OklchColor{.l = oklch.l, .c = chroma, .h = oklch.h})))
        {
            inGamutChroma = chroma;
        }
        else
        {
            outOfGamutChroma = chroma;
        }
    }
    return OklchColor{.l = oklch.l, .c = inGamutChroma, .h = oklch.h};
}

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

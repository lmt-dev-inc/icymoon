#include <im3e/utils/core/color_utils.h>

#include <im3e/test_utils/glm.h>
#include <im3e/test_utils/test_utils.h>

#include <glm/vec4.hpp>

#include <array>

using namespace im3e;
using ::testing::FloatNear;

// Reference values are computed with the sRGB transfer function of IEC 61966-2-1, and with the Oklab matrices of
// https://bottosson.github.io/posts/oklab/.

namespace {

constexpr float Tolerance = 1e-5F;

// Oklab conversions chain more float operations, and the reference values have 6 decimals:
constexpr float OklabTolerance = 1e-4F;
constexpr float HueTolerance = 1e-2F;  // degrees

void expectOklab(const color::OklabColor& actual, const color::OklabColor& expected)
{
    EXPECT_THAT(actual.l, FloatNear(expected.l, OklabTolerance));
    EXPECT_THAT(actual.a, FloatNear(expected.a, OklabTolerance));
    EXPECT_THAT(actual.b, FloatNear(expected.b, OklabTolerance));
}

void expectOklch(const color::OklchColor& actual, const color::OklchColor& expected)
{
    EXPECT_THAT(actual.l, FloatNear(expected.l, OklabTolerance));
    EXPECT_THAT(actual.c, FloatNear(expected.c, OklabTolerance));
    EXPECT_THAT(actual.h, FloatNear(expected.h, HueTolerance));
}

void expectRgba(const Color& actual, const Color& expected)
{
    EXPECT_THAT(actual.r, FloatNear(expected.r, OklabTolerance));
    EXPECT_THAT(actual.g, FloatNear(expected.g, OklabTolerance));
    EXPECT_THAT(actual.b, FloatNear(expected.b, OklabTolerance));
    EXPECT_THAT(actual.a, FloatNear(expected.a, OklabTolerance));
}

}  // namespace

TEST(ColorUtilsTest, convertLinearToOklab)
{
    expectOklab(color::convertLinearToOklab(Color::Black), {.l = 0.0F, .a = 0.0F, .b = 0.0F});
    expectOklab(color::convertLinearToOklab(Color::White), {.l = 1.0F, .a = 0.0F, .b = 0.0F});
    expectOklab(color::convertLinearToOklab(Color::Red), {.l = 0.627955F, .a = 0.224863F, .b = 0.125846F});
    expectOklab(color::convertLinearToOklab(Color::Green), {.l = 0.866440F, .a = -0.233888F, .b = 0.179498F});
    expectOklab(color::convertLinearToOklab(Color::Blue), {.l = 0.452014F, .a = -0.032457F, .b = -0.311528F});
}

TEST(ColorUtilsTest, convertOklab_roundTrip)
{
    constexpr std::array Colors{
        Color::Black,
        Color::White,
        Color::Red,
        Color::Green,
        Color::Blue,
        Color{.r = 0.2F, .g = 0.5F, .b = 0.8F},
        Color{.r = 0.9F, .g = 0.1F, .b = 0.3F},
    };
    for (const auto& linear : Colors)
    {
        expectRgba(color::convertOklabToLinear(color::convertLinearToOklab(linear)), linear);
    }
}

TEST(ColorUtilsTest, convertLinearToOklch)
{
    expectOklch(color::convertLinearToOklch(Color::Red), {.l = 0.627955F, .c = 0.257683F, .h = 29.2339F});
    expectOklch(color::convertLinearToOklch(Color::Green), {.l = 0.866440F, .c = 0.294827F, .h = 142.4953F});
    expectOklch(color::convertLinearToOklch(Color::Blue), {.l = 0.452014F, .c = 0.313214F, .h = 264.0520F});
}

TEST(ColorUtilsTest, convertLinearToOklch_grayHasNoHue)
{
    expectOklch(color::convertLinearToOklch(Color::White), {.l = 1.0F, .c = 0.0F, .h = 0.0F});
    expectOklch(color::convertLinearToOklch(Color{.r = 0.2F, .g = 0.2F, .b = 0.2F}),
                {.l = 0.584804F, .c = 0.0F, .h = 0.0F});
}

TEST(ColorUtilsTest, convertOklch_roundTrip)
{
    constexpr std::array Colors{
        Color::Black,
        Color::White,
        Color::Red,
        Color::Green,
        Color::Blue,
        Color{.r = 0.2F, .g = 0.5F, .b = 0.8F},
        Color{.r = 0.9F, .g = 0.1F, .b = 0.3F},
    };
    for (const auto& linear : Colors)
    {
        expectRgba(color::convertOklchToLinear(color::convertLinearToOklch(linear)), linear);
    }
}

TEST(ColorUtilsTest, mixInOklab)
{
    expectRgba(color::mixInOklab(Color::Red, Color::Blue, 0.0F), Color::Red);
    expectRgba(color::mixInOklab(Color::Red, Color::Blue, 1.0F), Color::Blue);

    // Halfway between black and white in Oklab is a lightness of 0.5, which is 0.5^3 = 0.125 in linear:
    expectRgba(color::mixInOklab(Color::Black, Color::White, 0.5F), Color{.r = 0.125F, .g = 0.125F, .b = 0.125F});
}

TEST(ColorUtilsTest, mixInOklab_mixesAlphaLinearly)
{
    const auto mixed = color::mixInOklab(Color{.a = 0.2F}, Color{.a = 0.6F}, 0.25F);
    EXPECT_THAT(mixed.a, FloatNear(0.3F, Tolerance));
}

TEST(ColorUtilsTest, computeLuminance)
{
    EXPECT_THAT(color::computeLuminance(Color::Black), FloatEq(0.0F));
    EXPECT_THAT(color::computeLuminance(Color::White), FloatNear(1.0F, Tolerance));
    EXPECT_THAT(color::computeLuminance(Color::Red), FloatNear(0.2126F, Tolerance));
    EXPECT_THAT(color::computeLuminance(Color::Green), FloatNear(0.7152F, Tolerance));
    EXPECT_THAT(color::computeLuminance(Color::Blue), FloatNear(0.0722F, Tolerance));
}

TEST(ColorUtilsTest, computeContrastRatio)
{
    EXPECT_THAT(color::computeContrastRatio(Color::White, Color::Black), FloatNear(21.0F, Tolerance));
    EXPECT_THAT(color::computeContrastRatio(Color::Red, Color::Red), FloatNear(1.0F, Tolerance));

    // A gray of linear 0.18 on black: (0.18 + 0.05) / (0 + 0.05)
    EXPECT_THAT(color::computeContrastRatio(Color{.r = 0.18F, .g = 0.18F, .b = 0.18F}, Color::Black),
                FloatNear(4.6F, Tolerance));
}

TEST(ColorUtilsTest, computeContrastRatio_orderIndependent)
{
    EXPECT_THAT(color::computeContrastRatio(Color::Black, Color::White),
                FloatNear(color::computeContrastRatio(Color::White, Color::Black), Tolerance));
    EXPECT_THAT(color::computeContrastRatio(Color::Blue, Color::Green),
                FloatNear(color::computeContrastRatio(Color::Green, Color::Blue), Tolerance));
}

TEST(ColorUtilsTest, isInSrgbGamut)
{
    EXPECT_THAT(color::isInSrgbGamut(Color::Black), IsTrue());
    EXPECT_THAT(color::isInSrgbGamut(Color::White), IsTrue());
    EXPECT_THAT(color::isInSrgbGamut(Color{.r = 0.5F, .g = 0.2F, .b = 0.9F}), IsTrue());
    EXPECT_THAT(color::isInSrgbGamut(Color{.r = 1.00001F}), IsTrue());  // Within the tolerance for rounding errors

    EXPECT_THAT(color::isInSrgbGamut(Color{.r = 1.2F}), IsFalse());
    EXPECT_THAT(color::isInSrgbGamut(Color{.g = -0.1F}), IsFalse());
    EXPECT_THAT(color::isInSrgbGamut(Color{.b = 1.01F}), IsFalse());
}

TEST(ColorUtilsTest, clampToSrgbGamut)
{
    // A green more saturated than sRGB can display:
    constexpr color::OklchColor OutOfGamut{.l = 0.7F, .c = 0.4F, .h = 150.0F};
    ASSERT_THAT(color::isInSrgbGamut(color::convertOklchToLinear(OutOfGamut)), IsFalse());

    const auto clamped = color::clampToSrgbGamut(OutOfGamut);
    EXPECT_THAT(clamped.l, FloatEq(OutOfGamut.l));
    EXPECT_THAT(clamped.h, FloatEq(OutOfGamut.h));
    EXPECT_THAT(clamped.c, Lt(OutOfGamut.c));
    EXPECT_THAT(color::isInSrgbGamut(color::convertOklchToLinear(clamped)), IsTrue());

    // The chroma is the highest in the gamut: slightly more is out of it.
    const color::OklchColor moreChroma{.l = clamped.l, .c = clamped.c + 1e-3F, .h = clamped.h};
    EXPECT_THAT(color::isInSrgbGamut(color::convertOklchToLinear(moreChroma)), IsFalse());
}

TEST(ColorUtilsTest, clampToSrgbGamut_inGamutUnchanged)
{
    constexpr color::OklchColor InGamut{.l = 0.6F, .c = 0.05F, .h = 250.0F};
    const auto clamped = color::clampToSrgbGamut(InGamut);
    EXPECT_THAT(clamped.l, FloatEq(InGamut.l));
    EXPECT_THAT(clamped.c, FloatEq(InGamut.c));
    EXPECT_THAT(clamped.h, FloatEq(InGamut.h));
}

TEST(ColorUtilsTest, convertSrgbToLinear)
{
    EXPECT_THAT(color::convertSrgbToLinear(0.0F), FloatEq(0.0F));
    EXPECT_THAT(color::convertSrgbToLinear(1.0F), FloatNear(1.0F, Tolerance));
    EXPECT_THAT(color::convertSrgbToLinear(0.5F), FloatNear(0.2140411F, Tolerance));
    EXPECT_THAT(color::convertSrgbToLinear(0.02F), FloatNear(0.02F / 12.92F, Tolerance));  // Linear segment
}

TEST(ColorUtilsTest, convertLinearToSrgb)
{
    EXPECT_THAT(color::convertLinearToSrgb(0.0F), FloatEq(0.0F));
    EXPECT_THAT(color::convertLinearToSrgb(1.0F), FloatNear(1.0F, Tolerance));
    EXPECT_THAT(color::convertLinearToSrgb(0.5F), FloatNear(0.7353570F, Tolerance));
    EXPECT_THAT(color::convertLinearToSrgb(0.001F), FloatNear(0.01292F, Tolerance));  // Linear segment
}

TEST(ColorUtilsTest, convertSrgb_continuousAtThresholds)
{
    // Both segments of the curve meet at the thresholds:
    EXPECT_THAT(color::convertSrgbToLinear(0.04045F), FloatNear(color::convertSrgbToLinear(0.040451F), Tolerance));
    EXPECT_THAT(color::convertLinearToSrgb(0.0031308F), FloatNear(color::convertLinearToSrgb(0.0031309F), Tolerance));
}

TEST(ColorUtilsTest, convertSrgb_valuesOutsideUnitRange)
{
    EXPECT_THAT(color::convertLinearToSrgb(2.0F), FloatNear(1.3532602F, Tolerance));
    EXPECT_THAT(color::convertSrgbToLinear(-0.5F), FloatNear(-0.2140411F, Tolerance));
    EXPECT_THAT(color::convertLinearToSrgb(-0.5F), FloatNear(-0.7353570F, Tolerance));
}

TEST(ColorUtilsTest, convertSrgb_roundTrip)
{
    constexpr std::array Values{-1.5F, -0.2F, 0.0F, 0.001F, 0.04F, 0.18F, 0.5F, 0.9F, 1.0F, 3.0F};
    for (const auto value : Values)
    {
        EXPECT_THAT(color::convertSrgbToLinear(color::convertLinearToSrgb(value)), FloatNear(value, Tolerance))
            << value;
        EXPECT_THAT(color::convertLinearToSrgb(color::convertSrgbToLinear(value)), FloatNear(value, Tolerance))
            << value;
    }
}

TEST(ColorUtilsTest, convertSrgbToLinear_colorKeepsAlpha)
{
    const auto linear = color::convertSrgbToLinear(glm::vec4{0.5F, 1.0F, 0.0F, 0.5F});
    EXPECT_THAT(linear.r, FloatNear(0.2140411F, Tolerance));
    EXPECT_THAT(linear.g, FloatNear(1.0F, Tolerance));
    EXPECT_THAT(linear.b, FloatEq(0.0F));
    EXPECT_THAT(linear.a, FloatEq(0.5F));
}

TEST(ColorUtilsTest, convertLinearToSrgb_colorKeepsAlpha)
{
    const auto srgb = color::convertLinearToSrgb(Color{.r = 0.5F, .g = 1.0F, .b = 0.0F, .a = 0.25F});
    EXPECT_THAT(srgb.x, FloatNear(0.7353570F, Tolerance));
    EXPECT_THAT(srgb.y, FloatNear(1.0F, Tolerance));
    EXPECT_THAT(srgb.z, FloatEq(0.0F));
    EXPECT_THAT(srgb.w, FloatEq(0.25F));
}

TEST(ColorUtilsTest, quantizeToU8)
{
    EXPECT_THAT(color::quantizeToU8(glm::vec4{1.0F, 0.0F, 0.0F, 1.0F}), Eq(glm::u8vec4{255U, 0U, 0U, 255U}));
    EXPECT_THAT(color::quantizeToU8(glm::vec4{0.5F, 0.25F, 0.75F, 0.4F}), Eq(glm::u8vec4{128U, 64U, 191U, 102U}));
}

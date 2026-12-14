#include <im3e/utils/core/color_utils.h>

#include <im3e/test_utils/test_utils.h>

#include <glm/vec4.hpp>

#include <array>

using namespace im3e;
using ::testing::FloatNear;

// Reference values are computed with the sRGB transfer function of IEC 61966-2-1.

namespace {

constexpr float Tolerance = 1e-5F;

}  // namespace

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

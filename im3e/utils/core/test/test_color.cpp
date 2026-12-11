#include <im3e/utils/core/color.h>

#include <im3e/test_utils/glm.h>
#include <im3e/test_utils/test_utils.h>

using namespace im3e;

TEST(ColorTest, constructor)
{
    constexpr Color TestColor{.r = 0.5F, .g = 0.25F, .b = 0.38F, .a = 0.89F};
    EXPECT_THAT(TestColor.r, FloatEq(0.5F));
    EXPECT_THAT(TestColor.g, FloatEq(0.25F));
    EXPECT_THAT(TestColor.b, FloatEq(0.38F));
    EXPECT_THAT(TestColor.a, FloatEq(0.89F));
}

TEST(ColorTest, defaultConstructor)
{
    const Color color{};
    EXPECT_THAT(color.r, FloatEq(0.0F));
    EXPECT_THAT(color.g, FloatEq(0.0F));
    EXPECT_THAT(color.b, FloatEq(0.0F));
    EXPECT_THAT(color.a, FloatEq(1.0F));
}

TEST(ColorTest, fromVec4)
{
    const auto testVec4 = glm::vec4{0.1F, 0.2F, 0.3F, 0.4F};
    const auto testColor = Color::fromVec4(testVec4);
    EXPECT_THAT(testColor.r, FloatEq(0.1F));
    EXPECT_THAT(testColor.g, FloatEq(0.2F));
    EXPECT_THAT(testColor.b, FloatEq(0.3F));
    EXPECT_THAT(testColor.a, FloatEq(0.4F));
}

TEST(ColorTest, fromVec4_constexpr)
{
    constexpr auto TestVec4 = glm::vec4{0.1F, 0.2F, 0.3F, 0.4F};
    constexpr auto TestColor = Color::fromVec4(TestVec4);
    EXPECT_THAT(TestColor.r, FloatEq(0.1F));
    EXPECT_THAT(TestColor.g, FloatEq(0.2F));
    EXPECT_THAT(TestColor.b, FloatEq(0.3F));
    EXPECT_THAT(TestColor.a, FloatEq(0.4F));
}

TEST(ColorTest, toVec4)
{
    const auto testColor = Color{.r = 0.5F, .g = 0.4F, .b = 0.3F, .a = 0.2F};
    EXPECT_THAT(testColor.toVec4(), Eq(glm::vec4{0.5F, 0.4F, 0.3F, 0.2F}));
}

TEST(ColorTest, toVec4_constexpr)
{
    constexpr auto TestColor = Color{.r = 0.5F, .g = 0.4F, .b = 0.3F, .a = 0.2F};
    EXPECT_THAT(TestColor.toVec4(), Eq(glm::vec4{0.5F, 0.4F, 0.3F, 0.2F}));
}

TEST(ColorTest, toRgb)
{
    const auto testColor = Color{.r = 0.2F, .g = 0.3F, .b = 0.8F, .a = 0.9F};
    EXPECT_THAT(testColor.toRgb(), Eq(glm::vec3{0.2F, 0.3F, 0.8F}));
}

TEST(ColorTest, toRgb_constexpr)
{
    constexpr auto TestColor = Color{.r = 0.25F, .g = 0.54F, .b = 0.33F, .a = 0.62F};
    EXPECT_THAT(TestColor.toRgb(), Eq(glm::vec3{0.25F, 0.54F, 0.33F}));
}

TEST(ColorTest, data)
{
    Color color{};
    auto expectedPointer = reinterpret_cast<float*>(&color);
    EXPECT_THAT(color.data(), Eq(expectedPointer));
    EXPECT_THAT(std::as_const(color).data(), Eq(expectedPointer));
}

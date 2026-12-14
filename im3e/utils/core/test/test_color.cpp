#include <im3e/utils/core/color.h>

#include <im3e/test_utils/glm.h>
#include <im3e/test_utils/test_utils.h>

#include <utility>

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

TEST(ColorTest, constants)
{
    EXPECT_THAT(Color::Black, Eq(Color{.r = 0.0F, .g = 0.0F, .b = 0.0F, .a = 1.0F}));
    EXPECT_THAT(Color::White, Eq(Color{.r = 1.0F, .g = 1.0F, .b = 1.0F, .a = 1.0F}));
    EXPECT_THAT(Color::Red, Eq(Color{.r = 1.0F, .g = 0.0F, .b = 0.0F, .a = 1.0F}));
    EXPECT_THAT(Color::Green, Eq(Color{.r = 0.0F, .g = 1.0F, .b = 0.0F, .a = 1.0F}));
    EXPECT_THAT(Color::Blue, Eq(Color{.r = 0.0F, .g = 0.0F, .b = 1.0F, .a = 1.0F}));
}

TEST(ColorTest, constants_constexpr)
{
    static_assert(Color::Black == Color{}, "constants_constexpr failed");
    static_assert(Color::White.toVec4() == glm::vec4{1.0F, 1.0F, 1.0F, 1.0F}, "constants_constexpr failed");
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
    static_assert(TestColor.r == 0.1F, "fromVec4_constexpr failed");
    static_assert(TestColor.g == 0.2F, "fromVec4_constexpr failed");
    static_assert(TestColor.b == 0.3F, "fromVec4_constexpr failed");
    static_assert(TestColor.a == 0.4F, "fromVec4_constexpr failed");
}

TEST(ColorTest, toVec4)
{
    const auto testColor = Color{.r = 0.5F, .g = 0.4F, .b = 0.3F, .a = 0.2F};
    EXPECT_THAT(testColor.toVec4(), Eq(glm::vec4{0.5F, 0.4F, 0.3F, 0.2F}));
}

TEST(ColorTest, toVec4_constexpr)
{
    constexpr auto TestColor = Color{.r = 0.5F, .g = 0.4F, .b = 0.3F, .a = 0.2F};
    static_assert(TestColor.toVec4() == glm::vec4{0.5F, 0.4F, 0.3F, 0.2F}, "toVec4_constexpr failed");
}

/// Verifies that Color::fromVec4 and Color::toVec4 are compatible.
TEST(ColorTest, fromToVec4)
{
    constexpr Color TestColor{.r = 0.25F, .g = 0.5F, .b = 0.75F, .a = 1.0F};
    EXPECT_THAT(Color::fromVec4(TestColor.toVec4()), Eq(TestColor));
}

TEST(ColorTest, toRgb)
{
    const auto testColor = Color{.r = 0.2F, .g = 0.3F, .b = 0.8F, .a = 0.9F};
    EXPECT_THAT(testColor.toRgb(), Eq(glm::vec3{0.2F, 0.3F, 0.8F}));
}

TEST(ColorTest, toRgb_constexpr)
{
    constexpr auto TestColor = Color{.r = 0.25F, .g = 0.54F, .b = 0.33F, .a = 0.62F};
    static_assert(TestColor.toRgb() == glm::vec3{0.25F, 0.54F, 0.33F}, "toRgb_constexpr failed");
}

TEST(ColorTest, data)
{
    Color color{.r = 0.1F, .g = 0.2F, .b = 0.3F, .a = 0.4F};
    EXPECT_THAT(std::as_const(color).data()[0], FloatEq(0.1F));
    EXPECT_THAT(std::as_const(color).data()[1], FloatEq(0.2F));
    EXPECT_THAT(std::as_const(color).data()[2], FloatEq(0.3F));
    EXPECT_THAT(std::as_const(color).data()[3], FloatEq(0.4F));

    float* values = color.data();
    values[0] = 0.5F;
    values[3] = 0.8F;
    EXPECT_THAT(color, Eq(Color{.r = 0.5F, .g = 0.2F, .b = 0.3F, .a = 0.8F}));
}

TEST(ColorTest, comparisonOperator)
{
    constexpr Color color1{0.0F, 0.0F, 0.0F, 1.0F};
    constexpr Color color2{1.0F, 1.0F, 1.0F, 1.0F};
    constexpr Color color3{0.0F, 0.0F, 0.0F, 1.0F};

    EXPECT_THAT(color1 == color1, IsTrue());
    EXPECT_THAT(color1 == color2, IsFalse());
    EXPECT_THAT(color1 == color3, IsTrue());
}

TEST(ColorTest, ostreamOperator)
{
    const Color color{.r = 1.0F, .g = 0.8F, .b = 0.6F, .a = 0.4F};

    std::stringstream sstream;
    sstream << color;
    EXPECT_THAT(sstream.str(), StrEq("Color(r = 1, g = 0.8, b = 0.6, a = 0.4)"));
}

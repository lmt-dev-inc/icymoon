#pragma once

#include <glm/glm.hpp>

namespace im3e {

struct Color
{
    float r{};
    float g{};
    float b{};
    float a{1.0F};

    static constexpr auto fromVec4(const glm::vec4& vec) -> Color
    {
        return Color{.r = vec.x, .g = vec.y, .b = vec.z, .a = vec.w};
    }

    constexpr auto toVec4() const -> glm::vec4 { return glm::vec4{r, g, b, a}; }
    constexpr auto toRgb() const -> glm::vec3 { return glm::vec3{r, g, b}; }

    auto data() -> float* { return &r; }
    auto data() const -> const float* { return &r; }

    auto operator==(const Color&) const -> bool = default;
};

}  // namespace im3e

#pragma once

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <ostream>

namespace im3e {

/// @brief Color made of red, green, blue and alpha (opacity) components, in linear space.
/// Components are usually in [0, 1], but values outside are allowed: above 1 for HDR colors, and negative for
/// intermediate results or colors outside the gamut. Color doesn't clamp them: code that requires [0, 1] states it
/// in its preconditions, or clamps.
/// A default-constructed color is opaque black. Fields left out of a designated initializer keep their default:
/// `Color{.r = 1.0F}` is opaque red.
struct Color
{
    float r{};      ///< Red component.
    float g{};      ///< Green component.
    float b{};      ///< Blue component.
    float a{1.0F};  ///< Alpha component: 0 is fully transparent, 1 fully opaque.

    // Common opaque colors. They are defined after the struct, which must be complete to define constants of its type.
    static const Color Black;  ///< Opaque black, same as a default-constructed color.
    static const Color White;  ///< Opaque white.
    static const Color Red;    ///< Opaque red: the reddest color of the sRGB gamut.
    static const Color Green;  ///< Opaque green: the greenest color of the sRGB gamut.
    static const Color Blue;   ///< Opaque blue: the bluest color of the sRGB gamut.

    /// @brief Create a color from a vector holding its components.
    /// @param vec Red, green, blue and alpha, in x, y, z and w.
    static constexpr auto fromVec4(const glm::vec4& vec) -> Color
    {
        // x, y, z, w rather than r, g, b, a: glm's constructor sets the former, and reading the other members of
        // the union isn't allowed in a constant expression.
        return Color{.r = vec.x, .g = vec.y, .b = vec.z, .a = vec.w};
    }

    /// @brief Get the components as a vector, e.g. to pass the color to a renderer.
    /// @return Red, green, blue and alpha, in x, y, z and w.
    constexpr auto toVec4() const -> glm::vec4 { return glm::vec4{r, g, b, a}; }

    /// @brief Get the red, green and blue components, without alpha.
    /// @return Red, green and blue, in x, y and z.
    constexpr auto toRgb() const -> glm::vec3 { return glm::vec3{r, g, b}; }

    /// @brief Get a pointer to the 4 contiguous components, in the order r, g, b, a.
    /// It lets APIs taking an array of 4 floats, such as ImGui::ColorEdit4, read or write the color in place.
    /// @return Pointer to r, valid while the color lives.
    auto data() -> float* { return &r; }

    /// @copydoc data()
    auto data() const -> const float* { return &r; }

    /// @brief Compare two colors component by component, exactly.
    auto operator==(const Color&) const -> bool = default;
};

inline constexpr Color Color::Black{};
inline constexpr Color Color::White{.r = 1.0F, .g = 1.0F, .b = 1.0F};
inline constexpr Color Color::Red{.r = 1.0F};
inline constexpr Color Color::Green{.g = 1.0F};
inline constexpr Color Color::Blue{.b = 1.0F};

static_assert(sizeof(Color) == 4 * sizeof(float), "Color::data() requires r, g, b, a to be contiguous");

/// @brief Write a color to a stream, as `Color(r = 1, g = 0.5, b = 0, a = 1)`.
/// @param stream Stream to write to.
/// @param color Color to write.
/// @return The given stream.
auto operator<<(std::ostream& stream, const Color& color) -> std::ostream&;

}  // namespace im3e

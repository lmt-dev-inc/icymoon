#include <im3e/utils/core/color.h>

#include <fmt/format.h>

using namespace im3e;

auto im3e::operator<<(std::ostream& stream, const Color& color) -> std::ostream&
{
    stream << fmt::format("Color(r = {}, g = {}, b = {}, a = {})", color.r, color.g, color.b, color.a);
    return stream;
}

#include "glm.h"

#include <fmt/format.h>

void glm::PrintTo(const glm::u16vec3& vec, std::ostream* stream)
{
    *stream << fmt::format("({}, {}, {})", vec.x, vec.y, vec.z);
}

void glm::PrintTo(const glm::u32vec2& vec, std::ostream* stream)
{
    *stream << fmt::format("({}, {})", vec.x, vec.y);
}

void glm::PrintTo(const glm::u32vec3& vec, std::ostream* stream)
{
    *stream << fmt::format("({}, {}, {})", vec.x, vec.y, vec.z);
}

void glm::PrintTo(const glm::vec2& vec, std::ostream* stream)
{
    *stream << fmt::format("({}, {})", vec.x, vec.y);
}

void glm::PrintTo(const glm::vec3& vec, std::ostream* stream)
{
    *stream << fmt::format("({}, {}, {})", vec.x, vec.y, vec.z);
}

void glm::PrintTo(const glm::vec4& vec, std::ostream* stream)
{
    *stream << fmt::format("({}, {}, {}, {})", vec.x, vec.y, vec.z, vec.w);
}

void glm::PrintTo(const glm::quat& quat, std::ostream* stream)
{
    *stream << fmt::format("({}, {}, {}, {})", quat.w, quat.x, quat.y, quat.z);
}

void glm::PrintTo(const glm::u8vec4& vec, std::ostream* stream)
{
    *stream << fmt::format("({}, {}, {}, {})", vec.x, vec.y, vec.z, vec.w);
}

void glm::PrintTo(const glm::mat4& mat, std::ostream* stream)
{
    *stream << fmt::format("([{}, {}, {}, {}], [{}, {}, {}, {}], [{}, {}, {}, {}], [{}, {}, {}, {}])", mat[0][0],
                           mat[0][1], mat[0][2], mat[0][3], mat[1][0], mat[1][1], mat[1][2], mat[1][3], mat[2][0],
                           mat[2][1], mat[2][2], mat[2][3], mat[3][0], mat[3][1], mat[3][2], mat[3][3]);
}

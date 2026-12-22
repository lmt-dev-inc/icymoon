#pragma once

#include <gmock/gmock.h>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <limits>

namespace glm {

void PrintTo(const glm::u16vec3& vec, std::ostream* stream);
void PrintTo(const glm::u32vec2& vec, std::ostream* stream);
void PrintTo(const glm::u32vec3& vec, std::ostream* stream);
void PrintTo(const glm::vec2& vec, std::ostream* stream);
void PrintTo(const glm::vec3& vec, std::ostream* stream);
void PrintTo(const glm::vec4& vec, std::ostream* stream);
void PrintTo(const glm::quat& quat, std::ostream* stream);
void PrintTo(const glm::u8vec4& vec, std::ostream* stream);
void PrintTo(const glm::mat4& mat, std::ostream* stream);

}  // namespace glm

namespace im3e {

inline auto Eq(const glm::u8vec4& vec)
{
    return testing::AllOf(testing::Field("x", &glm::u8vec4::x, testing::Eq(vec.x)),
                          testing::Field("y", &glm::u8vec4::y, testing::Eq(vec.y)),
                          testing::Field("z", &glm::u8vec4::z, testing::Eq(vec.z)),
                          testing::Field("w", &glm::u8vec4::w, testing::Eq(vec.w)));
}

inline auto Near(uint8_t value, uint8_t maxAbsError)
{
    const auto min = static_cast<uint8_t>(std::max(int32_t{value} - int32_t{maxAbsError}, 0));
    const auto max = static_cast<uint8_t>(std::min(int32_t{value} + int32_t{maxAbsError}, 255));
    return testing::AllOf(testing::Ge(min), testing::Le(max));
}

inline auto Near(const glm::u8vec4& vec, uint8_t maxAbsError)
{
    return testing::AllOf(testing::Field("x", &glm::u8vec4::x, Near(vec.x, maxAbsError)),
                          testing::Field("y", &glm::u8vec4::y, Near(vec.y, maxAbsError)),
                          testing::Field("z", &glm::u8vec4::z, Near(vec.z, maxAbsError)),
                          testing::Field("w", &glm::u8vec4::w, Near(vec.w, maxAbsError)));
}

inline auto FloatEq(const glm::vec2& vec)
{
    return testing::AllOf(testing::Field("x", &glm::vec2::x, testing::FloatEq(vec.x)),
                          testing::Field("y", &glm::vec2::y, testing::FloatEq(vec.y)));
}

inline auto FloatEq(const glm::vec3& vec)
{
    return testing::AllOf(testing::Field("x", &glm::vec3::x, testing::FloatEq(vec.x)),
                          testing::Field("y", &glm::vec3::y, testing::FloatEq(vec.y)),
                          testing::Field("z", &glm::vec3::z, testing::FloatEq(vec.z)));
}

inline auto FloatEq(const glm::vec4& vec)
{
    return testing::AllOf(testing::Field("x", &glm::vec4::x, testing::FloatEq(vec.x)),
                          testing::Field("y", &glm::vec4::y, testing::FloatEq(vec.y)),
                          testing::Field("z", &glm::vec4::z, testing::FloatEq(vec.z)),
                          testing::Field("w", &glm::vec4::w, testing::FloatEq(vec.w)));
}

inline auto FloatEq(const glm::quat& quat)
{
    return testing::AllOf(testing::Field("w", &glm::quat::w, testing::FloatEq(quat.w)),
                          testing::Field("x", &glm::quat::x, testing::FloatEq(quat.x)),
                          testing::Field("y", &glm::quat::y, testing::FloatEq(quat.y)),
                          testing::Field("z", &glm::quat::z, testing::FloatEq(quat.z)));
}

inline auto FloatEq(const glm::mat4& mat)
{
    return testing::AllOf(testing::ResultOf([](const glm::mat4& m) { return m[0]; }, FloatEq(mat[0])),
                          testing::ResultOf([](const glm::mat4& m) { return m[1]; }, FloatEq(mat[1])),
                          testing::ResultOf([](const glm::mat4& m) { return m[2]; }, FloatEq(mat[2])),
                          testing::ResultOf([](const glm::mat4& m) { return m[3]; }, FloatEq(mat[3])));
}

inline auto FloatNear(const glm::vec2& vec, float maxAbsError = std::numeric_limits<float>::epsilon())
{
    return testing::AllOf(testing::Field("x", &glm::vec2::x, testing::FloatNear(vec.x, maxAbsError)),
                          testing::Field("y", &glm::vec2::y, testing::FloatNear(vec.y, maxAbsError)));
}

inline auto FloatNear(const glm::vec3& vec, float maxAbsError = std::numeric_limits<float>::epsilon())
{
    return testing::AllOf(testing::Field("x", &glm::vec3::x, testing::FloatNear(vec.x, maxAbsError)),
                          testing::Field("y", &glm::vec3::y, testing::FloatNear(vec.y, maxAbsError)),
                          testing::Field("z", &glm::vec3::z, testing::FloatNear(vec.z, maxAbsError)));
}

inline auto FloatNear(const glm::vec4& vec, float maxAbsError = std::numeric_limits<float>::epsilon())
{
    return testing::AllOf(testing::Field("x", &glm::vec4::x, testing::FloatNear(vec.x, maxAbsError)),
                          testing::Field("y", &glm::vec4::y, testing::FloatNear(vec.y, maxAbsError)),
                          testing::Field("z", &glm::vec4::z, testing::FloatNear(vec.z, maxAbsError)),
                          testing::Field("w", &glm::vec4::w, testing::FloatNear(vec.w, maxAbsError)));
}

inline auto FloatNear(const glm::quat& quat, float maxAbsError = std::numeric_limits<float>::epsilon())
{
    return testing::AllOf(testing::Field("w", &glm::quat::w, testing::FloatNear(quat.w, maxAbsError)),
                          testing::Field("x", &glm::quat::x, testing::FloatNear(quat.x, maxAbsError)),
                          testing::Field("y", &glm::quat::y, testing::FloatNear(quat.y, maxAbsError)),
                          testing::Field("z", &glm::quat::z, testing::FloatNear(quat.z, maxAbsError)));
}

inline auto FloatNear(const glm::mat4& mat, float maxAbsError = std::numeric_limits<float>::epsilon())
{
    return testing::AllOf(testing::ResultOf([](const glm::mat4& m) { return m[0]; }, FloatNear(mat[0], maxAbsError)),
                          testing::ResultOf([](const glm::mat4& m) { return m[1]; }, FloatNear(mat[1], maxAbsError)),
                          testing::ResultOf([](const glm::mat4& m) { return m[2]; }, FloatNear(mat[2], maxAbsError)),
                          testing::ResultOf([](const glm::mat4& m) { return m[3]; }, FloatNear(mat[3], maxAbsError)));
}

}  // namespace im3e

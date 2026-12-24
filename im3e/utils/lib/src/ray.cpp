#include <im3e/utils/ray.h>

using namespace im3e;

namespace {

auto unprojectPoint(const glm::mat4& inverseProjection, const glm::vec2& ndcPoint, float depth) -> glm::vec3
{
    auto result = inverseProjection * glm::vec4{ndcPoint.x, ndcPoint.y, depth, 1.0F};
    return glm::vec3{result} / result.w;
}

}  // namespace

auto im3e::createRayFromNdc(const glm::mat4& inverseProjection, const glm::vec2& ndcPoint) -> Ray
{
    const auto nearPoint = unprojectPoint(inverseProjection, ndcPoint, 1.0F);
    const auto midPoint = unprojectPoint(inverseProjection, ndcPoint, 0.5F);
    return Ray{
        .origin = nearPoint,
        .direction = glm::normalize(midPoint - nearPoint),
    };
}

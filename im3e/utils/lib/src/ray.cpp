#include <im3e/utils/ray.h>

using namespace im3e;

auto im3e::createRayFromNdc(const glm::mat4& inverseProjection, const glm::vec2& ndcPoint) -> Ray
{
    // Unprojecting the NDC point at a given depth gives the homogeneous point nearPoint + (depth - 1) * depthAxis,
    // which is then divided by its w:
    const auto nearPoint = inverseProjection * glm::vec4{ndcPoint.x, ndcPoint.y, 1.0F, 1.0F};
    const auto depthAxis = inverseProjection[2];

    // The direction is the derivative of that division at the near plane, negated as depth decreases away from the
    // viewer. The factor 1 / w^2 is left out: it is positive, so it only changes the length. Subtracting two
    // unprojected points instead would lose precision when the near and far planes are close, as the points would be
    // almost equal.
    const auto direction = glm::vec3{nearPoint} * depthAxis.w - glm::vec3{depthAxis} * nearPoint.w;

    return Ray{
        .origin = glm::vec3{nearPoint} / nearPoint.w,
        .direction = glm::normalize(direction),
    };
}

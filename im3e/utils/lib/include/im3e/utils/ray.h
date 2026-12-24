#pragma once

#include <glm/glm.hpp>

namespace im3e {

/// @brief Represents a ray in 3D with an origin and normalized direction.
struct Ray
{
    glm::vec3 origin{};
    glm::vec3 direction{};
};

/// @brief Creates the ray through a position in normalized device coordinates (NDC).
/// @details The ray starts on the near plane and points away from the viewer. It works for any projection that follows
/// the clip space of docs/standards/math_conventions.md, perspective or orthographic.
///
/// The ray is in the space that inverseProjection maps NDC to: view space for the inverse of a projection matrix, world
/// space for the inverse of a view-projection matrix. Prefer the former, and transform the ray to world space with the
/// pose of the camera: the inverse of a view-projection matrix contains the position of the camera, which has to cancel
/// out of the direction. This loses precision when the camera is far from the world's origin.
/// @param inverseProjection Inverse of a projection matrix, or of a view-projection matrix.
/// @param ndcPoint Position in NDC, with y pointing down: (-1, -1) is the top-left corner of the view.
/// @pre The inverted matrix follows the project's clip space: depth reversed, 1 at the near plane.
/// @return Ray in the space described above, with a normalized direction.
auto createRayFromNdc(const glm::mat4& inverseProjection, const glm::vec2& ndcPoint) -> Ray;

}  // namespace im3e

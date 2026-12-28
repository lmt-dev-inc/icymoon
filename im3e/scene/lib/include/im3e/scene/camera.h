#pragma once

#include <im3e/property/property_interface.h>
#include <im3e/utils/ray.h>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include <memory>

namespace im3e {

/// @brief Perspective camera of a scene: its pose (position and orientation) and its lens (vertical field of view,
/// near and far distances).
/// @details The camera has no aspect ratio, so that views of different sizes can share it: each view computes its
/// projection with calculatePerspectiveProjection(). The camera looks along its local -Z axis, with local +Y up and
/// local +X to the right (see "World and object axes" in docs/standards/math_conventions.md).
///
/// Every parameter is published as a property (see getProperties()), so that it can be edited in the GUI. The camera
/// has no change notification: readers, such as frame pipelines, read it whenever they need it.
class ICamera
{
public:
    virtual ~ICamera() = default;

    /// @brief Sets the vertical field of view.
    /// @param fovY Angle between the top and bottom planes of the view frustum, in radians. Clamped to [1°, 179°].
    virtual void setFovY(float fovY) = 0;

    /// @brief Sets the distance from the camera to the near plane.
    /// @details The near distance always stays lower than the far distance: if the new near distance is greater than
    /// or equal to the far distance, the far distance is moved just beyond it.
    /// @param nearDistance Distance in scene units. Clamped to be greater than 0.
    virtual void setNear(float nearDistance) = 0;

    /// @brief Sets the distance from the camera to the far plane.
    /// @details The far distance always stays greater than the near distance: if the new far distance is lower than
    /// or equal to the near distance, the near distance is moved just below it.
    /// @param farDistance Distance in scene units. Clamped to be greater than 0.
    virtual void setFar(float farDistance) = 0;

    /// @brief Sets the position of the camera, in world space.
    virtual void setPosition(const glm::vec3& position) = 0;

    /// @brief Sets the orientation of the camera from the direction it looks at and its up vector.
    /// @details Neither vector needs to be normalized, and up doesn't need to be orthogonal to direction: the camera's
    /// up is the component of the given up vector orthogonal to the direction.
    /// @param direction Direction the camera looks at, in world space.
    /// @param up Up vector of the camera, in world space.
    /// @throws std::invalid_argument if a vector is zero, or if they are parallel.
    virtual void setDirection(const glm::vec3& direction, const glm::vec3& up) = 0;

    /// @brief Returns the vertical field of view, in radians.
    virtual auto getFovY() const -> float = 0;
    /// @brief Returns the distance from the camera to the near plane, in scene units.
    virtual auto getNear() const -> float = 0;
    /// @brief Returns the distance from the camera to the far plane, in scene units.
    virtual auto getFar() const -> float = 0;
    /// @brief Returns the position of the camera, in world space.
    virtual auto getPosition() const -> glm::vec3 = 0;

    /// @brief Returns the orientation of the camera: the rotation from its local axes to the world axes.
    /// @details The camera's forward direction in world space is `getOrientation() * glm::vec3{0.0F, 0.0F, -1.0F}`.
    /// The default orientation is the identity: the camera looks along the world's -Z axis, with +Y up.
    virtual auto getOrientation() const -> glm::quat = 0;

    /// @brief Returns the view matrix, which transforms positions from world space to view space.
    /// @details It is the inverse of the camera's pose: view space is the local space of the camera, where x points
    /// right, y up, and the camera looks down -z (see docs/standards/math_conventions.md).
    virtual auto getViewMatrix() const -> glm::mat4 = 0;

    /// @brief Returns the properties of the camera, named "Camera": "FOV Y", "Near", "Far", "Position" and
    /// "Orientation".
    /// @details Setting a property is equivalent to calling the matching setter. The group lives as long as the
    /// camera.
    virtual auto getProperties() -> std::weak_ptr<IPropertyGroupAccessor> = 0;
    /// @copydoc getProperties()
    virtual auto getProperties() const -> std::weak_ptr<const IPropertyGroupAccessor> = 0;
};

/// @brief Creates a camera at the origin, looking along the world's -Z axis with +Y up, with a vertical field of view
/// of 60°, a near distance of 0.1 and a far distance of 1,000,000.
auto createCamera() -> std::shared_ptr<ICamera>;

/// @brief Calculate a perspective projection matrix from the given camera and aspect ratio.
/// @details See "Projection matrices" in docs/standards/math_conventions.md for more detail on the returned matrix.
/// @param camera Camera from which perspective projection is calculated.
/// @param aspectRatio Aspect ratio of the view to which the camera is projected: its width divided by its height.
/// @pre aspectRatio > 0.
/// @return Projection matrix.
/// @throws std::invalid_argument if the camera's near distance is greater than or equal to its far distance.
/// @throws std::invalid_argument if aspectRatio is lower or equal to zero.
auto calculatePerspectiveProjection(const ICamera& camera, float aspectRatio) -> glm::mat4;

/// @brief Creates the world-space ray of a camera through a position in normalized device coordinates (NDC).
/// @details The ray starts at the position of the camera, and goes through what is rendered at ndcPoint in a view that
/// uses calculatePerspectiveProjection() with the same aspect ratio. It can also meet objects between the camera and
/// its near plane, which aren't rendered.
///
/// Each call inverts the projection matrix. To create many rays for the same view, invert it once and call
/// createRayFromNdc() instead, which gives rays in view space that start on the near plane.
/// @param camera Camera the ray is created from.
/// @param aspectRatio Aspect ratio of the view that ndcPoint belongs to: its width divided by its height.
/// @param ndcPoint Position in NDC, with y pointing down: (-1, -1) is the top-left corner of the view.
/// @pre aspectRatio > 0.
/// @return Ray in world space, with a normalized direction.
/// @throws std::invalid_argument if the camera's near distance is greater than or equal to its far distance.
/// @throws std::invalid_argument if aspectRatio is lower or equal to zero.
auto createCameraRayFromNdc(const ICamera& camera, float aspectRatio, const glm::vec2& ndcPoint) -> Ray;

}  // namespace im3e

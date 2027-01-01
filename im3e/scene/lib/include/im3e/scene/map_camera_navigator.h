#pragma once

#include <im3e/scene/camera.h>
#include <im3e/utils/math_utils.h>

#include <glm/glm.hpp>

#include <memory>

namespace im3e {

/// @brief Configuration of a MapCameraNavigator.
struct MapCameraNavigatorConfig
{
    /// Height of the ground, in world space.
    float groundHeight{0.0F};

    /// Range of the tilt set by MapCameraNavigator::orbit(), in radians. The tilt is the angle between the direction
    /// the camera looks at and straight down: 0 looks straight down, and 90° looks at the horizon.
    /// The highest maximum is 84°: beyond it, the ground point the camera looks at is too far away to be the target.
    float minTilt{0.0F};
    float maxTilt{70.0_fdeg};
};

/// @brief Moves a camera over a map: pans along the ground, orbits around a target point, and changes the distance
/// to it.
/// @details The ground is a horizontal plane. The target is the ground point the camera looks at. If that point
/// is farther than 10 times the height of the camera above the ground, or if the camera doesn't look at the ground, the
/// target is the point at that distance in front of the camera. A camera at ground level is its own target.
///
/// The navigator keeps no copy of the camera's pose: each function reads it from the camera, and writes the new one
/// back. The camera can therefore be changed by others between calls, e.g. in the GUI or by another navigator.
class MapCameraNavigator
{
public:
    /// @brief Creates a navigator for the given camera.
    /// @param camera Camera to move. Its pose is left unchanged, even if its tilt is outside the range of the config.
    /// @param config Configuration of the navigator.
    /// @throws std::invalid_argument if camera is null.
    /// @throws std::invalid_argument if the tilt range isn't ordered and within [0°, 84°].
    explicit MapCameraNavigator(std::shared_ptr<ICamera> camera, MapCameraNavigatorConfig config = {});

    /// @brief Moves the camera horizontally, so that the ground point seen at ndcFrom is then seen at ndcTo.
    /// @details The orientation doesn't change. Ground closer than the near plane isn't rendered, but can still be
    /// dragged.
    ///
    /// Ground points are limited to a horizontal distance of 10 times the height of the camera above the ground, as the
    /// camera would move very far for a small drag close to the horizon. A position that shows farther ground or the
    /// sky stands for the point at that distance in the same horizontal direction. Successive calls therefore keep the
    /// dragged point under the cursor when it comes back from the sky.
    ///
    /// Nothing happens if the camera is below the ground, or if one of the positions is straight up.
    /// @param aspectRatio Aspect ratio of the view that the positions belong to: its width divided by its height.
    /// @param ndcFrom Start position in normalized device coordinates (NDC).
    /// @param ndcTo End position in NDC.
    /// @throws std::invalid_argument if aspectRatio is lower or equal to zero.
    void pan(float aspectRatio, const glm::vec2& ndcFrom, const glm::vec2& ndcTo);

    /// @brief Turns the camera around its target, which stays at the same distance in the center of the view.
    /// @details Any roll of the camera is removed.
    /// @param headingDelta Angle to turn by about the world's Y axis, in radians. Positive values turn the camera to
    /// its left, i.e. counter-clockwise when seen from above.
    /// @param tiltDelta Angle to add to the tilt, in radians. The new tilt is clamped to the range of the config,
    /// even if the delta is 0.
    void orbit(float headingDelta, float tiltDelta);

    /// @brief Moves the camera closer to its target, or farther from it.
    /// @details The orientation doesn't change. The new distance is at least the camera's near distance, so that the
    /// camera never reaches its target. A camera that is already closer than that stays in place when moving closer.
    ///
    /// Moving farther stops at half the camera's far distance, so that the target stays visible. A camera that is
    /// already farther than that stays in place when moving farther. If the near distance is greater than half the far
    /// distance, the near distance is used for both limits.
    ///
    /// When the camera looks above the horizon, moving farther also moves it down. It then stops at its near distance
    /// above the ground, or stays in place if it is already lower.
    /// @param factor Factor applied to the distance to the target: less than 1 moves closer, greater than 1 farther.
    /// @throws std::invalid_argument if factor isn't greater than 0.
    void scaleDistance(float factor);

private:
    std::shared_ptr<ICamera> m_camera;
    const MapCameraNavigatorConfig m_config;
};

}  // namespace im3e

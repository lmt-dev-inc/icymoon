#include <im3e/scene/map_camera_navigator.h>

#include <im3e/utils/math_utils.h>
#include <im3e/utils/ray.h>
#include <im3e/utils/throw_utils.h>

#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cmath>
#include <optional>
#include <stdexcept>
#include <utility>

using namespace im3e;

namespace {

/// Beyond this distance, a ground point is too far away to be a useful target, or to be dragged. Using the height
/// rather than a fixed distance adapts to the scale of the scene.
constexpr float MaxGroundDistancePerHeight = 10.0F;

/// Highest tilt, rounded down, at which the ground point is within MaxGroundDistancePerHeight: acos(1 / 10). At higher
/// tilts, the target would move closer after each orbit, and above 90 degrees the camera would be below the ground.
constexpr float HighestMaxTilt = 84.0_fdeg;

/// Part of the camera's far distance at which moving away from the target stops. At the far distance itself, the target
/// would be on the far plane, and the ground behind it wouldn't be rendered.
constexpr float MaxDistancePerFar = 0.5F;

/// Pose of a camera without roll, relative to the point it looks at.
struct MapPose
{
    glm::vec3 target{};
    float distance{};
    float heading{};  // about the world's Y axis, 0 when the top of the view points to -Z
    float tilt{};     // from looking straight to looking down
};

auto validateConfig(MapCameraNavigatorConfig config) -> MapCameraNavigatorConfig
{
    throwIfFalse<std::invalid_argument>(
        config.minTilt >= 0.0F && config.minTilt <= config.maxTilt && config.maxTilt <= HighestMaxTilt,
        "Map camera navigator requires an ordered tilt range within [0, 84] degrees");
    return config;
}

/// Returns the distance along the ray to the ground, or nullopt if the ray doesn't reach the ground from above.
auto calculateDistanceToGround(const Ray& ray, float groundHeight) -> std::optional<float>
{
    if (ray.direction.y >= 0.0F || ray.origin.y < groundHeight)
    {
        return std::nullopt;
    }
    return (groundHeight - ray.origin.y) / ray.direction.y;
}

auto calculateHeading(const glm::vec3& forward, const glm::vec3& up) -> float
{
    // The heading is the horizontal direction the camera faces. When it looks straight down or up, its forward vector
    // has no horizontal part, so the heading comes from its up vector: the top of the view when looking down, the
    // bottom when looking up.
    constexpr float MinHorizontalLength = 1.0e-3F;
    const auto isVertical = glm::length(glm::vec2{forward.x, forward.z}) < MinHorizontalLength;
    const auto direction = !isVertical ? forward : (forward.y < 0.0F ? up : -up);
    return std::atan2(-direction.x, -direction.z);
}

auto calculateMapPose(const ICamera& camera, const MapCameraNavigatorConfig& config) -> MapPose
{
    const auto position = camera.getPosition();
    const auto orientation = camera.getOrientation();
    const auto forward = orientation * glm::vec3{0.0F, 0.0F, -1.0F};
    const auto up = orientation * glm::vec3{0.0F, 1.0F, 0.0F};

    const auto maxDistance = MaxGroundDistancePerHeight * std::abs(position.y - config.groundHeight);

    const auto distanceOpt = calculateDistanceToGround(Ray{.origin = position, .direction = forward},
                                                       config.groundHeight);
    const auto distance = std::min(distanceOpt.value_or(maxDistance), maxDistance);

    return MapPose{
        .target = position + distance * forward,
        .distance = distance,
        .heading = calculateHeading(forward, up),
        .tilt = std::atan2(glm::length(glm::vec2{forward.x, forward.z}), -forward.y),
    };
}

void applyMapPose(ICamera& camera, const MapPose& pose)
{
    // With no heading and no tilt, the camera looks straight down with the top of the view pointing to -Z:
    const auto rotation = glm::angleAxis(pose.heading, glm::vec3{0.0F, 1.0F, 0.0F}) *
                          glm::angleAxis(pose.tilt, glm::vec3{1.0F, 0.0F, 0.0F});
    const auto forward = rotation * glm::vec3{0.0F, -1.0F, 0.0F};
    const auto up = rotation * glm::vec3{0.0F, 0.0F, -1.0F};

    camera.setPosition(pose.target - pose.distance * forward);
    camera.setDirection(forward, up);
}

}  // namespace

MapCameraNavigator::MapCameraNavigator(std::shared_ptr<ICamera> camera, MapCameraNavigatorConfig config)
  : m_camera(throwIfArgNull(std::move(camera), "Map camera navigator requires a camera"))
  , m_config(validateConfig(std::move(config)))
{
}

void MapCameraNavigator::pan(float aspectRatio, const glm::vec2& ndcFrom, const glm::vec2& ndcTo)
{
    // Returns the horizontal offset from the camera to the ground point:
    const auto findGroundOffset = [&](const glm::vec2& ndcPoint) -> std::optional<glm::vec2> {
        const auto ray = createCameraRayFromNdc(*m_camera, aspectRatio, ndcPoint);
        const auto height = ray.origin.y - m_config.groundHeight;
        if (height < 0.0F)
        {
            return std::nullopt;
        }

        const glm::vec2 horizontalDirection{ray.direction.x, ray.direction.z};
        const auto horizontalLength = glm::length(horizontalDirection);
        const auto maxDistance = MaxGroundDistancePerHeight * height;
        const auto distance = calculateDistanceToGround(ray, m_config.groundHeight);
        if (distance && *distance * horizontalLength <= maxDistance)
        {
            return *distance * horizontalDirection;
        }

        // Close to the horizon, a small mouse movement would move the camera very far. Use the point at the maximum
        // distance in the same direction instead, also for the sky. Ignoring these positions would lose a part of the
        // drag, and the dragged point wouldn't be under the cursor anymore when it comes back to the ground.
        constexpr float MinHorizontalLength = 1.0e-3F;
        if (horizontalLength < MinHorizontalLength)
        {
            return std::nullopt;  // straight up
        }
        return maxDistance / horizontalLength * horizontalDirection;
    };

    const auto from = findGroundOffset(ndcFrom);
    const auto to = findGroundOffset(ndcTo);
    if (from && to)
    {
        // Only x and z change, so that rounding errors never make the height of the camera drift:
        const auto offset = *from - *to;
        m_camera->setPosition(m_camera->getPosition() + glm::vec3{offset.x, 0.0F, offset.y});
    }
}

void MapCameraNavigator::orbit(float headingDelta, float tiltDelta)
{
    auto pose = calculateMapPose(*m_camera, m_config);
    pose.heading += headingDelta;
    pose.tilt = std::clamp(pose.tilt + tiltDelta, m_config.minTilt, m_config.maxTilt);
    applyMapPose(*m_camera, pose);
}

void MapCameraNavigator::scaleDistance(float factor)
{
    throwIfFalse<std::invalid_argument>(factor > 0.0F, "Map camera distance factor must be greater than 0");

    const auto pose = calculateMapPose(*m_camera, m_config);

    // The camera can already be closer than its near distance. Only moving away brings it back to that distance, so
    // that moving closer never moves it backwards:
    const auto near = m_camera->getNear();
    const auto minDistance = factor > 1.0F ? near : std::min(pose.distance, near);

    // The camera can also already be beyond its maximum distance. It then stays in place when moving away, and moves
    // closer without jumping to the maximum. The minimum distance is applied last, as it can be the greater one when
    // the near and far distances are close to each other:
    const auto maxDistance = std::max(pose.distance, MaxDistancePerFar * m_camera->getFar());
    auto distance = std::max(std::min(pose.distance * factor, maxDistance), minDistance);

    // Looking above the horizon, moving away moves the camera down. Stop at the near distance above the ground, or in
    // place if the camera is already lower:
    const auto forward = m_camera->getOrientation() * glm::vec3{0.0F, 0.0F, -1.0F};
    const auto height = m_camera->getPosition().y - m_config.groundHeight;
    if (forward.y > 0.0F && height >= 0.0F)
    {
        distance = std::min(distance, pose.distance + std::max(height - near, 0.0F) / forward.y);
    }

    // Unlike applyMapPose(), this keeps the orientation as it is, including any roll:
    m_camera->setPosition(pose.target - distance * forward);
}

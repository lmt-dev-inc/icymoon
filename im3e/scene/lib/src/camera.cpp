#include <im3e/scene/camera.h>

#include <im3e/property/property.h>
#include <im3e/property/property_group.h>
#include <im3e/utils/math_utils.h>
#include <im3e/utils/throw_utils.h>

#include <glm/gtx/transform.hpp>

#include <cmath>
#include <limits>
#include <stdexcept>

using namespace im3e;

namespace {

class Camera : public ICamera
{
public:
    Camera() = default;

    void setFovY(float fovY) override { m_fovY.setValue(fovY); }
    void setNear(float nearDistance) override { m_near.setValue(nearDistance); }
    void setFar(float farDistance) override { m_far.setValue(farDistance); }
    void setPosition(const glm::vec3& position) override { m_position.setValue(position); }
    void setDirection(const glm::vec3& direction, const glm::vec3& up) override
    {
        const auto orientation = glm::quatLookAtRH(glm::normalize(direction), glm::normalize(up));

        // A degenerate input (e.g. parallel or zero vectors) gives a non-unit quaternion, or NaN:
        constexpr float Tolerance = 1.0e-4F;
        throwIfFalse<std::invalid_argument>(std::abs(glm::dot(orientation, orientation) - 1.0F) < Tolerance,
                                            "Camera direction and up vector must be non-zero and not parallel");

        m_orientation.setValue(orientation);
    }

    auto getFovY() const -> float override { return m_fovY.getValue(); }
    auto getNear() const -> float override { return m_near.getValue(); }
    auto getFar() const -> float override { return m_far.getValue(); }
    auto getPosition() const -> glm::vec3 override { return m_position.getValue(); }
    auto getOrientation() const -> glm::quat override { return m_orientation.getValue(); }
    auto getViewMatrix() const -> glm::mat4 override
    {
        // The view matrix is the inverse of the camera transformation: T * R inversed to inverse(R) * inverse(T):
        // - inverse(R): the inverse of a unit quaternion is its conjugate
        // - inverse(T): translation by -position
        return glm::mat4_cast(glm::conjugate(m_orientation.getValue())) * glm::translate(-m_position.getValue());
    }
    auto getProperties() -> std::weak_ptr<IPropertyGroupAccessor> override { return m_properties.getAccessor(); }
    auto getProperties() const -> std::weak_ptr<const IPropertyGroupAccessor> override
    {
        return m_properties.getAccessor();
    }

private:
    Property<float> m_fovY{{
        .name = "FOV Y",
        .description = "Vertical field of view",
        .defaultValue = 60.0_fdeg,
        .minValue = 1.0_fdeg,
        .maxValue = 179.0_fdeg,
    }};
    Property<float> m_near{
        {
            .name = "Near",
            .description = "Distance from the eye to the near plane of the camera",
            .defaultValue = 0.1F,
            .minValue = std::numeric_limits<float>::epsilon(),
        },
        [this](auto nearValue) {
            if (nearValue >= m_far.getValue())
            {
                m_far.setValue(std::nextafter(nearValue, std::numeric_limits<float>::max()));
            }
        },
    };
    Property<float> m_far{
        {
            .name = "Far",
            .description = "Distance from the eye to the far plane of the camera",
            .defaultValue = 1'000'000.0F,
            .minValue = std::numeric_limits<float>::epsilon(),
        },
        [this](auto farValue) {
            if (farValue <= m_near.getValue())
            {
                m_near.setValue(std::nextafter(farValue, std::numeric_limits<float>::min()));
            }
        },
    };
    Property<glm::vec3> m_position{{
        .name = "Position",
        .description = "Camera position",
        .defaultValue = glm::vec3{0.0F, 0.0F, 0.0F},
    }};
    Property<glm::quat> m_orientation{{
        .name = "Orientation",
        .description = "Camera orientation",
        .defaultValue = glm::quat{1.0F, 0.0F, 0.0F, 0.0F},
    }};
    PropertyGroup m_properties{
        {
            .name = "Camera",
            .description = "Camera Properties",
        },
        {
            m_fovY.getAccessor(),
            m_near.getAccessor(),
            m_far.getAccessor(),
            m_position.getAccessor(),
            m_orientation.getAccessor(),
        },
    };
};

}  // namespace

auto im3e::createCamera() -> std::shared_ptr<ICamera>
{
    return std::make_shared<Camera>();
}

auto im3e::calculatePerspectiveProjection(const ICamera& camera, float aspectRatio) -> glm::mat4
{
    const auto near = camera.getNear();
    const auto far = camera.getFar();
    throwIfFalse<std::invalid_argument>(
        near < far, "Cannot calculate perspective projection: camera near is greater or equal to far");
    throwIfFalse<std::invalid_argument>(
        aspectRatio > 0.0F, "Cannot calculate perspective projection: aspect ratio must be greater than zero");

    // GLM produces perspective projection going from 0 (near) to 1 (far). We instead use reversed-z i.e. from 1 (near)
    // to 0 (far) (see math_conventions.md for more detail). To obtain this reversed depth, we swap near and far:
    auto matrix = glm::perspective(camera.getFovY(), aspectRatio, far, near);
    // GLM builds OpenGL's clip space, where y points up. Flipping y gives Vulkan's, which is the project's convention
    // (see "Projection matrices" in docs/standards/math_conventions.md).
    matrix[1][1] *= -1.0F;
    return matrix;
}

auto im3e::createCameraRayFromNdc(const ICamera& camera, float aspectRatio, const glm::vec2& ndcPoint) -> Ray
{
    const auto inverseProjection = glm::inverse(calculatePerspectiveProjection(camera, aspectRatio));
    const auto viewRay = createRayFromNdc(inverseProjection, ndcPoint);
    return Ray{
        // The view ray starts on the near plane. In a perspective projection it goes through the camera's position, so
        // the ray can start there with the same direction:
        .origin = camera.getPosition(),
        .direction = camera.getOrientation() * viewRay.direction,
    };
}

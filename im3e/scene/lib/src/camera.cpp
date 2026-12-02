#include <im3e/scene/camera.h>

#include <im3e/property/property.h>
#include <im3e/property/property_group.h>
#include <im3e/utils/math_utils.h>

#include <limits>
#include <numbers>

using namespace im3e;

namespace {

class Camera : public ICamera
{
public:
    Camera() = default;

    void setFovY(float fovY) override { m_fovY.setValue(fovY); }
    void setNear(float nearDistance) override { m_near.setValue(nearDistance); }
    void setFar(float farDistance) override { m_far.setValue(farDistance); }

    auto getFovY() const -> float override { return m_fovY.getValue(); }
    auto getNear() const -> float override { return m_near.getValue(); }
    auto getFar() const -> float override { return m_far.getValue(); }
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
    Property<float> m_near{{
        .name = "Near",
        .description = "Distance from the eye to the near plane of the camera",
        .defaultValue = 0.1F,
        .minValue = std::numeric_limits<float>::epsilon(),
    }};
    Property<float> m_far{{
        .name = "Far",
        .description = "Distance from the eye to the far plane of the camera",
        .defaultValue = 10'000.0F,
        .minValue = std::numeric_limits<float>::epsilon(),
    }};
    PropertyGroup m_properties{
        {
            .name = "Camera Properties",
            .description = "Group of properties of a camera",
        },
        {
            m_fovY.getAccessor(),
            m_near.getAccessor(),
            m_far.getAccessor(),
        },
    };
};

}  // namespace

auto im3e::createCamera() -> std::shared_ptr<ICamera>
{
    return std::make_shared<Camera>();
}

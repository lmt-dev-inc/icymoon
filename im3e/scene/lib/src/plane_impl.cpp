#include "plane_impl.h"

#include <im3e/property/property.h>
#include <im3e/property/property_group.h>
#include <im3e/utils/core/throw_utils.h>
#include <im3e/utils/transform.h>

#include <glm/gtc/quaternion.hpp>
#include <glm/gtx/transform.hpp>

#include <stdexcept>
#include <string>
#include <string_view>

using namespace im3e;

namespace {

constexpr auto ReferenceNormal = glm::vec3{0.0F, 1.0F, 0.0F};
constexpr auto ReferenceTangent = glm::vec3{1.0F, 0.0F, 0.0F};

class Plane : public IPlane
{
public:
    Plane(std::string_view name)
      : m_name(name)
      , m_properties{
            {
                .name = m_name,
                .description = "3D Plane Properties",
            },
            {
                m_position.getAccessor(),
                m_size.getAccessor(),
                m_orientation.getAccessor(),
                m_color.getAccessor(),
            },
        }
    {
    }

    void setPosition(const glm::vec3& position) override { m_position.setValue(position); }
    void setSize(const glm::vec2& size) override { m_size.setValue(size); }
    void setNormal(const glm::vec3& normal, const glm::vec3& tangent) override
    {
        throwIfFalse<std::invalid_argument>(glm::dot(normal, normal) > 0.0F,
                                            "Cannot set plane normal: normal must not be zero");
        const auto yAxis = glm::normalize(normal);

        // Keep only the component of the tangent orthogonal to the normal (Gram-Schmidt)
        const auto tangentInPlane = tangent - glm::dot(tangent, yAxis) * yAxis;
        constexpr float Tolerance = 1.0e-6F;
        throwIfFalse<std::invalid_argument>(
            glm::length(tangentInPlane) > Tolerance * glm::length(tangent),
            "Cannot set plane normal: tangent must be non-zero and not parallel to the normal");
        const auto xAxis = glm::normalize(tangentInPlane);
        const auto zAxis = glm::cross(xAxis, yAxis);

        // The columns of the rotation matrix are the local axes expressed in world space
        m_orientation.setValue(glm::normalize(glm::quat_cast(glm::mat3{xAxis, yAxis, zAxis})));
    }
    void setColor(const Color& color) override { m_color.setValue(color); }

    auto getPosition() const -> glm::vec3 override { return m_position.getValue(); }
    auto getSize() const -> glm::vec2 override { return m_size.getValue(); }
    auto getNormal() const -> glm::vec3 override { return m_orientation.getValue() * ReferenceNormal; }
    auto getTangent() const -> glm::vec3 override { return m_orientation.getValue() * ReferenceTangent; }
    auto getColor() const -> Color override { return m_color.getValue(); }
    auto getTransformMatrix() const -> glm::mat4 override
    {
        const auto& size = m_size.getValue();
        return glm::translate(m_position.getValue()) * glm::mat4_cast(m_orientation.getValue()) *
               glm::scale(glm::vec3{size[0], 1.0F, size[1]});
    }
    auto getProperties() -> std::weak_ptr<IPropertyGroupAccessor> override { return m_properties.getAccessor(); }
    auto getProperties() const -> std::weak_ptr<const IPropertyGroupAccessor> override
    {
        return m_properties.getAccessor();
    }

private:
    std::string m_name;
    Property<glm::vec3> m_position{{
        .name = "Position",
        .description = "Position of the center of the plane",
    }};
    Property<glm::vec2> m_size{{
        .name = "Size",
        .description = "Width and depth of the plane",
        .defaultValue = glm::vec2{1.0F, 1.0F},
    }};
    Property<glm::quat> m_orientation{{
        .name = "Orientation",
        .description = "Orientation of the plane with identity facing along +Y",
        .defaultValue = glm::identity<glm::quat>(),
    }};
    Property<Color> m_color{{
        .name = "Color",
        .description = "Color of the plane",
        .defaultValue = Color{.r = 0.161F, .g = 0.275F, .b = 0.357F, .a = 1.0F},
    }};
    PropertyGroup m_properties;
};

}  // namespace

auto im3e::createPlane(std::string_view name) -> std::shared_ptr<IPlane>
{
    return std::make_shared<Plane>(name);
}

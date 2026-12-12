#pragma once

#include <im3e/property/property_interface.h>
#include <im3e/utils/core/color.h>

#include <glm/glm.hpp>

#include <memory>

namespace im3e {

/// @brief Rectangular plane of a scene.
/// In its local space, the plane lies in the XZ plane, centred on the origin: its normal is +Y, its tangent +X, and
/// its width and depth are along X and Z. By default, it is at the origin, 1 wide and 1 deep, and faces +Y.
class IPlane
{
public:
    IPlane() = default;
    IPlane(const IPlane&) = delete;
    IPlane(IPlane&&) = delete;
    IPlane& operator=(const IPlane&) = delete;
    IPlane& operator=(IPlane&&) = delete;
    virtual ~IPlane() = default;

    /// @brief Set the position of the centre of the plane, in world space.
    /// @param position Position of the centre of the plane.
    virtual void setPosition(const glm::vec3& position) = 0;

    /// @brief Set the size of the plane.
    /// @param size Width, along the tangent, and depth, along the cross product of the tangent and the normal.
    virtual void setSize(const glm::vec2& size) = 0;

    /// @brief Set the orientation of the plane from its normal and tangent, in world space.
    /// Neither needs to be normalized. Only the component of the tangent orthogonal to the normal is kept, so the
    /// tangent returned by getTangent() can differ from the given one.
    /// @param normal Direction the plane faces. Local +Y is rotated onto it.
    /// @param tangent Direction of the width of the plane. Local +X is rotated onto its projection on the plane.
    /// @throws std::invalid_argument if the normal is zero.
    /// @throws std::invalid_argument if the tangent is zero or parallel to the normal.
    virtual void setNormal(const glm::vec3& normal, const glm::vec3& tangent) = 0;

    /// @brief Set the color of the plane.
    /// @param color New color to set.
    virtual void setColor(const Color& color) = 0;

    /// @brief Get the position of the centre of the plane, in world space.
    virtual auto getPosition() const -> glm::vec3 = 0;

    /// @brief Get the size of the plane: its width, along the tangent, and its depth.
    virtual auto getSize() const -> glm::vec2 = 0;

    /// @brief Get the normal of the plane, normalized, in world space.
    virtual auto getNormal() const -> glm::vec3 = 0;

    /// @brief Get the tangent of the plane, normalized and orthogonal to the normal, in world space.
    virtual auto getTangent() const -> glm::vec3 = 0;

    /// @brief Get the matrix transforming the local space of a 1 x 1 plane to world space.
    /// It scales by the size, rotates by the orientation, then translates to the position.
    virtual auto getTransformMatrix() const -> glm::mat4 = 0;

    /// @brief Get the color of the plane.
    virtual auto getColor() const -> Color = 0;

    /// @brief Get the properties of the plane: its position, size and orientation.
    /// @return Property group, named after the plane, that remains valid while the plane lives.
    virtual auto getProperties() -> std::weak_ptr<IPropertyGroupAccessor> = 0;

    /// @copydoc getProperties()
    virtual auto getProperties() const -> std::weak_ptr<const IPropertyGroupAccessor> = 0;
};

}  // namespace im3e

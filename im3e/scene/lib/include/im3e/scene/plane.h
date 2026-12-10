#pragma once

#include <im3e/property/property_interface.h>

#include <glm/glm.hpp>

#include <memory>

namespace im3e {

class IPlane
{
public:
    IPlane() = default;
    IPlane(const IPlane&) = delete;
    IPlane(IPlane&&) = delete;
    IPlane& operator=(const IPlane&) = delete;
    IPlane& operator=(IPlane&&) = delete;
    virtual ~IPlane() = default;

    virtual void setPosition(const glm::vec3& position) = 0;
    virtual void setSize(const glm::vec2& scale) = 0;
    virtual void setNormal(const glm::vec3& normal, const glm::vec3& tangent) = 0;

    virtual auto getPosition() const -> glm::vec3 = 0;
    virtual auto getSize() const -> glm::vec2 = 0;
    virtual auto getNormal() const -> glm::vec3 = 0;
    virtual auto getTangent() const -> glm::vec3 = 0;
    virtual auto getTransformMatrix() const -> glm::mat4 = 0;
    virtual auto getProperties() -> std::weak_ptr<IPropertyGroupAccessor> = 0;
    virtual auto getProperties() const -> std::weak_ptr<const IPropertyGroupAccessor> = 0;
};

}  // namespace im3e

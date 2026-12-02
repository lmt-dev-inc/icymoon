#pragma once

#include <im3e/property/property_interface.h>

#include <memory>

namespace im3e {

class ICamera
{
public:
    virtual ~ICamera() = default;

    virtual void setFovY(float fovY) = 0;
    virtual void setNear(float nearDistance) = 0;
    virtual void setFar(float farDistance) = 0;

    virtual auto getFovY() const -> float = 0;
    virtual auto getNear() const -> float = 0;
    virtual auto getFar() const -> float = 0;
    virtual auto getProperties() -> std::weak_ptr<IPropertyGroupAccessor> = 0;
    virtual auto getProperties() const -> std::weak_ptr<const IPropertyGroupAccessor> = 0;
};

auto createCamera() -> std::shared_ptr<ICamera>;

}  // namespace im3e

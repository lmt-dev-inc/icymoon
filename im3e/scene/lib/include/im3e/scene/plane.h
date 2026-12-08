#pragma once

#include <im3e/property/property_interface.h>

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

    virtual auto getProperties() -> std::weak_ptr<IPropertyGroupAccessor> = 0;
    virtual auto getProperties() const -> std::weak_ptr<const IPropertyGroupAccessor> = 0;
};

}  // namespace im3e

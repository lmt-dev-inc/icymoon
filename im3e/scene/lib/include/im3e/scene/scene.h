#pragma once

#include <im3e/property/property_interface.h>
#include <im3e/scene/plane.h>

#include <memory>
#include <string_view>
#include <vector>

namespace im3e {

class IScene
{
public:
    IScene() = default;
    IScene(const IScene&) = delete;
    IScene(IScene&&) = delete;
    IScene& operator=(const IScene&) = delete;
    IScene& operator=(IScene&&) = delete;
    virtual ~IScene() = default;

    virtual auto createPlane(std::string_view name) -> std::shared_ptr<IPlane> = 0;

    virtual auto getPlanes() const -> std::vector<std::shared_ptr<IPlane>> = 0;
    virtual auto getProperties() -> std::weak_ptr<IPropertyGroupAccessor> = 0;
    virtual auto getProperties() const -> std::weak_ptr<const IPropertyGroupAccessor> = 0;
};

auto createScene(std::string_view name) -> std::shared_ptr<IScene>;

}  // namespace im3e

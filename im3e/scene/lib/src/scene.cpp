#include <im3e/scene/scene.h>

#include "plane_impl.h"

#include <im3e/property/property_group.h>

#include <string>

using namespace im3e;

namespace {

class Scene : public IScene
{
public:
    Scene(std::string_view name)
      : m_name(name)
      , m_properties{
            {
                .name = m_name,
                .description = "Scene Properties",
            },
            {},
        }
    {
    }

    auto createPlane(std::string_view name) -> std::shared_ptr<IPlane> override
    {
        auto plane = im3e::createPlane(name);
        // Note that addChild will throw if the new plane's name is already used within the scene (assuming all scene
        // objects are added to the scene properties):
        m_properties.addChild(plane->getProperties());
        // Add the plane last as addChild above may throw:
        m_planes.emplace_back(plane);
        return plane;
    }

    auto getPlanes() const -> std::vector<std::shared_ptr<IPlane>> override { return m_planes; }
    auto getProperties() -> std::weak_ptr<IPropertyGroupAccessor> override { return m_properties.getAccessor(); }
    auto getProperties() const -> std::weak_ptr<const IPropertyGroupAccessor> override
    {
        return m_properties.getAccessor();
    }

private:
    std::string m_name;
    PropertyGroup m_properties;
    std::vector<std::shared_ptr<IPlane>> m_planes;
};

}  // namespace

auto im3e::createScene(std::string_view name) -> std::shared_ptr<IScene>
{
    return std::make_shared<Scene>(name);
}

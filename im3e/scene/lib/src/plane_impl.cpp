#include "plane_impl.h"

#include <im3e/property/property_group.h>

using namespace im3e;

namespace {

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
            {},
        }
    {
    }

    auto getProperties() -> std::weak_ptr<IPropertyGroupAccessor> override { return m_properties.getAccessor(); }
    auto getProperties() const -> std::weak_ptr<const IPropertyGroupAccessor> override
    {
        return m_properties.getAccessor();
    }

private:
    std::string m_name;
    PropertyGroup m_properties;
};

}  // namespace

auto im3e::createPlane(std::string_view name) -> std::shared_ptr<IPlane>
{
    return std::make_shared<Plane>(name);
}

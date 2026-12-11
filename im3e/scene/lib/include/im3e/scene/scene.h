#pragma once

#include <im3e/property/property_interface.h>
#include <im3e/scene/plane.h>

#include <memory>
#include <string_view>
#include <vector>

namespace im3e {

/// @brief Set of objects to render.
class IScene
{
public:
    IScene() = default;
    IScene(const IScene&) = delete;
    IScene(IScene&&) = delete;
    IScene& operator=(const IScene&) = delete;
    IScene& operator=(IScene&&) = delete;
    virtual ~IScene() = default;

    /// @brief Create a plane and add it to the scene.
    /// The scene owns the plane, and adds its properties to the properties of the scene.
    /// @param name Name of the plane, unique within the scene.
    /// @return Created plane, with its default position, size and orientation (see IPlane).
    /// @throws std::invalid_argument if the scene already has a plane with the same name.
    virtual auto createPlane(std::string_view name) -> std::shared_ptr<IPlane> = 0;

    /// @brief Get the planes of the scene, in the order they were created.
    virtual auto getPlanes() const -> std::vector<std::shared_ptr<IPlane>> = 0;

    /// @brief Get the properties of the scene, which have the properties of each plane as children.
    /// @return Property group, named after the scene, that remains valid while the scene lives.
    virtual auto getProperties() -> std::weak_ptr<IPropertyGroupAccessor> = 0;

    /// @copydoc getProperties()
    virtual auto getProperties() const -> std::weak_ptr<const IPropertyGroupAccessor> = 0;
};

/// @brief Create an empty scene.
/// @param name Name of the scene, given to its property group.
/// @return Created scene.
auto createScene(std::string_view name) -> std::shared_ptr<IScene>;

}  // namespace im3e

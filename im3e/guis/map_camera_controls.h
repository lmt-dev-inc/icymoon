#pragma once

#include <im3e/api/gui.h>
#include <im3e/property/property.h>
#include <im3e/property/property_group.h>
#include <im3e/property/property_interface.h>
#include <im3e/scene/camera.h>
#include <im3e/scene/map_camera_navigator.h>

#include <memory>

namespace im3e {

/// @brief Moves a camera over a map with the mouse, using a MapCameraNavigator.
/// @details
/// - Left drag: pans, keeping the dragged ground point under the cursor.
/// - Ctrl + left drag: orbits around the ground point the camera looks at.
/// - Wheel: moves closer to that point (forward) or farther from it (backward).
///
/// The controls only hold settings, published as properties. The pose is always read from the camera, which can
/// therefore be changed by others between events, e.g. in the GUI.
class MapCameraControls : public IGuiEventListener
{
public:
    /// @brief Creates controls for the given camera.
    /// @param camera Camera to move. Its pose is left unchanged until the first event.
    /// @throws std::invalid_argument if camera is null.
    explicit MapCameraControls(std::shared_ptr<ICamera> camera);

    void onMouseMove(const MouseMoveEvent& event) override;
    void onMouseWheel(float scrollSteps) override;

    /// @brief Returns the settings of the controls, named "Map Camera Controls": "Orbit Speed" and "Wheel Speed".
    /// @details The group lives as long as the controls.
    auto getProperties() -> std::weak_ptr<IPropertyGroupAccessor> { return m_properties.getAccessor(); }

private:
    MapCameraNavigator m_navigator;

    Property<float> m_orbitSpeed{{
        .name = "Orbit Speed",
        .description =
            "Speed of the rotation around the target. At 1, dragging across the full width of the view turns the "
            "camera by 360 degrees, and dragging across its full height tilts it by 180 degrees",
        .defaultValue = 1.0F,
        .minValue = 0.1F,
        .maxValue = 5.0F,
    }};
    Property<float> m_wheelSpeed{{
        .name = "Wheel Speed",
        .description = "Part of the distance to the target covered by one step of the mouse wheel",
        .defaultValue = 0.1F,
        .minValue = 0.01F,
        .maxValue = 0.5F,
    }};
    PropertyGroup m_properties{
        {
            .name = "Map Camera Controls",
            .description = "Settings of the mouse controls that move the camera over the map",
        },
        {
            m_orbitSpeed.getAccessor(),
            m_wheelSpeed.getAccessor(),
        },
    };
};

}  // namespace im3e

#include <im3e/guis/map_camera_controls.h>

#include <im3e/utils/math_utils.h>

#include <cmath>
#include <utility>

using namespace im3e;

namespace {

// NDC spans 2 units per axis, so an offset of 2 is a drag across the full view:
constexpr float NdcSize = 2.0F;
constexpr float HeadingPerNdc = 360.0_fdeg / NdcSize;
constexpr float TiltPerNdc = 180.0_fdeg / NdcSize;

}  // namespace

MapCameraControls::MapCameraControls(std::shared_ptr<ICamera> camera)
  : m_navigator(std::move(camera))
{
}

void MapCameraControls::onMouseMove(const MouseMoveEvent& event)
{
    if (!event.mouseButtons.has(MouseButton::Left))
    {
        return;
    }

    if (event.keyModifiers.has(KeyModifier::Ctrl))
    {
        // The scene follows the mouse: the camera turns the opposite way
        const auto speed = m_orbitSpeed.getValue();
        m_navigator.orbit(-HeadingPerNdc * speed * event.ndcOffset.x, -TiltPerNdc * speed * event.ndcOffset.y);
    }
    else
    {
        const auto aspectRatio = static_cast<float>(event.viewportSize.x) / static_cast<float>(event.viewportSize.y);
        m_navigator.pan(aspectRatio, event.ndcPrevPosition, event.ndcCurrPosition);
    }
}

void MapCameraControls::onMouseWheel(float scrollSteps)
{
    // With a power, scrolling back by the same number of steps returns to the initial distance:
    m_navigator.scaleDistance(std::pow(1.0F - m_wheelSpeed.getValue(), scrollSteps));
}

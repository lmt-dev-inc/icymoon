#include <im3e/guis/map_camera_controls.h>

#include <im3e/api/gui.h>
#include <im3e/property/property_interface.h>
#include <im3e/scene/mock_camera.h>
#include <im3e/test_utils/glm.h>
#include <im3e/test_utils/test_utils.h>
#include <im3e/utils/math_utils.h>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include <memory>
#include <stdexcept>
#include <string_view>

using namespace im3e;

namespace {

using MouseMoveEvent = IGuiEventListener::MouseMoveEvent;

constexpr float Tolerance = 1.0e-4F;

void setFloatProperty(MapCameraControls& controls, std::string_view name, float value)
{
    const auto group = controls.getProperties().lock();
    ASSERT_THAT(group, NotNull());
    for (const auto& child : group->getChildren())
    {
        const auto property = std::dynamic_pointer_cast<IPropertyAccessor>(child.lock());
        if (property && property->getName() == name)
        {
            property->setAnyValue(value);
            return;
        }
    }
    FAIL() << "Property not found: " << name;
}

/// The camera is at a height of 10 and looks straight down, with north (-Z) at the top of the view. Its target is
/// therefore the origin, at a distance of 10. The strict mock fails on any unexpected change of the camera.
struct MapCameraControlsTest : public Test
{
    MapCameraControlsTest()
    {
        const auto orientation = glm::angleAxis(-90.0_fdeg, glm::vec3{1.0F, 0.0F, 0.0F});
        EXPECT_CALL(*m_camera, getFovY()).WillRepeatedly(Return(90.0_fdeg));
        EXPECT_CALL(*m_camera, getNear()).WillRepeatedly(Return(0.1F));
        EXPECT_CALL(*m_camera, getFar()).WillRepeatedly(Return(1'000'000.0F));
        EXPECT_CALL(*m_camera, getPosition()).WillRepeatedly(Return(glm::vec3{0.0F, 10.0F, 0.0F}));
        EXPECT_CALL(*m_camera, getOrientation()).WillRepeatedly(Return(orientation));
    }

    void expectSetPosition(const glm::vec3& position)
    {
        EXPECT_CALL(*m_camera, setPosition(FloatNear(position, Tolerance)));
    }

    /// Expects the camera to face east (+X), tilted by 45 degrees, at the same distance from its target.
    void expectOrbitToEast()
    {
        const auto length = glm::sqrt(0.5F);
        expectSetPosition(glm::vec3{-10.0F * length, 10.0F * length, 0.0F});
        EXPECT_CALL(*m_camera, setDirection(FloatNear(glm::vec3{length, -length, 0.0F}, Tolerance),
                                            FloatNear(glm::vec3{length, length, 0.0F}, Tolerance)));
    }

    std::shared_ptr<StrictMock<MockCamera>> m_camera = std::make_shared<StrictMock<MockCamera>>();
    MapCameraControls m_controls{m_camera};
};

}  // namespace

TEST_F(MapCameraControlsTest, constructor_withNullCamera)
{
    EXPECT_THROW(MapCameraControls controls(nullptr), std::invalid_argument);
}

TEST_F(MapCameraControlsTest, onMouseMove_leftDragPans)
{
    // From a height of 10 and with a 90 degrees field of view, the view covers 20 units of ground vertically and 40
    // horizontally, as it is twice as wide as high:
    expectSetPosition(glm::vec3{-10.0F, 10.0F, -5.0F});
    m_controls.onMouseMove(MouseMoveEvent{
        .ndcPrevPosition = glm::vec2{0.0F, 0.0F},
        .ndcCurrPosition = glm::vec2{0.5F, 0.5F},
        .ndcOffset = glm::vec2{0.5F, 0.5F},
        .viewportSize = glm::uvec2{200U, 100U},
        .mouseButtons = MouseButton::Left,
    });
}

TEST_F(MapCameraControlsTest, onMouseMove_ctrlLeftDragOrbits)
{
    // A quarter of the width turns by 90 degrees, and a quarter of the height tilts by 45 degrees:
    expectOrbitToEast();
    m_controls.onMouseMove(MouseMoveEvent{
        .ndcPrevPosition = glm::vec2{0.0F, 0.0F},
        .ndcCurrPosition = glm::vec2{0.5F, -0.5F},
        .ndcOffset = glm::vec2{0.5F, -0.5F},
        .viewportSize = glm::uvec2{200U, 100U},
        .mouseButtons = MouseButton::Left,
        .keyModifiers = KeyModifier::Ctrl,
    });
}

TEST_F(MapCameraControlsTest, onMouseMove_usesOrbitSpeed)
{
    setFloatProperty(m_controls, "Orbit Speed", 0.5F);

    // At half the speed, the same rotation takes twice the distance:
    expectOrbitToEast();
    m_controls.onMouseMove(MouseMoveEvent{
        .ndcPrevPosition = glm::vec2{0.0F, 0.0F},
        .ndcCurrPosition = glm::vec2{1.0F, -1.0F},
        .ndcOffset = glm::vec2{1.0F, -1.0F},
        .viewportSize = glm::uvec2{200U, 100U},
        .mouseButtons = MouseButton::Left,
        .keyModifiers = KeyModifier::Ctrl,
    });
}

TEST_F(MapCameraControlsTest, onMouseMove_withoutLeftButton)
{
    for (const auto button : {MouseButton::Middle, MouseButton::Right})
    {
        for (const auto modifiers : {KeyModifiers{}, KeyModifiers{KeyModifier::Ctrl}})
        {
            m_controls.onMouseMove(MouseMoveEvent{
                .ndcPrevPosition = glm::vec2{0.0F, 0.0F},
                .ndcCurrPosition = glm::vec2{0.5F, 0.5F},
                .ndcOffset = glm::vec2{0.5F, 0.5F},
                .viewportSize = glm::uvec2{200U, 100U},
                .mouseButtons = button,
                .keyModifiers = modifiers,
            });
        }
    }
}

TEST_F(MapCameraControlsTest, onMouseWheel)
{
    // The mock always returns the initial position, so each call starts from a distance of 10:
    const InSequence sequence;
    expectSetPosition(glm::vec3{0.0F, 9.0F, 0.0F});
    expectSetPosition(glm::vec3{0.0F, 8.1F, 0.0F});
    expectSetPosition(glm::vec3{0.0F, 10.0F / 0.9F, 0.0F});

    m_controls.onMouseWheel(1.0F);
    m_controls.onMouseWheel(2.0F);
    m_controls.onMouseWheel(-1.0F);
}

TEST_F(MapCameraControlsTest, onMouseWheel_usesWheelSpeed)
{
    setFloatProperty(m_controls, "Wheel Speed", 0.5F);

    expectSetPosition(glm::vec3{0.0F, 5.0F, 0.0F});
    m_controls.onMouseWheel(1.0F);
}

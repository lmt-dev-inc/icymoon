#include <im3e/scene/map_camera_navigator.h>

#include <im3e/scene/camera.h>
#include <im3e/test_utils/glm.h>
#include <im3e/test_utils/test_utils.h>
#include <im3e/utils/math_utils.h>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include <cmath>
#include <limits>
#include <memory>
#include <stdexcept>

using namespace im3e;

namespace {

constexpr float AspectRatio = 2.0F;
constexpr glm::vec3 Down{0.0F, -1.0F, 0.0F};
constexpr glm::vec3 North{0.0F, 0.0F, -1.0F};
constexpr glm::vec3 West{-1.0F, 0.0F, 0.0F};
constexpr glm::vec3 WorldUp{0.0F, 1.0F, 0.0F};

auto getForward(const ICamera& camera)
{
    return camera.getOrientation() * glm::vec3{0.0F, 0.0F, -1.0F};
}

auto getUp(const ICamera& camera)
{
    return camera.getOrientation() * glm::vec3{0.0F, 1.0F, 0.0F};
}

/// Direction of a camera facing north with the given tilt.
auto createNorthDirection(float tilt)
{
    return std::cos(tilt) * Down + std::sin(tilt) * North;
}

auto findGroundPoint(const ICamera& camera, const glm::vec2& ndcPoint, float groundHeight)
{
    const auto ray = createCameraRayFromNdc(camera, AspectRatio, ndcPoint);
    return ray.origin + (groundHeight - ray.origin.y) / ray.direction.y * ray.direction;
}

struct MapCameraNavigatorTest : public Test
{
    /// Places the camera so that it looks north at the target, with the given tilt.
    void lookAt(const glm::vec3& target, float distance, float tilt)
    {
        const auto direction = createNorthDirection(tilt);
        m_camera->setPosition(target - distance * direction);
        m_camera->setDirection(direction, std::cos(tilt) * North + std::sin(tilt) * WorldUp);
    }

    std::shared_ptr<ICamera> m_camera = createCamera();
};

}  // namespace

TEST_F(MapCameraNavigatorTest, constructor)
{
    constexpr glm::vec3 TestPosition{1.0F, 2.0F, 3.0F};
    m_camera->setPosition(TestPosition);

    const MapCameraNavigator navigator(m_camera);
    EXPECT_THAT(m_camera->getPosition(), FloatEq(TestPosition));
    EXPECT_THAT(m_camera->getOrientation(), FloatEq(glm::identity<glm::quat>()));
}

TEST_F(MapCameraNavigatorTest, constructor_withNullCamera)
{
    EXPECT_THROW(MapCameraNavigator navigator(nullptr), std::invalid_argument);
}

TEST_F(MapCameraNavigatorTest, constructor_withInvalidConfig)
{
    using Config = MapCameraNavigatorConfig;
    EXPECT_THROW(MapCameraNavigator(m_camera, Config{.minTilt = -1.0_fdeg}), std::invalid_argument);
    EXPECT_THROW(MapCameraNavigator(m_camera, Config{.maxTilt = 85.0_fdeg}), std::invalid_argument);
    EXPECT_THROW(MapCameraNavigator(m_camera, Config{.minTilt = 50.0_fdeg, .maxTilt = 40.0_fdeg}),
                 std::invalid_argument);
}

TEST_F(MapCameraNavigatorTest, pan)
{
    m_camera->setFovY(90.0_fdeg);
    lookAt(glm::vec3{0.0F, 0.0F, 0.0F}, 10.0F, 0.0F);

    // From a height of 10 and with a 90 degrees field of view, the view covers 20 units of ground vertically and 40
    // horizontally. Dragging the ground to the right and to the bottom moves the camera to the left (-X) and top (-Z).
    MapCameraNavigator navigator(m_camera);
    navigator.pan(AspectRatio, glm::vec2{0.0F, 0.0F}, glm::vec2{0.5F, 0.5F});
    EXPECT_THAT(m_camera->getPosition(), FloatNear(glm::vec3{-10.0F, 10.0F, -5.0F}, 1.0e-4F));
    EXPECT_THAT(getForward(*m_camera), FloatNear(Down, 1.0e-6F));
}

TEST_F(MapCameraNavigatorTest, pan_keepsGroundPointUnderCursor)
{
    constexpr float GroundHeight = 50.0F;
    constexpr glm::vec2 NdcFrom{-0.3F, 0.4F};
    constexpr glm::vec2 NdcTo{0.6F, -0.2F};
    lookAt(glm::vec3{3700.0F, GroundHeight, 4000.0F}, 500.0F, 40.0_fdeg);
    const auto prevHeight = m_camera->getPosition().y;
    const auto prevOrientation = m_camera->getOrientation();
    const auto draggedPoint = findGroundPoint(*m_camera, NdcFrom, GroundHeight);

    MapCameraNavigator navigator(m_camera, {.groundHeight = GroundHeight});
    navigator.pan(AspectRatio, NdcFrom, NdcTo);
    EXPECT_THAT(findGroundPoint(*m_camera, NdcTo, GroundHeight), FloatNear(draggedPoint, 1.0e-2F));
    EXPECT_THAT(m_camera->getPosition().y, Eq(prevHeight));
    EXPECT_THAT(m_camera->getOrientation(), FloatEq(prevOrientation));
}

TEST_F(MapCameraNavigatorTest, pan_atNearDistance)
{
    constexpr float GroundHeight = 50.0F;
    constexpr glm::vec2 NdcFrom{-0.3F, 0.2F};
    constexpr glm::vec2 NdcTo{0.6F, 0.8F};
    m_camera->setNear(1.0F);

    // At its near distance, the camera is above the ground but the near plane is partly on or below it:
    MapCameraNavigator navigator(m_camera, {.groundHeight = GroundHeight});
    for (const auto tilt : {0.0_fdeg, 45.0_fdeg})
    {
        lookAt(glm::vec3{0.0F, GroundHeight, 0.0F}, 10.0F, tilt);
        navigator.scaleDistance(0.01F);
        const auto draggedPoint = findGroundPoint(*m_camera, NdcFrom, GroundHeight);

        navigator.pan(AspectRatio, NdcFrom, NdcTo);
        EXPECT_THAT(findGroundPoint(*m_camera, NdcTo, GroundHeight), FloatNear(draggedPoint, 1.0e-4F))
            << "tilt: " << tilt;
    }
}

TEST_F(MapCameraNavigatorTest, pan_nearHorizon)
{
    constexpr float Height = 10.0F;
    constexpr glm::vec3 TestPosition{0.0F, Height, 0.0F};
    constexpr glm::vec2 NdcGround{0.0F, 0.5F};
    constexpr float MaxDistance = 10.0F * Height;
    m_camera->setPosition(TestPosition);  // looks at the horizon
    const auto groundDistance = -findGroundPoint(*m_camera, NdcGround, 0.0F).z;
    ASSERT_THAT(groundDistance, Lt(MaxDistance));

    // The ground just below the horizon is much farther than the maximum, and the sky and the horizon have no ground:
    MapCameraNavigator navigator(m_camera);
    for (const auto ndcY : {0.01F, 0.002F, 0.0F, -0.5F})
    {
        m_camera->setPosition(TestPosition);
        navigator.pan(AspectRatio, glm::vec2{0.0F, ndcY}, NdcGround);
        const auto expectedPosition = TestPosition + (MaxDistance - groundDistance) * North;
        EXPECT_THAT(m_camera->getPosition(), FloatNear(expectedPosition, 1.0e-3F)) << "NDC y: " << ndcY;
    }

    // Dragging the sky to the right moves the camera to the left:
    m_camera->setPosition(TestPosition);
    navigator.pan(AspectRatio, glm::vec2{0.0F, -0.5F}, glm::vec2{0.5F, -0.5F});
    EXPECT_THAT(m_camera->getPosition().x, Lt(-1.0F));
    EXPECT_THAT(m_camera->getPosition().y, Eq(Height));
}

TEST_F(MapCameraNavigatorTest, pan_backFromSky)
{
    constexpr glm::vec2 NdcStart{0.0F, 0.2F};
    constexpr glm::vec2 NdcSky{0.3F, -0.9F};
    constexpr glm::vec2 NdcEnd{0.6F, 0.4F};
    lookAt(glm::vec3{0.0F, 0.0F, 0.0F}, 100.0F, 70.0_fdeg);
    const auto draggedPoint = findGroundPoint(*m_camera, NdcStart, 0.0F);

    // The dragged point is under the cursor again when the cursor comes back to the ground:
    MapCameraNavigator navigator(m_camera);
    navigator.pan(AspectRatio, NdcStart, NdcSky);
    navigator.pan(AspectRatio, NdcSky, NdcEnd);
    EXPECT_THAT(findGroundPoint(*m_camera, NdcEnd, 0.0F), FloatNear(draggedPoint, 1.0e-2F));
}

TEST_F(MapCameraNavigatorTest, pan_withoutGround)
{
    constexpr glm::vec2 NdcCenter{0.0F, 0.0F};
    constexpr glm::vec2 NdcGround{0.0F, 0.5F};
    MapCameraNavigator navigator(m_camera);

    // Below the ground:
    constexpr glm::vec3 PositionBelowGround{0.0F, -10.0F, 0.0F};
    m_camera->setPosition(PositionBelowGround);
    navigator.pan(AspectRatio, NdcGround, glm::vec2{0.5F, 0.5F});
    EXPECT_THAT(m_camera->getPosition(), FloatEq(PositionBelowGround));

    // Straight up, there is no horizontal direction to find the ground in:
    constexpr glm::vec3 PositionAboveGround{0.0F, 10.0F, 0.0F};
    m_camera->setPosition(PositionAboveGround);
    m_camera->setDirection(WorldUp, North);
    navigator.pan(AspectRatio, NdcCenter, NdcGround);
    navigator.pan(AspectRatio, NdcGround, NdcCenter);
    EXPECT_THAT(m_camera->getPosition(), FloatEq(PositionAboveGround));
}

TEST_F(MapCameraNavigatorTest, pan_withZeroAspectRatio)
{
    MapCameraNavigator navigator(m_camera);
    EXPECT_THROW(navigator.pan(0.0F, glm::vec2{0.0F, 0.0F}, glm::vec2{0.5F, 0.5F}), std::invalid_argument);
}

TEST_F(MapCameraNavigatorTest, orbit_heading)
{
    constexpr glm::vec3 Target{100.0F, 0.0F, 200.0F};
    constexpr float Distance = 50.0F;
    lookAt(Target, Distance, 30.0_fdeg);

    // Turning left by 90 degrees makes a camera that faces north face west:
    MapCameraNavigator navigator(m_camera);
    navigator.orbit(90.0_fdeg, 0.0F);
    const auto expectedForward = std::cos(30.0_fdeg) * Down + std::sin(30.0_fdeg) * West;
    EXPECT_THAT(getForward(*m_camera), FloatNear(expectedForward, 1.0e-5F));
    EXPECT_THAT(m_camera->getPosition(), FloatNear(Target - Distance * expectedForward, 1.0e-3F));
}

TEST_F(MapCameraNavigatorTest, orbit_tilt)
{
    constexpr glm::vec3 Target{100.0F, 20.0F, 200.0F};
    constexpr float Distance = 50.0F;
    lookAt(Target, Distance, 30.0_fdeg);

    MapCameraNavigator navigator(m_camera, {.groundHeight = Target.y});
    navigator.orbit(0.0F, 15.0_fdeg);
    const auto expectedForward = createNorthDirection(45.0_fdeg);
    EXPECT_THAT(getForward(*m_camera), FloatNear(expectedForward, 1.0e-5F));
    EXPECT_THAT(m_camera->getPosition(), FloatNear(Target - Distance * expectedForward, 1.0e-3F));
}

TEST_F(MapCameraNavigatorTest, orbit_clampsTilt)
{
    lookAt(glm::vec3{0.0F, 0.0F, 0.0F}, 50.0F, 30.0_fdeg);

    MapCameraNavigator navigator(m_camera, {.minTilt = 10.0_fdeg, .maxTilt = 60.0_fdeg});
    navigator.orbit(0.0F, 180.0_fdeg);
    EXPECT_THAT(getForward(*m_camera), FloatNear(createNorthDirection(60.0_fdeg), 1.0e-5F));

    navigator.orbit(0.0F, -180.0_fdeg);
    EXPECT_THAT(getForward(*m_camera), FloatNear(createNorthDirection(10.0_fdeg), 1.0e-5F));
}

TEST_F(MapCameraNavigatorTest, orbit_backFromHighestMaxTilt)
{
    constexpr glm::vec3 Target{100.0F, 20.0F, 200.0F};
    constexpr auto MaxTilt = 84.0_fdeg;
    lookAt(Target, 50.0F, 30.0_fdeg);
    const auto prevPosition = m_camera->getPosition();

    // The target must still be the ground point at the highest tilt that the config allows, for the camera to come
    // back:
    MapCameraNavigator navigator(m_camera, {.groundHeight = Target.y, .maxTilt = MaxTilt});
    navigator.orbit(0.0F, 90.0_fdeg);
    EXPECT_THAT(getForward(*m_camera), FloatNear(createNorthDirection(MaxTilt), 1.0e-5F));
    navigator.orbit(0.0F, 30.0_fdeg - MaxTilt);
    EXPECT_THAT(m_camera->getPosition(), FloatNear(prevPosition, 1.0e-2F));
}

TEST_F(MapCameraNavigatorTest, orbit_lookingStraightDown)
{
    constexpr glm::vec3 TestPosition{0.0F, 50.0F, 0.0F};
    m_camera->setPosition(TestPosition);
    m_camera->setDirection(Down, West);

    // The heading comes from the up vector, and must survive going through the vertical:
    MapCameraNavigator navigator(m_camera);
    navigator.orbit(0.0F, 0.0F);
    EXPECT_THAT(m_camera->getPosition(), FloatNear(TestPosition, 1.0e-3F));
    EXPECT_THAT(getUp(*m_camera), FloatNear(West, 1.0e-5F));

    navigator.orbit(0.0F, 45.0_fdeg);
    EXPECT_THAT(getForward(*m_camera), FloatNear(glm::normalize(Down + West), 1.0e-5F));
}

TEST_F(MapCameraNavigatorTest, orbit_removesRoll)
{
    constexpr glm::vec3 Target{0.0F, 0.0F, 0.0F};
    lookAt(Target, 50.0F, 45.0_fdeg);
    const auto prevPosition = m_camera->getPosition();
    const auto expectedForward = getForward(*m_camera);
    const auto expectedUp = getUp(*m_camera);
    m_camera->setDirection(expectedForward, glm::angleAxis(30.0_fdeg, expectedForward) * expectedUp);
    ASSERT_THAT(getUp(*m_camera).x, Gt(0.1F));

    MapCameraNavigator navigator(m_camera);
    navigator.orbit(0.0F, 0.0F);
    EXPECT_THAT(m_camera->getPosition(), FloatNear(prevPosition, 1.0e-3F));
    EXPECT_THAT(getForward(*m_camera), FloatNear(expectedForward, 1.0e-5F));
    EXPECT_THAT(getUp(*m_camera), FloatNear(expectedUp, 1.0e-5F));
}

TEST_F(MapCameraNavigatorTest, orbit_withoutGround)
{
    constexpr glm::vec3 TestPosition{0.0F, 10.0F, 0.0F};
    constexpr float ExpectedDistance = 10.0F * TestPosition.y;
    constexpr auto ExpectedTarget = TestPosition + ExpectedDistance * North;
    m_camera->setPosition(TestPosition);  // looks at the horizon

    // The tilt of 90 degrees is clamped to the maximum:
    MapCameraNavigator navigator(m_camera, {.maxTilt = 60.0_fdeg});
    navigator.orbit(0.0F, 0.0F);
    const auto expectedForward = createNorthDirection(60.0_fdeg);
    EXPECT_THAT(getForward(*m_camera), FloatNear(expectedForward, 1.0e-5F));
    EXPECT_THAT(m_camera->getPosition(), FloatNear(ExpectedTarget - ExpectedDistance * expectedForward, 1.0e-3F));
}

TEST_F(MapCameraNavigatorTest, orbit_atGroundLevel)
{
    // The default camera is at height 0 and looks at the horizon. It turns in place:
    MapCameraNavigator navigator(m_camera, {.maxTilt = 60.0_fdeg});
    navigator.orbit(90.0_fdeg, 0.0F);
    const auto expectedForward = std::cos(60.0_fdeg) * Down + std::sin(60.0_fdeg) * West;
    EXPECT_THAT(getForward(*m_camera), FloatNear(expectedForward, 1.0e-5F));
    EXPECT_THAT(m_camera->getPosition(), FloatNear(glm::vec3{0.0F, 0.0F, 0.0F}, 1.0e-6F));
}

TEST_F(MapCameraNavigatorTest, scaleDistance)
{
    constexpr glm::vec3 Target{100.0F, 20.0F, 200.0F};
    lookAt(Target, 50.0F, 30.0_fdeg);
    const auto prevOrientation = m_camera->getOrientation();
    const auto forward = getForward(*m_camera);

    MapCameraNavigator navigator(m_camera, {.groundHeight = Target.y});
    navigator.scaleDistance(0.5F);
    EXPECT_THAT(m_camera->getPosition(), FloatNear(Target - 25.0F * forward, 1.0e-3F));

    navigator.scaleDistance(4.0F);
    EXPECT_THAT(m_camera->getPosition(), FloatNear(Target - 100.0F * forward, 1.0e-3F));
    EXPECT_THAT(m_camera->getOrientation(), FloatEq(prevOrientation));
}

TEST_F(MapCameraNavigatorTest, scaleDistance_withFarTarget)
{
    constexpr glm::vec3 TestPosition{0.0F, 10.0F, 0.0F};
    constexpr float ExpectedDistance = 10.0F * TestPosition.y;
    MapCameraNavigator navigator(m_camera);

    // The ground is more than 500 units away in this direction, but the target is at 10 times the height:
    const auto direction = createNorthDirection(89.0_fdeg);
    m_camera->setPosition(TestPosition);
    m_camera->setDirection(direction, WorldUp);
    navigator.scaleDistance(0.5F);
    EXPECT_THAT(m_camera->getPosition(), FloatNear(TestPosition + 0.5F * ExpectedDistance * direction, 1.0e-3F));

    // Looking up, the camera doesn't meet the ground:
    m_camera->setPosition(TestPosition);
    m_camera->setDirection(WorldUp, North);
    navigator.scaleDistance(0.5F);
    EXPECT_THAT(m_camera->getPosition(), FloatNear(TestPosition + 0.5F * ExpectedDistance * WorldUp, 1.0e-3F));
}

TEST_F(MapCameraNavigatorTest, scaleDistance_atGroundLevel)
{
    // The camera is its own target, so it moves back to its near distance. It would be stuck otherwise:
    MapCameraNavigator navigator(m_camera);
    navigator.scaleDistance(2.0F);
    EXPECT_THAT(m_camera->getPosition(), FloatNear(-m_camera->getNear() * North, 1.0e-6F));
}

TEST_F(MapCameraNavigatorTest, scaleDistance_staysAtNearDistance)
{
    constexpr float GroundHeight = 500.0F;
    lookAt(glm::vec3{0.0F, GroundHeight, 0.0F}, 10.0F, 0.0F);
    m_camera->setNear(1.0F);

    MapCameraNavigator navigator(m_camera, {.groundHeight = GroundHeight});
    for (int i = 0; i < 100; ++i)
    {
        navigator.scaleDistance(0.5F);
    }
    EXPECT_THAT(m_camera->getPosition().y, FloatEq(GroundHeight + 1.0F));

    // The camera can still move away:
    navigator.scaleDistance(10.0F);
    EXPECT_THAT(m_camera->getPosition().y, FloatEq(GroundHeight + 10.0F));
}

TEST_F(MapCameraNavigatorTest, scaleDistance_closerThanNearDistance)
{
    // The default camera is at ground level, so its distance is 0:
    MapCameraNavigator navigator(m_camera);
    navigator.scaleDistance(0.5F);
    EXPECT_THAT(m_camera->getPosition(), FloatNear(glm::vec3{0.0F, 0.0F, 0.0F}, 1.0e-6F));

    // Moving closer never moves the camera backwards:
    lookAt(glm::vec3{0.0F, 0.0F, 0.0F}, 0.5F, 0.0F);
    m_camera->setNear(1.0F);
    navigator.scaleDistance(0.9F);
    EXPECT_THAT(m_camera->getPosition().y, FloatEq(0.5F));
    navigator.scaleDistance(1.0F);
    EXPECT_THAT(m_camera->getPosition().y, FloatEq(0.5F));

    // Moving away brings it back to the near distance:
    navigator.scaleDistance(1.1F);
    EXPECT_THAT(m_camera->getPosition().y, FloatEq(1.0F));
}

TEST_F(MapCameraNavigatorTest, scaleDistance_staysAtHalfFarDistance)
{
    constexpr glm::vec3 Target{100.0F, 20.0F, 200.0F};
    constexpr float Far = 1000.0F;
    lookAt(Target, 10.0F, 30.0_fdeg);
    m_camera->setFar(Far);
    const auto forward = getForward(*m_camera);

    // Without a limit, the position would overflow after this many steps:
    MapCameraNavigator navigator(m_camera, {.groundHeight = Target.y});
    for (auto i = 0U; i < 200U; ++i)
    {
        navigator.scaleDistance(2.0F);
    }
    EXPECT_THAT(m_camera->getPosition(), FloatNear(Target - 0.5F * Far * forward, 1.0e-1F));

    // The camera can still move closer:
    navigator.scaleDistance(0.5F);
    EXPECT_THAT(m_camera->getPosition(), FloatNear(Target - 0.25F * Far * forward, 1.0e-1F));
}

TEST_F(MapCameraNavigatorTest, scaleDistance_fartherThanHalfFarDistance)
{
    lookAt(glm::vec3{0.0F, 0.0F, 0.0F}, 800.0F, 0.0F);
    m_camera->setFar(1000.0F);

    // Moving farther never moves the camera closer:
    MapCameraNavigator navigator(m_camera);
    navigator.scaleDistance(2.0F);
    EXPECT_THAT(m_camera->getPosition().y, FloatEq(800.0F));

    // Moving closer doesn't jump to the limit:
    navigator.scaleDistance(0.9F);
    EXPECT_THAT(m_camera->getPosition().y, FloatEq(720.0F));
}

TEST_F(MapCameraNavigatorTest, scaleDistance_withNearGreaterThanHalfFarDistance)
{
    lookAt(glm::vec3{0.0F, 0.0F, 0.0F}, 10.0F, 0.0F);
    m_camera->setFar(1000.0F);
    m_camera->setNear(800.0F);

    MapCameraNavigator navigator(m_camera);

    // Because the camera is currently closer (distance = 10) then the near distance (near = 800), scaling up the
    // distance automatically snaps the camera to near distance i.e. distance = 800, even though half far distance is
    // lower at 500:
    navigator.scaleDistance(2.0F);
    EXPECT_THAT(m_camera->getPosition().y, FloatEq(800.0F));

    // It then stays there, as it's already beyond half the far distance:
    navigator.scaleDistance(2.0F);
    EXPECT_THAT(m_camera->getPosition().y, FloatEq(800.0F));

    // Moving closer doesn't go back to half the far distance, as the camera is already at its near distance:
    navigator.scaleDistance(0.5F);
    EXPECT_THAT(m_camera->getPosition().y, FloatEq(800.0F));
}

TEST_F(MapCameraNavigatorTest, scaleDistance_lookingAboveHorizon)
{
    constexpr float GroundHeight = 50.0F;
    constexpr float Near = 1.0F;
    constexpr glm::vec3 TestPosition{0.0F, GroundHeight + 10.0F, 0.0F};
    m_camera->setNear(Near);

    // Moving away moves the camera down along its view direction. It stops above the ground:
    MapCameraNavigator navigator(m_camera, {.groundHeight = GroundHeight});
    for (const auto tilt : {120.0_fdeg, 180.0_fdeg})
    {
        const auto direction = createNorthDirection(tilt);
        const auto expectedPosition = TestPosition - (10.0F - Near) / direction.y * direction;
        m_camera->setPosition(TestPosition);
        m_camera->setDirection(direction, std::cos(tilt) * North + std::sin(tilt) * WorldUp);

        navigator.scaleDistance(2.0F);
        EXPECT_THAT(m_camera->getPosition(), FloatNear(expectedPosition, 1.0e-3F)) << "tilt: " << tilt;
        navigator.scaleDistance(2.0F);
        EXPECT_THAT(m_camera->getPosition(), FloatNear(expectedPosition, 1.0e-3F)) << "tilt: " << tilt;
    }

    // A small step doesn't reach the ground, so it isn't limited:
    m_camera->setPosition(TestPosition);
    navigator.scaleDistance(1.05F);
    EXPECT_THAT(m_camera->getPosition().y, FloatNear(TestPosition.y - 5.0F, 1.0e-3F));

    // A camera that is already lower than the limit stays in place:
    constexpr glm::vec3 LowPosition{0.0F, GroundHeight + 0.5F * Near, 0.0F};
    m_camera->setPosition(LowPosition);
    navigator.scaleDistance(2.0F);
    EXPECT_THAT(m_camera->getPosition(), FloatNear(LowPosition, 1.0e-4F));
}

TEST_F(MapCameraNavigatorTest, scaleDistance_withInvalidFactor)
{
    MapCameraNavigator navigator(m_camera);
    EXPECT_THROW(navigator.scaleDistance(0.0F), std::invalid_argument);
    EXPECT_THROW(navigator.scaleDistance(-0.1F), std::invalid_argument);
    EXPECT_THROW(navigator.scaleDistance(std::numeric_limits<float>::quiet_NaN()), std::invalid_argument);
}

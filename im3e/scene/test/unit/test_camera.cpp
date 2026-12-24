#include <im3e/scene/camera.h>

#include <im3e/scene/mock_camera.h>
#include <im3e/test_utils/glm.h>
#include <im3e/test_utils/test_utils.h>
#include <im3e/utils/math_utils.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <cmath>
#include <limits>
#include <utility>

using namespace im3e;

TEST(CameraTest, constructor)
{
    auto camera = createCamera();
    EXPECT_THAT(camera->getFovY(), FloatEq(60.0_fdeg));
    EXPECT_THAT(camera->getNear(), FloatEq(0.1F));
    EXPECT_THAT(camera->getFar(), FloatEq(1'000'000.0F));
    EXPECT_THAT(camera->getPosition(), FloatEq(glm::vec3{0.0F, 0.0F, 0.0F}));
    EXPECT_THAT(camera->getOrientation(), FloatEq(glm::identity<glm::quat>()));
    EXPECT_THAT(camera->getViewMatrix(), glm::identity<glm::mat4>());
    EXPECT_THAT(camera->getProperties().lock(), NotNull());
    EXPECT_THAT(std::as_const(*camera).getProperties().lock(), NotNull());
}

TEST(CameraTest, setFovY)
{
    auto camera = createCamera();
    camera->setFovY(45.0_fdeg);
    EXPECT_THAT(camera->getFovY(), FloatEq(45.0_fdeg));
}

TEST(CameraTest, setFovY_lessThanMin)
{
    auto camera = createCamera();
    camera->setFovY(0.0_fdeg);
    EXPECT_THAT(camera->getFovY(), FloatEq(1.0_fdeg));
}

TEST(CameraTest, setFovY_greaterThanMax)
{
    auto camera = createCamera();
    camera->setFovY(180.0_fdeg);
    EXPECT_THAT(camera->getFovY(), FloatEq(179.0_fdeg));
}

TEST(CameraTest, setNear)
{
    auto camera = createCamera();
    camera->setNear(100.0F);
    EXPECT_THAT(camera->getNear(), FloatEq(100.0F));
}

TEST(CameraTest, setNear_lessThanMin)
{
    auto camera = createCamera();
    camera->setNear(0.0F);
    EXPECT_THAT(camera->getNear(), FloatEq(std::numeric_limits<float>::epsilon()));
}

TEST(CameraTest, setNear_greaterThanFar)
{
    auto camera = createCamera();
    camera->setNear(1.0F);
    camera->setFar(1000.0F);
    EXPECT_THAT(camera->getNear(), FloatEq(1.0F));
    EXPECT_THAT(camera->getFar(), FloatEq(1000.0F));

    camera->setNear(2000.0F);
    EXPECT_THAT(camera->getNear(), FloatEq(2000.0F));
    EXPECT_THAT(camera->getFar(), Gt(2000.0F));
}

TEST(CameraTest, setFar)
{
    auto camera = createCamera();
    camera->setFar(1'000.0F);
    EXPECT_THAT(camera->getFar(), FloatEq(1'000.0F));
}

TEST(CameraTest, setFar_lessThanMin)
{
    auto camera = createCamera();
    camera->setFar(0.0F);
    EXPECT_THAT(camera->getFar(), FloatEq(std::numeric_limits<float>::epsilon()));
}

TEST(CameraTest, setFar_lessThanNear)
{
    auto camera = createCamera();
    camera->setNear(20.0F);
    camera->setFar(50.0F);
    EXPECT_THAT(camera->getNear(), FloatEq(20.0F));
    EXPECT_THAT(camera->getFar(), FloatEq(50.0F));

    camera->setFar(10.0F);
    EXPECT_THAT(camera->getNear(), Lt(10.0F));
    EXPECT_THAT(camera->getFar(), FloatEq(10.0F));
}

TEST(CameraTest, setPosition)
{
    constexpr glm::vec3 TestPosition{1.0F, 2.0F, 3.0F};

    auto camera = createCamera();
    camera->setPosition(TestPosition);
    EXPECT_THAT(camera->getPosition(), FloatEq(TestPosition));
}

TEST(CameraTest, setDirection)
{
    constexpr glm::vec3 TestDirection{0.0F, 1.0F, 0.0F};
    constexpr glm::vec3 TestUp{0.0F, 0.0F, 1.0F};

    auto camera = createCamera();
    camera->setDirection(TestDirection, TestUp);
    EXPECT_THAT(camera->getOrientation(), FloatEq(glm::quatLookAtRH(TestDirection, TestUp)));
}

TEST(CameraTest, setDirection_nonNormalizedInputs)
{
    constexpr glm::vec3 TestDirection{0.0F, 0.0F, 2.0F};
    constexpr glm::vec3 TestUp{0.0F, 10.0F, 0.0F};

    auto camera = createCamera();
    camera->setDirection(TestDirection, TestUp);
    EXPECT_THAT(camera->getOrientation(),
                FloatEq(glm::quatLookAtRH(glm::normalize(TestDirection), glm::normalize(TestUp))));
}

TEST(CameraTest, setDirection_zeroDirection)
{
    auto camera = createCamera();
    EXPECT_THROW(camera->setDirection(glm::vec3{0.0F, 0.0F, 0.0F}, glm::vec3{0.0F, 1.0F, 0.0F}), std::invalid_argument);
}

TEST(CameraTest, setDirection_zeroUp)
{
    auto camera = createCamera();
    EXPECT_THROW(camera->setDirection(glm::vec3{0.0F, 0.0F, -1.0F}, glm::vec3{0.0F, 0.0F, 0.0F}),
                 std::invalid_argument);
}

TEST(CameraTest, setDirection_parallelInputs)
{
    auto camera = createCamera();
    EXPECT_THROW(camera->setDirection(glm::vec3{0.0F, 0.0F, -1.0F}, glm::vec3{0.0F, 0.0F, -1.0F}),
                 std::invalid_argument);
}

TEST(CameraTest, calculatePerspectiveProjection)
{
    constexpr auto TestAspectRatio = 1920.0F / 1080.0F;
    constexpr auto TestFovY = 90.0_fdeg;
    constexpr auto TestNear = 1.0F;
    constexpr auto TestFar = 100.0F;

    const auto camera = createCamera();
    camera->setFovY(TestFovY);
    camera->setNear(TestNear);
    camera->setFar(TestFar);

    const auto projection = calculatePerspectiveProjection(*camera, TestAspectRatio);
    auto toNdcSpace = [&projection](const glm::vec3& point) {
        const auto clipSpace = projection * glm::vec4(point, 1.0F);
        return glm::vec3{
            clipSpace.x / clipSpace.w,
            clipSpace.y / clipSpace.w,
            clipSpace.z / clipSpace.w,
        };
    };
    EXPECT_THAT(toNdcSpace(glm::vec3{0.0F, 0.0F, -TestNear}), FloatEq(glm::vec3{0.0F, 0.0F, 1.0F}));
    EXPECT_THAT(toNdcSpace(glm::vec3{0.0F, 0.0F, -TestFar}), FloatEq(glm::vec3{0.0F, 0.0F, 0.0F}));

    // We expect to pass to glm near as far and far as near so that our z is reversed (1 for near and 0 for far):
    auto expectedProjection = glm::perspective(TestFovY, TestAspectRatio, TestFar, TestNear);
    expectedProjection[1][1] *= -1.0F;
    EXPECT_THAT(projection, FloatEq(expectedProjection));
}

TEST(CameraTest, calculatePerspectiveProjection_withNearGreaterThanFar)
{
    constexpr auto TestAspectRatio = 1920.0F / 1080.0F;

    auto mockCamera = NiceMock<MockCamera>();
    EXPECT_CALL(mockCamera, getNear()).WillRepeatedly(Return(100.0F));
    EXPECT_CALL(mockCamera, getFar()).WillRepeatedly(Return(1.0F));
    EXPECT_THROW([[maybe_unused]] const auto result = calculatePerspectiveProjection(mockCamera, TestAspectRatio),
                 std::invalid_argument);
}

TEST(CameraTest, createCameraRayFromNdc)
{
    constexpr auto TestAspectRatio = 1920.0F / 1080.0F;

    const auto camera = createCamera();
    const auto ray = createCameraRayFromNdc(*camera, TestAspectRatio, glm::vec2{0.0F, 0.0F});
    EXPECT_THAT(ray.origin, FloatNear(glm::vec3{0.0F, 0.0F, -camera->getNear()}, 1.0e-6F));
    EXPECT_THAT(ray.direction, FloatNear(glm::vec3{0.0F, 0.0F, -1.0F}, 1.0e-6F));
}

TEST(CameraTest, createCameraRayFromNdc_aspectRatios)
{
    constexpr glm::vec2 NdcTopRight{1.0F, -1.0F};

    const auto camera = createCamera();
    const auto tanHalfFovY = std::tan(camera->getFovY() * 0.5F);
    for (const auto aspectRatio : {0.5F, 2.0F})
    {
        // The field of view is vertical: only x depends on the aspect ratio.
        const glm::vec3 expectedDirection{tanHalfFovY * aspectRatio, tanHalfFovY, -1.0F};

        const auto ray = createCameraRayFromNdc(*camera, aspectRatio, NdcTopRight);
        EXPECT_THAT(ray.origin, FloatNear(expectedDirection * camera->getNear(), 1.0e-6F))
            << "aspect ratio " << aspectRatio;
        EXPECT_THAT(ray.direction, FloatNear(glm::normalize(expectedDirection), 1.0e-6F))
            << "aspect ratio " << aspectRatio;
    }
}

TEST(CameraTest, createCameraRayFromNdc_withPose)
{
    constexpr auto TestAspectRatio = 2.0F;
    constexpr glm::vec2 NdcTopRight{1.0F, -1.0F};
    constexpr glm::vec3 TestPosition{10.0F, 20.0F, 30.0F};
    constexpr glm::vec3 TestDirection{1.0F, 0.0F, 0.0F};
    constexpr glm::vec3 TestUp{0.0F, 1.0F, 0.0F};
    constexpr glm::vec3 ExpectedRight{0.0F, 0.0F, 1.0F};

    const auto camera = createCamera();
    camera->setFovY(90.0_fdeg);
    camera->setNear(1.0F);
    camera->setPosition(TestPosition);
    camera->setDirection(TestDirection, TestUp);

    // With a 90 degrees field of view and a near distance of 1, the top of the near plane is 1 above its center:
    const auto expectedOffset = TestDirection + TestAspectRatio * ExpectedRight + TestUp;

    const auto ray = createCameraRayFromNdc(*camera, TestAspectRatio, NdcTopRight);
    EXPECT_THAT(ray.origin, FloatNear(TestPosition + expectedOffset, 1.0e-5F));
    EXPECT_THAT(ray.direction, FloatNear(glm::normalize(expectedOffset), 1.0e-6F));
}

TEST(CameraTest, createCameraRayFromNdc_farFromWorldOrigin)
{
    constexpr auto TestAspectRatio = 2.0F;
    constexpr glm::vec2 NdcTopRight{1.0F, -1.0F};

    const auto camera = createCamera();
    const auto expectedRay = createCameraRayFromNdc(*camera, TestAspectRatio, NdcTopRight);

    // The position of the camera must not affect the precision of the direction. It would if the ray was created from
    // the inverse of the view-projection matrix (see createRayFromNdc).
    camera->setPosition(glm::vec3{3700.0F, 5000.0F, 4000.0F});
    const auto ray = createCameraRayFromNdc(*camera, TestAspectRatio, NdcTopRight);
    EXPECT_THAT(ray.direction, FloatNear(expectedRay.direction, 1.0e-6F));
}

TEST(CameraTest, createCameraRayFromNdc_nearNextToFar)
{
    constexpr auto TestAspectRatio = 2.0F;
    constexpr glm::vec2 NdcCenter{0.0F, 0.0F};
    constexpr glm::vec2 NdcTopRight{1.0F, -1.0F};

    const auto camera = createCamera();
    const auto expectedCornerRay = createCameraRayFromNdc(*camera, TestAspectRatio, NdcTopRight);

    // A near distance greater than far moves far to the next float. The direction must not depend on their gap:
    camera->setNear(2'000'000.0F);
    const auto centerRay = createCameraRayFromNdc(*camera, TestAspectRatio, NdcCenter);
    const auto cornerRay = createCameraRayFromNdc(*camera, TestAspectRatio, NdcTopRight);
    EXPECT_THAT(centerRay.direction, FloatNear(glm::vec3{0.0F, 0.0F, -1.0F}, 1.0e-6F));
    EXPECT_THAT(cornerRay.direction, FloatNear(expectedCornerRay.direction, 1.0e-6F));
}

TEST(CameraTest, createCameraRayFromNdc_withZeroAspectRatio)
{
    const auto camera = createCamera();
    EXPECT_THROW([[maybe_unused]] const auto ray = createCameraRayFromNdc(*camera, 0.0F, glm::vec2{0.0F, 0.0F}),
                 std::invalid_argument);
}

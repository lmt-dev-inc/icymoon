#include <im3e/scene/camera.h>

#include <im3e/scene/mock_camera.h>
#include <im3e/test_utils/glm.h>
#include <im3e/test_utils/test_utils.h>
#include <im3e/utils/math_utils.h>

#include <glm/gtc/matrix_transform.hpp>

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

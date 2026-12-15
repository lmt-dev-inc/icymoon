#include <im3e/render/vulkan/vulkan_render_engine.h>

#include <im3e/scene/camera.h>
#include <im3e/scene/scene.h>
#include <im3e/test_utils/pipeline_integration_test.h>

#include <array>
#include <cstdint>
#include <memory>

using namespace im3e;

namespace {

struct VulkanFramePipelineIntegrationTest : public PipelineIntegrationTest
{
    VulkanFramePipelineIntegrationTest()
      : m_engine(createVulkanRenderEngine(getDevice()))
      , m_camera(createCamera())
      , m_scene(createScene("Test Scene"))
    {
    }

    auto createPipeline() -> std::unique_ptr<IFramePipeline>
    {
        return m_engine->createFramePipeline(m_scene, m_camera);
    }

    void initializeAndRunFramePipeline()
    {
        initialize(
            PipelineIntegrationTest::Config{
                .vkOutputExtent = VkExtent2D{.width = 800U, .height = 600U},
                .vkOutputFormat = VK_FORMAT_R8G8B8A8_SRGB,
                .frameInFlightCount = 2U,
            },
            createPipeline());

        runTest();
    }

    std::unique_ptr<IVulkanRenderEngine> m_engine;
    std::shared_ptr<ICamera> m_camera;
    std::shared_ptr<IScene> m_scene;
};

}  // namespace

TEST_F(VulkanFramePipelineIntegrationTest, simplePlane_rgb8)
{
    m_camera->setPosition(glm::vec3{0.0F, 1.0F, 0.0F});
    m_camera->setDirection(glm::vec3{0.0F, -1.0F, 0.0F}, glm::vec3{0.0F, 0.0F, -1.0F});

    auto plane = m_scene->createPlane("Ground");

    initialize(
        PipelineIntegrationTest::Config{
            .vkOutputExtent = VkExtent2D{.width = 800U, .height = 600U},
            .vkOutputFormat = VK_FORMAT_R8G8B8A8_UNORM,
            .frameInFlightCount = 2U,
        },
        createPipeline());

    runTest();

    constexpr auto PlaneColor = std::to_array<uint8_t>({41U, 70U, 91U, 255U});
    constexpr auto BackgroundColor = std::to_array<uint8_t>({0U, 0U, 0U, 0U});
    constexpr auto Tolerance = 1U;  // we add a tolerance because of rounding of the triangle color (1.0, 0.5, 0.0)

    auto imageMapping = mapOutputImage();
    expectRgbaPixel(*imageMapping, {139U, 53U}, BackgroundColor, Tolerance);
    expectRgbaPixel(*imageMapping, {140U, 53U}, PlaneColor, Tolerance);
    expectRgbaPixel(*imageMapping, {659U, 67U}, PlaneColor, Tolerance);
    expectRgbaPixel(*imageMapping, {660U, 67U}, BackgroundColor, Tolerance);

    expectRgbaPixel(*imageMapping, {613U, 39U}, BackgroundColor, Tolerance);
    expectRgbaPixel(*imageMapping, {613U, 40U}, PlaneColor, Tolerance);
    expectRgbaPixel(*imageMapping, {302U, 559U}, PlaneColor, Tolerance);
    expectRgbaPixel(*imageMapping, {302U, 560U}, BackgroundColor, Tolerance);
}

TEST_F(VulkanFramePipelineIntegrationTest, simplePlane_srgb8)
{
    m_camera->setPosition(glm::vec3{0.0F, 0.0F, 2.0F});
    m_camera->setDirection(glm::vec3{0.0F, 0.0F, -1.0F}, glm::vec3{0.0F, 1.0F, 0.0F});

    auto plane = m_scene->createPlane("Plane");
    plane->setPosition(glm::vec3{0.0F, 0.0F, 0.0F});
    plane->setSize(glm::vec2{100.0F, 1.0F});
    plane->setNormal(glm::vec3{0.0F, 1.0F, 1.0F}, glm::vec3{1.0F, 0.0F, 0.0F});

    initializeAndRunFramePipeline();

    constexpr auto PlaneColor = std::to_array<uint8_t>({112U, 143U, 161U, 255U});
    constexpr auto BackgroundColor = std::to_array<uint8_t>({0U, 0U, 0U, 0U});
    constexpr auto Tolerance = 1U;  // we add a tolerance because of rounding of the triangle color (1.0, 0.5, 0.0)

    auto imageMapping = mapOutputImage();
    expectRgbaPixel(*imageMapping, {15U, 221U}, BackgroundColor, Tolerance);
    expectRgbaPixel(*imageMapping, {15U, 222U}, PlaneColor, Tolerance);
    expectRgbaPixel(*imageMapping, {775U, 411U}, PlaneColor, Tolerance);
    expectRgbaPixel(*imageMapping, {775U, 412U}, BackgroundColor, Tolerance);
    expectRgbaPixel(*imageMapping, {326U, 316U}, PlaneColor, Tolerance);
}

/// Renders a scene with intersecting planes to verify depth testing is enabled.
// TODO: restore test once depth testing ready for implementation
// TEST_F(VulkanFramePipelineIntegrationTest, depthTesting)
// {
//     m_camera->setPosition(glm::vec3{0.0F, 2.0F, 0.0F});
//     m_camera->setDirection(glm::vec3{0.0F, -1.0F, 0.0F}, glm::vec3{0.0F, 0.0F, -1.0F});

//     auto groundPlane = m_scene->createPlane("Ground");
//     groundPlane->setPosition(glm::vec3{0.0F, 0.0F, 0.0F});
//     groundPlane->setNormal(glm::vec3{0.0F, 1.0F, 0.0F}, glm::vec3{1.0F, 0.0F, 0.0F});
//     groundPlane->setSize(glm::vec2{2.0F, 2.0F});

//     initializeAndRunFramePipeline();

//     EXPECT_THAT(true, IsFalse());
// }

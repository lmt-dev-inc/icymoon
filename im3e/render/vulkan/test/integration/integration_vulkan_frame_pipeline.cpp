#include <im3e/render/vulkan/vulkan_render_engine.h>

#include <im3e/scene/camera.h>
#include <im3e/scene/scene.h>
#include <im3e/test_utils/pipeline_integration_test.h>

#include <glm/glm.hpp>

#include <memory>

using namespace im3e;

namespace {

struct VulkanFramePipelineIntegrationTest : public PipelineIntegrationTest
{
    VulkanFramePipelineIntegrationTest()
      : m_engine(createVulkanRenderEngine(getDevice(), m_config))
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

    VulkanRenderConfig m_config;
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

    constexpr glm::u8vec4 PlaneColor{41U, 70U, 91U, 255U};
    constexpr glm::u8vec4 BackgroundColor{0U, 0U, 0U, 255U};
    constexpr auto Tolerance = 1U;  // we add a tolerance because of rounding of the triangle color (1.0, 0.5, 0.0)

    auto imageMapping = mapOutputImage();
    expectRgbaPixel(*imageMapping, {139U, 53U}, BackgroundColor, Tolerance);
    expectRgbaPixel(*imageMapping, {141U, 53U}, PlaneColor, Tolerance);
    expectRgbaPixel(*imageMapping, {658U, 67U}, PlaneColor, Tolerance);
    expectRgbaPixel(*imageMapping, {660U, 67U}, BackgroundColor, Tolerance);

    expectRgbaPixel(*imageMapping, {613U, 39U}, BackgroundColor, Tolerance);
    expectRgbaPixel(*imageMapping, {613U, 41U}, PlaneColor, Tolerance);
    expectRgbaPixel(*imageMapping, {302U, 558U}, PlaneColor, Tolerance);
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

    constexpr glm::u8vec4 PlaneColor{112U, 143U, 161U, 255U};
    constexpr glm::u8vec4 BackgroundColor{0U, 0U, 0U, 255U};
    constexpr auto Tolerance = 1U;  // we add a tolerance because of rounding of the triangle color (1.0, 0.5, 0.0)

    auto imageMapping = mapOutputImage();
    expectRgbaPixel(*imageMapping, {15U, 221U}, BackgroundColor, Tolerance);
    expectRgbaPixel(*imageMapping, {15U, 222U}, PlaneColor, Tolerance);
    expectRgbaPixel(*imageMapping, {775U, 410U}, PlaneColor, Tolerance);
    expectRgbaPixel(*imageMapping, {775U, 412U}, BackgroundColor, Tolerance);
    expectRgbaPixel(*imageMapping, {326U, 316U}, PlaneColor, Tolerance);
}

/// Render a rotated plane to verify that anti-aliasing is on:
TEST_F(VulkanFramePipelineIntegrationTest, simplePlane_msaa)
{
    constexpr Color PlaneColor = Color::Blue;
    constexpr Color BackgroundColor = Color::Black;

    m_camera->setPosition(glm::vec3{0.0F, 1.0F, 0.0F});
    m_camera->setDirection(glm::vec3{0.0F, -1.0F, 0.0F}, glm::vec3{0.0F, 0.0F, -1.0F});

    auto plane = m_scene->createPlane("Ground");
    plane->setNormal(glm::vec3{0.0F, 1.0F, 0.0F}, glm::vec3{1.0F, 0.0F, 0.8F});
    plane->setColor(PlaneColor);

    initializeAndRunFramePipeline();

    auto imageMapping = mapOutputImage();
    expectRgbaPixel(*imageMapping, {191U, 143U}, BackgroundColor);
    expectRgbaPixel(*imageMapping, {192U, 143U}, glm::u8vec4{0U, 0U, 187U, 255U});
    expectRgbaPixel(*imageMapping, {193U, 143U}, PlaneColor);
    expectRgbaPixel(*imageMapping, {194U, 140U}, glm::u8vec4{0U, 0U, 137U, 255U});
    expectRgbaPixel(*imageMapping, {194U, 141U}, glm::u8vec4{0U, 0U, 225U, 255U});
}

/// Renders the scene of simplePlane_msaa without multi-sampling, to verify that the color image is blitted to the
/// output image, and that edge pixels are no longer blended.
TEST_F(VulkanFramePipelineIntegrationTest, simplePlane_noMsaa)
{
    constexpr Color PlaneColor = Color::Blue;
    constexpr Color BackgroundColor = Color::Black;

    m_engine = createVulkanRenderEngine(getDevice(), VulkanRenderConfig{.vkSampleCount = VK_SAMPLE_COUNT_1_BIT});

    m_camera->setPosition(glm::vec3{0.0F, 1.0F, 0.0F});
    m_camera->setDirection(glm::vec3{0.0F, -1.0F, 0.0F}, glm::vec3{0.0F, 0.0F, -1.0F});

    auto plane = m_scene->createPlane("Ground");
    plane->setNormal(glm::vec3{0.0F, 1.0F, 0.0F}, glm::vec3{1.0F, 0.0F, 0.8F});
    plane->setColor(PlaneColor);

    initializeAndRunFramePipeline();

    // The pixels blended by simplePlane_msaa are either the plane or the background:
    auto imageMapping = mapOutputImage();
    expectRgbaPixel(*imageMapping, {191U, 143U}, BackgroundColor);
    expectRgbaPixel(*imageMapping, {192U, 143U}, PlaneColor);
    expectRgbaPixel(*imageMapping, {193U, 143U}, PlaneColor);
    expectRgbaPixel(*imageMapping, {194U, 140U}, BackgroundColor);
    expectRgbaPixel(*imageMapping, {194U, 141U}, PlaneColor);
}

/// Renders a scene with intersecting planes to verify depth testing is enabled.
TEST_F(VulkanFramePipelineIntegrationTest, depthTesting)
{
    m_camera->setPosition(glm::vec3{0.0F, 2.0F, 0.0F});
    m_camera->setDirection(glm::vec3{0.0F, -1.0F, 0.0F}, glm::vec3{0.0F, 0.0F, -1.0F});

    // Important: the order of declaration of planes matter as it can give different results when depth testing is off:

    auto tiltedPlane1 = m_scene->createPlane("Tilted 1");
    tiltedPlane1->setColor(Color::Red);
    tiltedPlane1->setPosition(glm::vec3{-1.0F, 0.0F, 0.0F});
    tiltedPlane1->setNormal(glm::vec3{-1.0F, 1.0F, 0.0F}, glm::vec3{1.0F, 1.0F, 0.0F});

    auto ground = m_scene->createPlane("Ground");
    ground->setColor(Color::Blue);
    ground->setSize(glm::vec2{4.0F, 1.0F});

    auto tiltedPlane2 = m_scene->createPlane("Tilted 2");
    tiltedPlane2->setColor(Color::Green);
    tiltedPlane2->setPosition(glm::vec3{1.0F, 0.0F, 0.0F});
    tiltedPlane2->setNormal(glm::vec3{1.0F, 1.0F, 0.0F}, glm::vec3{1.0F, -1.0F, 0.0F});

    initializeAndRunFramePipeline();

    auto imageMapping = mapOutputImage();
    expectRgbaPixel(*imageMapping, {139U, 224U}, Color::Blue);
    expectRgbaPixel(*imageMapping, {141U, 209U}, Color::Red);
    expectRgbaPixel(*imageMapping, {195U, 173U}, Color::Red);
    expectRgbaPixel(*imageMapping, {196U, 428U}, Color::Blue);
    expectRgbaPixel(*imageMapping, {603U, 296U}, Color::Blue);
    expectRgbaPixel(*imageMapping, {604U, 351U}, Color::Green);
    expectRgbaPixel(*imageMapping, {658U, 342U}, Color::Green);
    expectRgbaPixel(*imageMapping, {660U, 364U}, Color::Blue);
}

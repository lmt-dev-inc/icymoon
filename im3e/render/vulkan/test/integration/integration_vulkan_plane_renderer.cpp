#include "vulkan_plane_renderer.h"

#include "vulkan_render_target.h"

#include <im3e/scene/camera.h>
#include <im3e/scene/scene.h>
#include <im3e/test_utils/pipeline_integration_test.h>
#include <im3e/utils/core/color.h>
#include <im3e/vulkan/command_buffer.h>
#include <im3e/vulkan/image.h>
#include <im3e/vulkan/utils.h>

#include <glm/glm.hpp>

#include <memory>

using namespace im3e;

namespace {

/// Renders the planes of a scene with the plane renderer alone, without a frame pipeline, so that the tests check the
/// output of this renderer. It records the rendering pass that a frame pipeline gives its renderers: a color
/// attachment cleared to zero, with a viewport and scissor covering it, then copies the attachment to the output image.
struct VulkanPlaneRendererIntegrationTest : public PipelineIntegrationTest
{
    static constexpr VulkanRenderTargetFormat RenderFormat{
        .vkColorFormat = VK_FORMAT_R8G8B8A8_UNORM,
        .vkDepthFormat = VK_FORMAT_D32_SFLOAT,
    };
    static constexpr VkExtent2D OutputVkExtent{.width = 800U, .height = 600U};

    VulkanPlaneRendererIntegrationTest()
      : m_renderer(createVulkanPlaneRenderer(getDevice(), RenderFormat))
      , m_camera(createCamera())
      , m_scene(createScene("Test Scene"))
      , m_renderTarget(createVulkanRenderTarget(getDevice(), RenderFormat, OutputVkExtent))
    {
    }

    void initializeAndRunRenderer()
    {
        initialize(
            PipelineIntegrationTest::Config{
                .vkOutputExtent = OutputVkExtent,
                .vkOutputFormat = RenderFormat.vkColorFormat,
                .frameInFlightCount = 1U,
            },
            [this](ICommandBuffer& commandBuffer, std::shared_ptr<IImage> outputImage) {
                recordRendering(commandBuffer, std::move(outputImage));
            });

        runTest();
    }

    void recordRendering(const ICommandBuffer& commandBuffer, std::shared_ptr<IImage> outputImage)
    {
        auto scopedRendering = m_renderTarget->startScopedRendering(commandBuffer, OutputVkExtent, outputImage);

        m_renderer->prepareExecution(commandBuffer,
                                     IVulkanPlaneRenderer::Context{
                                         .viewProjectionMatrix = calculateViewProjectionMatrix(),
                                     },
                                     m_scene->getPlanes());
    }

    auto calculateViewProjectionMatrix() const -> glm::mat4
    {
        const auto aspectRatio = static_cast<float>(OutputVkExtent.width) / static_cast<float>(OutputVkExtent.height);
        return calculatePerspectiveProjection(*m_camera, aspectRatio) * m_camera->getViewMatrix();
    }

    std::unique_ptr<IVulkanPlaneRenderer> m_renderer;
    std::shared_ptr<ICamera> m_camera;
    std::shared_ptr<IScene> m_scene;
    std::unique_ptr<IVulkanRenderTarget> m_renderTarget;
};

}  // namespace

/// Renders two planes side by side, each filling half of the view, to verify that each one is drawn with its own color.
TEST_F(VulkanPlaneRendererIntegrationTest, prepareExecution_colorPerPlane)
{
    // Looking down at the XZ plane, with world +X to the right of the view.
    m_camera->setPosition(glm::vec3{0.0F, 1.0F, 0.0F});
    m_camera->setDirection(glm::vec3{0.0F, -1.0F, 0.0F}, glm::vec3{0.0F, 0.0F, -1.0F});

    constexpr auto LeftColor = Color::Red;
    constexpr auto RightColor = Color{.r = 0.2F, .g = 0.4F, .b = 0.6F};

    auto leftPlane = m_scene->createPlane("Left");
    leftPlane->setPosition(glm::vec3{-2.5F, 0.0F, 0.0F});
    leftPlane->setSize(glm::vec2{5.0F, 10.0F});
    leftPlane->setColor(LeftColor);

    auto rightPlane = m_scene->createPlane("Right");
    rightPlane->setPosition(glm::vec3{2.5F, 0.0F, 0.0F});
    rightPlane->setSize(glm::vec2{5.0F, 10.0F});
    rightPlane->setColor(RightColor);

    initializeAndRunRenderer();

    auto imageMapping = mapOutputImage();
    expectRgbaPixelRegion(*imageMapping, {0U, 0U}, {390U, 600U}, LeftColor);
    expectRgbaPixelRegion(*imageMapping, {410U, 0U}, {800U, 600U}, RightColor);
}

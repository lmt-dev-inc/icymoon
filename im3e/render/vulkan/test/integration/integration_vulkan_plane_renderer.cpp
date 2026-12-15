#include "vulkan_plane_renderer.h"

#include <im3e/scene/camera.h>
#include <im3e/scene/scene.h>
#include <im3e/test_utils/pipeline_integration_test.h>
#include <im3e/utils/core/color.h>
#include <im3e/vulkan/command_buffer.h>
#include <im3e/vulkan/image.h>
#include <im3e/vulkan/utils.h>

#include <glm/glm.hpp>

#include <array>
#include <cstdint>
#include <memory>

using namespace im3e;

namespace {

/// Renders the planes of a scene with the plane renderer alone, without a frame pipeline, so that the tests check the
/// output of this renderer. It records the rendering pass that a frame pipeline gives its renderers: a color
/// attachment cleared to zero, with a viewport and scissor covering it, then copies the attachment to the output image.
struct VulkanPlaneRendererIntegrationTest : public PipelineIntegrationTest
{
    static constexpr auto ColorVkFormat = VK_FORMAT_R8G8B8A8_UNORM;
    static constexpr VkExtent2D OutputVkExtent{.width = 800U, .height = 600U};

    VulkanPlaneRendererIntegrationTest()
      : m_renderer(createVulkanPlaneRenderer(getDevice(), ColorVkFormat))
      , m_camera(createCamera())
      , m_scene(createScene("Test Scene"))
      , m_colorImage(getDevice()->getImageFactory()->createImage(ImageConfig{
            .name = "PlaneRendererTestColorImage",
            .vkExtent = OutputVkExtent,
            .vkFormat = ColorVkFormat,
            .vkUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
        }))
      , m_colorImageView(m_colorImage->createView())
    {
    }

    void initializeAndRunRenderer()
    {
        initialize(
            PipelineIntegrationTest::Config{
                .vkOutputExtent = OutputVkExtent,
                .vkOutputFormat = ColorVkFormat,
                .frameInFlightCount = 1U,
            },
            [this](ICommandBuffer& commandBuffer, std::shared_ptr<IImage> outputImage) {
                recordRendering(commandBuffer, *outputImage);
            });

        runTest();
    }

    void recordRendering(const ICommandBuffer& commandBuffer, IImage& outputImage)
    {
        {
            auto barrier = commandBuffer.startScopedBarrier("barrierBeforeRendering");
            barrier->addImageBarrier(*m_colorImage,
                                     ImageBarrierConfig{
                                         .vkDstStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                                         .vkDstAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
                                         .vkLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                                     });
        }

        const auto vkCommandBuffer = commandBuffer.getVkCommandBuffer();
        const auto& fcts = getDevice()->getFcts();
        {
            const VkRenderingAttachmentInfo vkColorAttachmentInfo{
                .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
                .imageView = m_colorImageView->getVkImageView(),
                .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
                .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
                .clearValue = VkClearValue{},
            };
            const VkRenderingInfo vkRenderingInfo{
                .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
                .renderArea = VkRect2D{.extent = OutputVkExtent},
                .layerCount = 1U,
                .colorAttachmentCount = 1U,
                .pColorAttachments = &vkColorAttachmentInfo,
            };
            fcts.vkCmdBeginRendering(vkCommandBuffer, &vkRenderingInfo);

            const VkViewport vkViewport{
                .width = static_cast<float>(OutputVkExtent.width),
                .height = static_cast<float>(OutputVkExtent.height),
                .minDepth = 0.0F,
                .maxDepth = 1.0F,
            };
            fcts.vkCmdSetViewport(vkCommandBuffer, 0U, 1U, &vkViewport);

            const VkRect2D vkScissor{.extent = OutputVkExtent};
            fcts.vkCmdSetScissor(vkCommandBuffer, 0U, 1U, &vkScissor);

            m_renderer->prepareExecution(commandBuffer,
                                         IVulkanPlaneRenderer::Context{
                                             .viewProjectionMatrix = calculateViewProjectionMatrix(),
                                         },
                                         m_scene->getPlanes());

            fcts.vkCmdEndRendering(vkCommandBuffer);
        }

        {
            auto barrier = commandBuffer.startScopedBarrier("barrierAfterRendering");
            barrier->addImageBarrier(*m_colorImage, ImageBarrierConfig{
                                                        .vkDstStageMask = VK_PIPELINE_STAGE_2_COPY_BIT,
                                                        .vkDstAccessMask = VK_ACCESS_2_TRANSFER_READ_BIT,
                                                        .vkLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                                                    });
            barrier->addImageBarrier(outputImage, ImageBarrierConfig{
                                                      .vkDstStageMask = VK_PIPELINE_STAGE_2_COPY_BIT,
                                                      .vkDstAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT,
                                                      .vkLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                                                  });
        }

        const VkImageCopy vkRegion{
            .srcSubresource = m_colorImage->getVkSubresourceLayers(),
            .dstSubresource = outputImage.getVkSubresourceLayers(),
            .extent = toVkExtent3D(OutputVkExtent),
        };
        fcts.vkCmdCopyImage(vkCommandBuffer, m_colorImage->getVkImage(), VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                            outputImage.getVkImage(), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1U, &vkRegion);
    }

    auto calculateViewProjectionMatrix() const -> glm::mat4
    {
        const auto aspectRatio = static_cast<float>(OutputVkExtent.width) / static_cast<float>(OutputVkExtent.height);
        return calculatePerspectiveProjection(*m_camera, aspectRatio) * m_camera->getViewMatrix();
    }

    std::unique_ptr<IVulkanPlaneRenderer> m_renderer;
    std::shared_ptr<ICamera> m_camera;
    std::shared_ptr<IScene> m_scene;
    std::unique_ptr<IImage> m_colorImage;
    std::unique_ptr<IImageView> m_colorImageView;
};

}  // namespace

/// Renders two planes side by side, each filling half of the view, to verify that each one is drawn with its own color.
TEST_F(VulkanPlaneRendererIntegrationTest, prepareExecution_colorPerPlane)
{
    // Looking down at the XZ plane, with world +X to the right of the view.
    m_camera->setPosition(glm::vec3{0.0F, 1.0F, 0.0F});
    m_camera->setDirection(glm::vec3{0.0F, -1.0F, 0.0F}, glm::vec3{0.0F, 0.0F, -1.0F});

    auto leftPlane = m_scene->createPlane("Left");
    leftPlane->setPosition(glm::vec3{-2.5F, 0.0F, 0.0F});
    leftPlane->setSize(glm::vec2{5.0F, 10.0F});
    leftPlane->setColor(Color::Red);

    auto rightPlane = m_scene->createPlane("Right");
    rightPlane->setPosition(glm::vec3{2.5F, 0.0F, 0.0F});
    rightPlane->setSize(glm::vec2{5.0F, 10.0F});
    rightPlane->setColor(Color{.r = 0.2F, .g = 0.4F, .b = 0.6F});

    initializeAndRunRenderer();

    constexpr auto LeftColor = std::to_array<uint8_t>({255U, 0U, 0U, 255U});
    constexpr auto RightColor = std::to_array<uint8_t>({51U, 102U, 153U, 255U});
    constexpr auto Tolerance = 1U;  // Rounding of the colors to 8 bits

    auto imageMapping = mapOutputImage();
    expectRgbaPixelRegion(*imageMapping, {0U, 0U}, {390U, 600U}, LeftColor, Tolerance);
    expectRgbaPixelRegion(*imageMapping, {410U, 0U}, {800U, 600U}, RightColor, Tolerance);
}

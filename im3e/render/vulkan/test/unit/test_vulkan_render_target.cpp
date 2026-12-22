#include "vulkan_render_target.h"

#include "vulkan_render_target_format.h"

#include <im3e/test_utils/test_utils.h>
#include <im3e/vulkan/command_buffer.h>
#include <im3e/vulkan/image.h>
#include <im3e/vulkan/mock_command_buffer.h>
#include <im3e/vulkan/mock_device.h>
#include <im3e/vulkan/mock_image.h>

#include <cstdint>
#include <memory>
#include <stdexcept>
#include <vector>

using namespace im3e;

namespace {

constexpr VulkanRenderTargetFormat RenderFormat{
    .vkColorFormat = VK_FORMAT_R8G8B8A8_UNORM,
    .vkDepthFormat = VK_FORMAT_D32_SFLOAT,
};
constexpr VulkanRenderTargetFormat MsaaRenderFormat{
    .vkColorFormat = VK_FORMAT_R8G8B8A8_UNORM,
    .vkDepthFormat = VK_FORMAT_D32_SFLOAT,
    .vkSampleCount = VK_SAMPLE_COUNT_4_BIT,
};
constexpr VkExtent2D TargetVkExtent{.width = 800U, .height = 600U};
constexpr VkExtent2D ViewportVkExtent{.width = 640U, .height = 480U};

/// A barrier added to the barrier recorder, with the image it applies to.
struct RecordedBarrier
{
    VkImage vkImage{};
    ImageBarrierConfig config;
};

struct VulkanRenderTargetTest : public Test
{
    VulkanRenderTargetTest()
    {
        ON_CALL(m_mockDevice->getMockImageFactory(), createImage(_)).WillByDefault(Invoke([this](ImageConfig config) {
            const auto isDepthBuffer = (config.vkFormat == RenderFormat.vkDepthFormat);
            auto& mockImage = isDepthBuffer ? m_mockDepthBuffer : m_mockColorImage;
            // Like a real image, the created image returns its configuration, including its sample count:
            mockImage.getMockConfig() = config;
            m_imageConfigs.emplace_back(std::move(config));
            return mockImage.createMockProxy();
        }));

        ON_CALL(m_mockColorImage, getVkImage()).WillByDefault(Return(m_mockColorVkImage));
        ON_CALL(m_mockColorImage.getMockImageView(), getVkImageView()).WillByDefault(Return(m_mockColorVkImageView));
        ON_CALL(m_mockDepthBuffer, getVkImage()).WillByDefault(Return(m_mockDepthVkImage));
        ON_CALL(m_mockDepthBuffer.getMockImageView(), getVkImageView()).WillByDefault(Return(m_mockDepthVkImageView));
        ON_CALL(m_mockOutputImage, getVkImage()).WillByDefault(Return(m_mockOutputVkImage));
        ON_CALL(m_mockOutputImage.getMockImageView(), getVkImageView()).WillByDefault(Return(m_mockOutputVkImageView));

        ON_CALL(m_mockCommandBuffer.getMockBarrierRecorder(), addImageBarrier(_, _))
            .WillByDefault(Invoke([this](IImage& image, ImageBarrierConfig config) {
                m_barriers.emplace_back(RecordedBarrier{.vkImage = image.getVkImage(), .config = config});
            }));
    }

    auto createRenderTarget(const VulkanRenderTargetFormat& format = RenderFormat)
    {
        return createVulkanRenderTarget(m_mockDevice, format, TargetVkExtent);
    }

    auto startScopedRendering(IVulkanRenderTarget& renderTarget)
    {
        return renderTarget.startScopedRendering(m_mockCommandBuffer, ViewportVkExtent,
                                                 m_mockOutputImage.createMockProxy());
    }

    std::shared_ptr<MockDevice> m_mockDevice = std::make_shared<NiceMock<MockDevice>>();
    MockVulkanDeviceFcts& m_mockFcts = m_mockDevice->getMockDeviceFcts();

    NiceMock<MockImage> m_mockColorImage;
    const VkImage m_mockColorVkImage = reinterpret_cast<VkImage>(0xc01a3e);
    const VkImageView m_mockColorVkImageView = reinterpret_cast<VkImageView>(0xc01b4f);

    NiceMock<MockImage> m_mockDepthBuffer;
    const VkImage m_mockDepthVkImage = reinterpret_cast<VkImage>(0xde93a1);
    const VkImageView m_mockDepthVkImageView = reinterpret_cast<VkImageView>(0xde94b2);

    NiceMock<MockImage> m_mockOutputImage;
    const VkImage m_mockOutputVkImage = reinterpret_cast<VkImage>(0x0a7c5d);
    const VkImageView m_mockOutputVkImageView = reinterpret_cast<VkImageView>(0x0a7d6e);

    NiceMock<MockCommandBuffer> m_mockCommandBuffer;
    const VkCommandBuffer m_mockVkCommandBuffer = m_mockCommandBuffer.getMockVkCommandBuffer();

    std::vector<ImageConfig> m_imageConfigs;
    std::vector<RecordedBarrier> m_barriers;
};

}  // namespace

TEST_F(VulkanRenderTargetTest, constructor_withoutDevice)
{
    EXPECT_THROW([[maybe_unused]] auto renderTarget = createVulkanRenderTarget(nullptr, RenderFormat, TargetVkExtent),
                 std::invalid_argument);
}

TEST_F(VulkanRenderTargetTest, constructor_withUndefinedColorFormat)
{
    const VulkanRenderTargetFormat format{.vkDepthFormat = VK_FORMAT_D32_SFLOAT};
    EXPECT_THROW([[maybe_unused]] auto renderTarget = createVulkanRenderTarget(m_mockDevice, format, TargetVkExtent),
                 std::invalid_argument);
}

TEST_F(VulkanRenderTargetTest, constructor_withUndefinedDepthFormat)
{
    const VulkanRenderTargetFormat format{.vkColorFormat = VK_FORMAT_R8G8B8A8_UNORM};
    EXPECT_THROW([[maybe_unused]] auto renderTarget = createVulkanRenderTarget(m_mockDevice, format, TargetVkExtent),
                 std::invalid_argument);
}

TEST_F(VulkanRenderTargetTest, constructor)
{
    auto renderTarget = createRenderTarget();
    ASSERT_THAT(renderTarget, NotNull());
    EXPECT_THAT(renderTarget->getFormat().vkColorFormat, Eq(RenderFormat.vkColorFormat));
    EXPECT_THAT(renderTarget->getFormat().vkDepthFormat, Eq(RenderFormat.vkDepthFormat));
    EXPECT_THAT(renderTarget->getExtent().width, Eq(TargetVkExtent.width));
    EXPECT_THAT(renderTarget->getExtent().height, Eq(TargetVkExtent.height));

    // A color image that can be copied from, and a depth buffer, both of the target's extent:
    ASSERT_THAT(m_imageConfigs.size(), Eq(2U));

    const auto& colorConfig = m_imageConfigs[0];
    EXPECT_THAT(colorConfig.vkFormat, Eq(RenderFormat.vkColorFormat));
    EXPECT_THAT(colorConfig.vkUsage,
                Eq(VkImageUsageFlags{VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT}));
    EXPECT_THAT(colorConfig.vkExtent.width, Eq(TargetVkExtent.width));
    EXPECT_THAT(colorConfig.vkExtent.height, Eq(TargetVkExtent.height));
    EXPECT_THAT(colorConfig.vkSampleCount, Eq(VK_SAMPLE_COUNT_1_BIT));

    const auto& depthConfig = m_imageConfigs[1];
    EXPECT_THAT(depthConfig.vkFormat, Eq(RenderFormat.vkDepthFormat));
    EXPECT_THAT(depthConfig.vkUsage, Eq(VkImageUsageFlags{VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT}));
    EXPECT_THAT(depthConfig.vkExtent.width, Eq(TargetVkExtent.width));
    EXPECT_THAT(depthConfig.vkExtent.height, Eq(TargetVkExtent.height));
    EXPECT_THAT(depthConfig.vkSampleCount, Eq(VK_SAMPLE_COUNT_1_BIT));
}

/// With multisampling, the color image and the depth buffer both have the format's sample count.
TEST_F(VulkanRenderTargetTest, constructor_withMultisampling)
{
    auto renderTarget = createRenderTarget(MsaaRenderFormat);
    ASSERT_THAT(renderTarget, NotNull());
    EXPECT_THAT(renderTarget->getFormat().vkSampleCount, Eq(MsaaRenderFormat.vkSampleCount));

    ASSERT_THAT(m_imageConfigs.size(), Eq(2U));
    EXPECT_THAT(m_imageConfigs[0].vkFormat, Eq(MsaaRenderFormat.vkColorFormat));
    EXPECT_THAT(m_imageConfigs[0].vkSampleCount, Eq(MsaaRenderFormat.vkSampleCount));
    EXPECT_THAT(m_imageConfigs[1].vkFormat, Eq(MsaaRenderFormat.vkDepthFormat));
    EXPECT_THAT(m_imageConfigs[1].vkSampleCount, Eq(MsaaRenderFormat.vkSampleCount));
}

/// Before rendering, the color image and the depth buffer are transitioned to their attachment layouts.
TEST_F(VulkanRenderTargetTest, startScopedRendering_barriersBeforeRendering)
{
    auto renderTarget = createRenderTarget();
    auto rendering = startScopedRendering(*renderTarget);

    ASSERT_THAT(m_barriers.size(), Eq(2U));

    const auto& colorBarrier = m_barriers[0];
    EXPECT_THAT(colorBarrier.vkImage, Eq(m_mockColorVkImage));
    EXPECT_THAT(colorBarrier.config.vkDstStageMask, Eq(VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT));
    EXPECT_THAT(colorBarrier.config.vkDstAccessMask, Eq(VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT));
    EXPECT_THAT(colorBarrier.config.vkLayout, Eq(VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL));

    const auto& depthBarrier = m_barriers[1];
    EXPECT_THAT(depthBarrier.vkImage, Eq(m_mockDepthVkImage));
    EXPECT_THAT(depthBarrier.config.vkDstStageMask,
                Eq(VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT));
    EXPECT_THAT(depthBarrier.config.vkDstAccessMask,
                Eq(VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT));
    EXPECT_THAT(depthBarrier.config.vkLayout, Eq(VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL));
}

/// Rendering clears the color image to zero and the depth buffer to the far plane, which is 0 with reversed depth.
TEST_F(VulkanRenderTargetTest, startScopedRendering_beginsRendering)
{
    auto renderTarget = createRenderTarget();

    EXPECT_CALL(m_mockFcts, vkCmdBeginRendering(m_mockVkCommandBuffer, NotNull()))
        .WillOnce(Invoke([this](Unused, const VkRenderingInfo* pRenderingInfo) {
            EXPECT_THAT(pRenderingInfo->sType, Eq(VK_STRUCTURE_TYPE_RENDERING_INFO));
            EXPECT_THAT(pRenderingInfo->renderArea.offset.x, Eq(0));
            EXPECT_THAT(pRenderingInfo->renderArea.offset.y, Eq(0));
            EXPECT_THAT(pRenderingInfo->renderArea.extent.width, Eq(ViewportVkExtent.width));
            EXPECT_THAT(pRenderingInfo->renderArea.extent.height, Eq(ViewportVkExtent.height));
            EXPECT_THAT(pRenderingInfo->layerCount, Eq(1U));

            ASSERT_THAT(pRenderingInfo->colorAttachmentCount, Eq(1U));
            ASSERT_THAT(pRenderingInfo->pColorAttachments, NotNull());
            const auto& colorAttachment = *pRenderingInfo->pColorAttachments;
            EXPECT_THAT(colorAttachment.sType, Eq(VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO));
            EXPECT_THAT(colorAttachment.imageView, Eq(m_mockColorVkImageView));
            EXPECT_THAT(colorAttachment.imageLayout, Eq(VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL));
            EXPECT_THAT(colorAttachment.loadOp, Eq(VK_ATTACHMENT_LOAD_OP_CLEAR));
            EXPECT_THAT(colorAttachment.storeOp, Eq(VK_ATTACHMENT_STORE_OP_STORE));
            EXPECT_THAT(colorAttachment.clearValue.color.float32, ElementsAre(0.0F, 0.0F, 0.0F, 1.0F));
            // Without multisampling, nothing is resolved: the color image is blitted at the end of the scope.
            EXPECT_THAT(colorAttachment.resolveMode, Eq(VK_RESOLVE_MODE_NONE));
            EXPECT_THAT(colorAttachment.resolveImageView, IsNull());

            ASSERT_THAT(pRenderingInfo->pDepthAttachment, NotNull());
            const auto& depthAttachment = *pRenderingInfo->pDepthAttachment;
            EXPECT_THAT(depthAttachment.sType, Eq(VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO));
            EXPECT_THAT(depthAttachment.imageView, Eq(m_mockDepthVkImageView));
            EXPECT_THAT(depthAttachment.imageLayout, Eq(VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL));
            EXPECT_THAT(depthAttachment.loadOp, Eq(VK_ATTACHMENT_LOAD_OP_CLEAR));
            EXPECT_THAT(depthAttachment.storeOp, Eq(VK_ATTACHMENT_STORE_OP_DONT_CARE));
            EXPECT_THAT(depthAttachment.clearValue.depthStencil.depth, FloatEq(0.0F));

            EXPECT_THAT(pRenderingInfo->pStencilAttachment, IsNull());
        }));

    auto rendering = startScopedRendering(*renderTarget);
}

TEST_F(VulkanRenderTargetTest, startScopedRendering_setsViewportAndScissor)
{
    auto renderTarget = createRenderTarget();

    EXPECT_CALL(m_mockFcts, vkCmdSetViewport(m_mockVkCommandBuffer, 0U, 1U, NotNull()))
        .WillOnce(Invoke([](Unused, Unused, Unused, const VkViewport* pViewports) {
            EXPECT_THAT(pViewports->x, FloatEq(0.0F));
            EXPECT_THAT(pViewports->y, FloatEq(0.0F));
            EXPECT_THAT(pViewports->width, FloatEq(static_cast<float>(ViewportVkExtent.width)));
            EXPECT_THAT(pViewports->height, FloatEq(static_cast<float>(ViewportVkExtent.height)));
            EXPECT_THAT(pViewports->minDepth, FloatEq(0.0F));
            EXPECT_THAT(pViewports->maxDepth, FloatEq(1.0F));
        }));
    EXPECT_CALL(m_mockFcts, vkCmdSetScissor(m_mockVkCommandBuffer, 0U, 1U, NotNull()))
        .WillOnce(Invoke([](Unused, Unused, Unused, const VkRect2D* pScissors) {
            EXPECT_THAT(pScissors->offset.x, Eq(0));
            EXPECT_THAT(pScissors->offset.y, Eq(0));
            EXPECT_THAT(pScissors->extent.width, Eq(ViewportVkExtent.width));
            EXPECT_THAT(pScissors->extent.height, Eq(ViewportVkExtent.height));
        }));

    auto rendering = startScopedRendering(*renderTarget);
}

/// Rendering only ends when the returned object is destroyed, so that renderers can record their draws in between.
TEST_F(VulkanRenderTargetTest, startScopedRendering_endsRenderingAtEndOfScope)
{
    auto renderTarget = createRenderTarget();

    EXPECT_CALL(m_mockFcts, vkCmdEndRendering(_)).Times(0);
    EXPECT_CALL(m_mockFcts, vkCmdBlitImage(_, _, _, _, _, _, _, _)).Times(0);
    auto rendering = startScopedRendering(*renderTarget);
    Mock::VerifyAndClearExpectations(&m_mockFcts);

    {
        InSequence s;
        EXPECT_CALL(m_mockFcts, vkCmdEndRendering(m_mockVkCommandBuffer));
        EXPECT_CALL(m_mockFcts, vkCmdBlitImage(m_mockVkCommandBuffer, _, _, _, _, _, _, _));
    }
    rendering.reset();
}

/// At the end of the scope, the color image is blitted to the output image, which converts it to the output's format.
TEST_F(VulkanRenderTargetTest, startScopedRendering_blitsToOutputImage)
{
    auto renderTarget = createRenderTarget();
    auto rendering = startScopedRendering(*renderTarget);
    m_barriers.clear();

    EXPECT_CALL(m_mockFcts, vkCmdBlitImage(m_mockVkCommandBuffer, m_mockColorVkImage,
                                           VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, m_mockOutputVkImage,
                                           VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1U, NotNull(), VK_FILTER_NEAREST))
        .WillOnce(Invoke([](Unused, Unused, Unused, Unused, Unused, Unused, const VkImageBlit* pRegions, Unused) {
            const auto& region = *pRegions;
            EXPECT_THAT(region.srcSubresource.aspectMask, Eq(VkImageAspectFlags{VK_IMAGE_ASPECT_COLOR_BIT}));
            EXPECT_THAT(region.srcOffsets[0].x, Eq(0));
            EXPECT_THAT(region.srcOffsets[0].y, Eq(0));
            EXPECT_THAT(region.srcOffsets[0].z, Eq(0));
            EXPECT_THAT(region.srcOffsets[1].x, Eq(static_cast<int32_t>(ViewportVkExtent.width)));
            EXPECT_THAT(region.srcOffsets[1].y, Eq(static_cast<int32_t>(ViewportVkExtent.height)));
            EXPECT_THAT(region.srcOffsets[1].z, Eq(1));

            EXPECT_THAT(region.dstSubresource.aspectMask, Eq(VkImageAspectFlags{VK_IMAGE_ASPECT_COLOR_BIT}));
            EXPECT_THAT(region.dstOffsets[0].x, Eq(0));
            EXPECT_THAT(region.dstOffsets[0].y, Eq(0));
            EXPECT_THAT(region.dstOffsets[0].z, Eq(0));
            EXPECT_THAT(region.dstOffsets[1].x, Eq(static_cast<int32_t>(ViewportVkExtent.width)));
            EXPECT_THAT(region.dstOffsets[1].y, Eq(static_cast<int32_t>(ViewportVkExtent.height)));
            EXPECT_THAT(region.dstOffsets[1].z, Eq(1));
        }));
    rendering.reset();

    // Before the blit, the color image becomes the source of the transfer, and the output image its destination:
    ASSERT_THAT(m_barriers.size(), Eq(2U));

    const auto& colorBarrier = m_barriers[0];
    EXPECT_THAT(colorBarrier.vkImage, Eq(m_mockColorVkImage));
    EXPECT_THAT(colorBarrier.config.vkDstStageMask, Eq(VK_PIPELINE_STAGE_2_BLIT_BIT));
    EXPECT_THAT(colorBarrier.config.vkDstAccessMask, Eq(VK_ACCESS_2_TRANSFER_READ_BIT));
    EXPECT_THAT(colorBarrier.config.vkLayout, Eq(VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL));

    const auto& outputBarrier = m_barriers[1];
    EXPECT_THAT(outputBarrier.vkImage, Eq(m_mockOutputVkImage));
    EXPECT_THAT(outputBarrier.config.vkDstStageMask, Eq(VK_PIPELINE_STAGE_2_BLIT_BIT));
    EXPECT_THAT(outputBarrier.config.vkDstAccessMask, Eq(VK_ACCESS_2_TRANSFER_WRITE_BIT));
    EXPECT_THAT(outputBarrier.config.vkLayout, Eq(VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL));
}

/// With multisampling, the output image is also transitioned before rendering, as it is resolved into.
TEST_F(VulkanRenderTargetTest, startScopedRendering_withMultisampling_barriersBeforeRendering)
{
    auto renderTarget = createRenderTarget(MsaaRenderFormat);
    auto rendering = startScopedRendering(*renderTarget);

    ASSERT_THAT(m_barriers.size(), Eq(3U));
    EXPECT_THAT(m_barriers[0].vkImage, Eq(m_mockColorVkImage));
    EXPECT_THAT(m_barriers[1].vkImage, Eq(m_mockDepthVkImage));

    const auto& outputBarrier = m_barriers[2];
    EXPECT_THAT(outputBarrier.vkImage, Eq(m_mockOutputVkImage));
    EXPECT_THAT(outputBarrier.config.vkDstStageMask, Eq(VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT));
    EXPECT_THAT(outputBarrier.config.vkDstAccessMask, Eq(VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT));
    EXPECT_THAT(outputBarrier.config.vkLayout, Eq(VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL));
}

/// With multisampling, the color image is resolved into the output image by the render pass, and isn't stored.
TEST_F(VulkanRenderTargetTest, startScopedRendering_withMultisampling_resolvesIntoOutputImage)
{
    auto renderTarget = createRenderTarget(MsaaRenderFormat);

    EXPECT_CALL(m_mockFcts, vkCmdBeginRendering(m_mockVkCommandBuffer, NotNull()))
        .WillOnce(Invoke([this](Unused, const VkRenderingInfo* pRenderingInfo) {
            ASSERT_THAT(pRenderingInfo->colorAttachmentCount, Eq(1U));
            ASSERT_THAT(pRenderingInfo->pColorAttachments, NotNull());
            const auto& colorAttachment = *pRenderingInfo->pColorAttachments;
            EXPECT_THAT(colorAttachment.imageView, Eq(m_mockColorVkImageView));
            EXPECT_THAT(colorAttachment.imageLayout, Eq(VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL));
            EXPECT_THAT(colorAttachment.loadOp, Eq(VK_ATTACHMENT_LOAD_OP_CLEAR));
            EXPECT_THAT(colorAttachment.storeOp, Eq(VK_ATTACHMENT_STORE_OP_DONT_CARE));
            EXPECT_THAT(colorAttachment.resolveMode, Eq(VK_RESOLVE_MODE_AVERAGE_BIT));
            EXPECT_THAT(colorAttachment.resolveImageView, Eq(m_mockOutputVkImageView));
            EXPECT_THAT(colorAttachment.resolveImageLayout, Eq(VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL));

            // Depth needs no resolve:
            ASSERT_THAT(pRenderingInfo->pDepthAttachment, NotNull());
            const auto& depthAttachment = *pRenderingInfo->pDepthAttachment;
            EXPECT_THAT(depthAttachment.imageView, Eq(m_mockDepthVkImageView));
            EXPECT_THAT(depthAttachment.storeOp, Eq(VK_ATTACHMENT_STORE_OP_DONT_CARE));
            EXPECT_THAT(depthAttachment.resolveMode, Eq(VK_RESOLVE_MODE_NONE));
        }));

    auto rendering = startScopedRendering(*renderTarget);
}

/// With multisampling, the output image already holds the result when rendering ends: there is nothing to blit, and
/// a multisampled image can't be blitted anyway.
TEST_F(VulkanRenderTargetTest, startScopedRendering_withMultisampling_doesNotBlitAtEndOfScope)
{
    auto renderTarget = createRenderTarget(MsaaRenderFormat);
    auto rendering = startScopedRendering(*renderTarget);
    m_barriers.clear();

    EXPECT_CALL(m_mockFcts, vkCmdEndRendering(m_mockVkCommandBuffer));
    EXPECT_CALL(m_mockFcts, vkCmdBlitImage(_, _, _, _, _, _, _, _)).Times(0);
    rendering.reset();

    EXPECT_THAT(m_barriers, IsEmpty());
}

/// With multisampling, the output image is a color attachment to resolve into, so it must have a view.
TEST_F(VulkanRenderTargetTest, startScopedRendering_withMultisampling_withoutOutputImageView)
{
    auto renderTarget = createRenderTarget(MsaaRenderFormat);
    ON_CALL(m_mockOutputImage, getView()).WillByDefault(Return(nullptr));

    EXPECT_CALL(m_mockFcts, vkCmdBeginRendering(_, _)).Times(0);
    EXPECT_THROW([[maybe_unused]] auto rendering = startScopedRendering(*renderTarget), std::invalid_argument);
}

#include "vulkan_command_barrier_recorder.h"

#include <im3e/test_utils/test_utils.h>
#include <im3e/vulkan/mock_command_buffer.h>
#include <im3e/vulkan/mock_image.h>
#include <im3e/vulkan/mock_vulkan_functions.h>

#include <memory>
#include <stdexcept>

using namespace im3e;

struct VulkanCommandBarrierRecorderTest : public Test
{
    auto createBarrierRecorder()
    {
        return createVulkanCommandBarrierRecorder("barrier", m_mockCommandBuffer.createMockProxy(),
                                                  m_mockFcts.getDeviceFcts());
    }

    MockVulkanFunctions m_mockFcts;
    MockVulkanDeviceFcts& m_mockDeviceFcts = m_mockFcts.getMockDeviceFcts();
    NiceMock<MockCommandBuffer> m_mockCommandBuffer;
    const VkCommandBuffer m_mockVkCommandBuffer = m_mockCommandBuffer.getMockVkCommandBuffer();
};

TEST_F(VulkanCommandBarrierRecorderTest, constructor_withNullCommandBuffer)
{
    EXPECT_THROW([[maybe_unused]] auto barrierRecorder = createVulkanCommandBarrierRecorder("barrier", nullptr,
                                                                                            m_mockFcts.getDeviceFcts()),
                 std::invalid_argument);
}

TEST_F(VulkanCommandBarrierRecorderTest, destructor_withNoBarrier)
{
    auto barrierRecorder = createBarrierRecorder();

    // We did not add any barrier so there should be no barrier call:
    EXPECT_CALL(m_mockDeviceFcts, vkCmdPipelineBarrier2(_, _)).Times(0);
    barrierRecorder.reset();
}

TEST_F(VulkanCommandBarrierRecorderTest, addImageBarrier)
{
    MockImage mockImage;
    const auto mockVkImage = reinterpret_cast<VkImage>(0xb43ea);
    EXPECT_CALL(mockImage, getVkImage()).WillRepeatedly(Return(mockVkImage));

    auto barrierRecorder = createBarrierRecorder();

    const auto vkLastLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    const auto vkNextLayout = VK_IMAGE_LAYOUT_GENERAL;
    const auto vkLastStageMask = VK_PIPELINE_STAGE_2_NONE;
    const auto vkNextStageMask = VK_PIPELINE_STAGE_2_BLIT_BIT;
    const auto vkLastAccessMask = VK_ACCESS_2_NONE;
    const auto vkNextAccessMask = VK_ACCESS_2_MEMORY_READ_BIT;
    const auto queueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;

    EXPECT_CALL(mockImage, getMetadata());
    auto& mockMetadata = mockImage.getMockMetadata();

    EXPECT_CALL(mockMetadata, getLayout()).WillOnce(Return(vkLastLayout));
    EXPECT_CALL(mockMetadata, getLastStageMask()).WillOnce(Return(vkLastStageMask));
    EXPECT_CALL(mockMetadata, getLastAccessMask()).WillOnce(Return(vkLastAccessMask));
    EXPECT_CALL(mockMetadata, getQueueFamilyIndex()).WillRepeatedly(Return(queueFamilyIndex));

    EXPECT_CALL(mockMetadata, setLayout(vkNextLayout));
    EXPECT_CALL(mockMetadata, setLastStageMask(vkNextStageMask));
    EXPECT_CALL(mockMetadata, setLastAccessMask(vkNextAccessMask));

    barrierRecorder->addImageBarrier(mockImage, ImageBarrierConfig{.vkDstStageMask = vkNextStageMask,
                                                                   .vkDstAccessMask = vkNextAccessMask,
                                                                   .vkLayout = vkNextLayout});

    EXPECT_CALL(m_mockDeviceFcts, vkCmdPipelineBarrier2(m_mockVkCommandBuffer, NotNull()))
        .WillOnce(Invoke([&](Unused, auto* pDependencyInfo) {
            EXPECT_THAT(pDependencyInfo->sType, Eq(VK_STRUCTURE_TYPE_DEPENDENCY_INFO));
            EXPECT_THAT(pDependencyInfo->dependencyFlags, Eq(VK_DEPENDENCY_BY_REGION_BIT));
            EXPECT_THAT(pDependencyInfo->imageMemoryBarrierCount, Eq(1U));
            ASSERT_THAT(pDependencyInfo->pImageMemoryBarriers, NotNull());

            const auto& imageBarrier = *pDependencyInfo->pImageMemoryBarriers;
            EXPECT_THAT(imageBarrier.sType, Eq(VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2));
            EXPECT_THAT(imageBarrier.srcStageMask, Eq(vkLastStageMask));
            EXPECT_THAT(imageBarrier.srcAccessMask, Eq(vkLastAccessMask));
            EXPECT_THAT(imageBarrier.dstStageMask, Eq(vkNextStageMask));
            EXPECT_THAT(imageBarrier.dstAccessMask, Eq(vkNextAccessMask));
            EXPECT_THAT(imageBarrier.oldLayout, Eq(vkLastLayout));
            EXPECT_THAT(imageBarrier.newLayout, Eq(vkNextLayout));
            EXPECT_THAT(imageBarrier.image, Eq(mockVkImage));
            EXPECT_THAT(imageBarrier.subresourceRange.aspectMask, Eq(VK_IMAGE_ASPECT_COLOR_BIT));
            EXPECT_THAT(imageBarrier.subresourceRange.baseMipLevel, Eq(0U));
            EXPECT_THAT(imageBarrier.subresourceRange.levelCount, Eq(1U));
            EXPECT_THAT(imageBarrier.subresourceRange.baseArrayLayer, Eq(0U));
            EXPECT_THAT(imageBarrier.subresourceRange.layerCount, Eq(1U));
        }));
    barrierRecorder.reset();
}

/// The barrier covers the aspect and layers of the image, e.g. the depth aspect of a depth buffer, rather than
/// always the color aspect.
TEST_F(VulkanCommandBarrierRecorderTest, addImageBarrier_withImageSubresource)
{
    NiceMock<MockImage> mockImage;
    EXPECT_CALL(mockImage, getVkSubresourceLayers())
        .WillRepeatedly(Return(VkImageSubresourceLayers{
            .aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT,
            .layerCount = 2U,
        }));

    auto barrierRecorder = createBarrierRecorder();
    barrierRecorder->addImageBarrier(mockImage, ImageBarrierConfig{
                                                    .vkLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
                                                });

    EXPECT_CALL(m_mockDeviceFcts, vkCmdPipelineBarrier2(m_mockVkCommandBuffer, NotNull()))
        .WillOnce(Invoke([](Unused, auto* pDependencyInfo) {
            ASSERT_THAT(pDependencyInfo->imageMemoryBarrierCount, Eq(1U));
            const auto& imageBarrier = *pDependencyInfo->pImageMemoryBarriers;
            EXPECT_THAT(imageBarrier.subresourceRange.aspectMask, Eq(VK_IMAGE_ASPECT_DEPTH_BIT));
            EXPECT_THAT(imageBarrier.subresourceRange.layerCount, Eq(2U));
        }));
    barrierRecorder.reset();
}

/// Without a layout in the config, the barrier only synchronizes: the image keeps its layout.
TEST_F(VulkanCommandBarrierRecorderTest, addImageBarrier_withoutLayout)
{
    constexpr auto VkCurrentLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;

    NiceMock<MockImage> mockImage;
    auto& mockMetadata = mockImage.getMockMetadata();
    EXPECT_CALL(mockMetadata, getLayout()).WillRepeatedly(Return(VkCurrentLayout));
    EXPECT_CALL(mockMetadata, setLayout(_)).Times(0);

    auto barrierRecorder = createBarrierRecorder();
    barrierRecorder->addImageBarrier(mockImage, ImageBarrierConfig{
                                                    .vkDstStageMask = VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT,
                                                    .vkDstAccessMask = VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
                                                });

    EXPECT_CALL(m_mockDeviceFcts, vkCmdPipelineBarrier2(m_mockVkCommandBuffer, NotNull()))
        .WillOnce(Invoke([](Unused, auto* pDependencyInfo) {
            ASSERT_THAT(pDependencyInfo->imageMemoryBarrierCount, Eq(1U));
            const auto& imageBarrier = *pDependencyInfo->pImageMemoryBarriers;
            EXPECT_THAT(imageBarrier.oldLayout, Eq(VkCurrentLayout));
            EXPECT_THAT(imageBarrier.newLayout, Eq(VkCurrentLayout));
        }));
    barrierRecorder.reset();
}

/// The barriers of several images are recorded together, in one call, in the order they were added.
TEST_F(VulkanCommandBarrierRecorderTest, addImageBarrier_withSeveralImages)
{
    const auto mockVkImage1 = reinterpret_cast<VkImage>(0x5e1a3c);
    NiceMock<MockImage> mockImage1;
    ON_CALL(mockImage1, getVkImage()).WillByDefault(Return(mockVkImage1));

    const auto mockVkImage2 = reinterpret_cast<VkImage>(0x7b2d4e);
    NiceMock<MockImage> mockImage2;
    ON_CALL(mockImage2, getVkImage()).WillByDefault(Return(mockVkImage2));

    auto barrierRecorder = createBarrierRecorder();
    barrierRecorder->addImageBarrier(mockImage1);
    barrierRecorder->addImageBarrier(mockImage2);

    EXPECT_CALL(m_mockDeviceFcts, vkCmdPipelineBarrier2(m_mockVkCommandBuffer, NotNull()))
        .WillOnce(Invoke([&](Unused, auto* pDependencyInfo) {
            ASSERT_THAT(pDependencyInfo->imageMemoryBarrierCount, Eq(2U));
            EXPECT_THAT(pDependencyInfo->pImageMemoryBarriers[0].image, Eq(mockVkImage1));
            EXPECT_THAT(pDependencyInfo->pImageMemoryBarriers[1].image, Eq(mockVkImage2));
        }));
    barrierRecorder.reset();
}

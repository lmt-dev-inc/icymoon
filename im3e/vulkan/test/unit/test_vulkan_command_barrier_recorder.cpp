#include "vulkan_command_barrier_recorder.h"

#include <im3e/test_utils/test_utils.h>
#include <im3e/vulkan/mock_command_buffer.h>
#include <im3e/vulkan/mock_image.h>
#include <im3e/vulkan/mock_vulkan_functions.h>

#include <memory>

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

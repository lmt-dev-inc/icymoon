#include "vulkan_render_context.h"

#include <im3e/test_utils/test_utils.h>
#include <im3e/vulkan/mock_device.h>

#include <memory>
#include <stdexcept>
#include <utility>

using namespace im3e;

namespace {

constexpr VkSampleCountFlags SampleCountsUpTo8 = VK_SAMPLE_COUNT_1_BIT | VK_SAMPLE_COUNT_2_BIT | VK_SAMPLE_COUNT_4_BIT |
                                                 VK_SAMPLE_COUNT_8_BIT;

struct VulkanRenderContextTest : public Test
{
    VulkanRenderContextTest()
    {
        auto& vkLimits = m_mockDevice.getMockVkPhysicalDeviceProperties().limits;
        vkLimits.framebufferColorSampleCounts = SampleCountsUpTo8;
        vkLimits.framebufferDepthSampleCounts = SampleCountsUpTo8;
    }

    auto createContext() { return createVulkanRenderContext(m_device, m_config); }

    NiceMock<MockDevice> m_mockDevice;
    std::shared_ptr<IDevice> m_device{m_mockDevice.createMockProxy()};
    VulkanRenderConfig m_config;
};

}  // namespace

TEST_F(VulkanRenderContextTest, constructor_withoutDevice)
{
    EXPECT_THROW(createVulkanRenderContext(nullptr, m_config), std::invalid_argument);
}

TEST_F(VulkanRenderContextTest, constructor)
{
    EXPECT_CALL(m_mockDevice, createLogger(StrEq("VulkanRenderContext")));

    auto context = createContext();
    ASSERT_THAT(context, NotNull());
    EXPECT_THAT(context->getDevice(), Eq(m_device));
    EXPECT_THAT(std::as_const(*context).getDevice(), Eq(m_device));
    EXPECT_THAT(context->getConfig(), Eq(m_config));
}

TEST_F(VulkanRenderContextTest, constructor_unsupportedSampleCount)
{
    m_config.vkSampleCount = VK_SAMPLE_COUNT_16_BIT;

    // The sample count is lowered to the highest one that the device supports:
    auto context = createContext();
    EXPECT_THAT(context->getConfig().vkSampleCount, Eq(VK_SAMPLE_COUNT_8_BIT));
}

TEST_F(VulkanRenderContextTest, constructor_notPowerOfTwoSampleCount)
{
    m_config.vkSampleCount = static_cast<VkSampleCountFlagBits>(6);

    // The sample count is rounded down to a power of two:
    auto context = createContext();
    EXPECT_THAT(context->getConfig().vkSampleCount, Eq(VK_SAMPLE_COUNT_4_BIT));
}

#include <im3e/test_utils/device_integration_test.h>
#include <im3e/test_utils/test_utils.h>
#include <im3e/test_utils/vk.h>
#include <im3e/utils/loggers.h>
#include <im3e/vulkan/device.h>

using namespace im3e;

struct VulkanImageIntegration : public DeviceIntegrationTest
{
    std::shared_ptr<const IImageFactory> m_pImageFactory = getDevice()->getImageFactory();
};

TEST_F(VulkanImageIntegration, createImageRgbaSnorm)
{
    constexpr VkExtent2D ExpectedExtent{.width = 256U, .height = 120U};
    constexpr VkFormat ExpectedFormat = VK_FORMAT_R8G8B8A8_SNORM;

    auto pImage = m_pImageFactory->createImage(ImageConfig{
        .name = "testImage",
        .vkExtent = ExpectedExtent,
        .vkFormat = ExpectedFormat,
        .vkUsage = VK_IMAGE_USAGE_STORAGE_BIT,
    });
    ASSERT_THAT(pImage, NotNull());
    EXPECT_THAT(pImage->getVkImage(), Ne(VK_NULL_HANDLE));
    EXPECT_THAT(pImage->getVkExtent(), Eq(ExpectedExtent));
    EXPECT_THAT(pImage->getVkFormat(), Eq(ExpectedFormat));
}

TEST_F(VulkanImageIntegration, createImageRgbaSrgb)
{
    constexpr VkExtent2D ExpectedExtent{.width = 120U, .height = 64U};
    constexpr VkFormat ExpectedFormat = VK_FORMAT_R8G8B8A8_SRGB;

    auto pImage = m_pImageFactory->createImage(ImageConfig{
        .name = "testImage",
        .vkExtent = ExpectedExtent,
        .vkFormat = ExpectedFormat,
        .vkUsage = VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
    });
    ASSERT_THAT(pImage, NotNull());
    EXPECT_THAT(pImage->getVkImage(), Ne(VK_NULL_HANDLE));
    EXPECT_THAT(pImage->getVkExtent(), Eq(ExpectedExtent));
    EXPECT_THAT(pImage->getVkFormat(), Eq(ExpectedFormat));
}

TEST_F(VulkanImageIntegration, createUnormViewOfSrgbImage)
{
    auto image = m_pImageFactory->createImage(ImageConfig{
        .name = "testImage",
        .vkExtent{.width = 32U, .height = 16U},
        .vkFormat = VK_FORMAT_R8G8B8A8_SRGB,
        .vkUsage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
        .vkCreateFlags = VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT,
    });
    ASSERT_THAT(image, NotNull());

    auto view = image->createView(VK_FORMAT_R8G8B8A8_UNORM);
    ASSERT_THAT(view, NotNull());
    EXPECT_THAT(view->getVkImageView(), Ne(VK_NULL_HANDLE));
    EXPECT_THAT(view->getVkImage(), Eq(image->getVkImage()));
}

TEST_F(VulkanImageIntegration, createHostVisibleImageRgbaUnorm)
{
    constexpr VkExtent2D ExpectedExtent{.width = 24U, .height = 10U};
    constexpr VkFormat ExpectedFormat = VK_FORMAT_R8G8B8A8_UNORM;

    auto pImage = m_pImageFactory->createHostVisibleImage(ImageConfig{
        .name = "testHostVisibleImage",
        .vkExtent = ExpectedExtent,
        .vkFormat = ExpectedFormat,
        .vkUsage = VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
    });
    ASSERT_THAT(pImage, NotNull());
    EXPECT_THAT(pImage->getVkImage(), Ne(VK_NULL_HANDLE));
    EXPECT_THAT(pImage->getVkExtent(), Eq(ExpectedExtent));
    EXPECT_THAT(pImage->getVkFormat(), Eq(ExpectedFormat));

    auto pImageMapping = pImage->map();
    EXPECT_THAT(pImageMapping->getData(), NotNull());
    EXPECT_THAT(pImageMapping->getConstData(), NotNull());
    // Here, we use Ge instead of Eq because some graphics drivers may add memory padding and therefore will not return
    // our expected sizes exactly:
    EXPECT_THAT(pImageMapping->getRowPitch(), Ge(ExpectedExtent.width * sizeof(uint32_t)));
    EXPECT_THAT(pImageMapping->getSizeInBytes(), Ge(ExpectedExtent.width * ExpectedExtent.height * sizeof(uint32_t)));
    EXPECT_THAT(pImageMapping->getSizeInBytes(), Ge(pImageMapping->getRowPitch() * (ExpectedExtent.height - 1U) +
                                                    ExpectedExtent.width * sizeof(uint32_t)));
}
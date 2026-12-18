#include "vulkan_images.h"

#include <im3e/test_utils/test_utils.h>
#include <im3e/test_utils/vk.h>
#include <im3e/vulkan/mock_device.h>
#include <im3e/vulkan/test/mock_vulkan_memory_allocator.h>

using namespace im3e;

struct ImageFactoryTest : public Test
{
    auto createFactory() { return createVulkanImageFactory(m_pMockDevice, m_pMockAllocator); }

    void expectDebugNameSet(VkObjectType vkExpectedType, void* pVkExpectedObject, std::string expectedName)
    {
        EXPECT_CALL(m_rMockFcts, vkSetDebugUtilsObjectNameEXT(m_mockVkDevice, NotNull()))
            .WillOnce(Invoke([vkExpectedType, pVkExpectedObject, expectedName](Unused, auto* pDebugInfo) {
                EXPECT_THAT(pDebugInfo->sType, Eq(VK_STRUCTURE_TYPE_DEBUG_UTILS_OBJECT_NAME_INFO_EXT));
                EXPECT_THAT(pDebugInfo->objectType, Eq(vkExpectedType));
                EXPECT_THAT(pDebugInfo->objectHandle, Eq(reinterpret_cast<uint64_t>(pVkExpectedObject)));
                EXPECT_THAT(pDebugInfo->pObjectName, StrEq(expectedName));
                return VK_SUCCESS;
            }));
    }

    std::shared_ptr<MockDevice> m_pMockDevice = std::make_shared<NiceMock<MockDevice>>();
    std::shared_ptr<MockVulkanMemoryAllocator> m_pMockAllocator = std::make_shared<MockVulkanMemoryAllocator>();

    VkDevice m_mockVkDevice = m_pMockDevice->getMockVkDevice();
    MockVulkanDeviceFcts& m_rMockFcts = m_pMockDevice->getMockDeviceFcts();
};

TEST_F(ImageFactoryTest, createVulkanImageFactoryThrowsIfAllocatorNull)
{
    EXPECT_THROW(auto pFactory = createVulkanImageFactory(m_pMockDevice, nullptr), std::invalid_argument);
}

TEST_F(ImageFactoryTest, createVulkanImageFactory)
{
    auto pFactory = createFactory();
    ASSERT_THAT(pFactory, NotNull());
}

TEST_F(ImageFactoryTest, createImage)
{
    auto pFactory = createFactory();

    const ImageConfig imageConfig{
        .name = "testImage",
        .vkExtent{.width = 1920U, .height = 1080U},
        .vkFormat = VK_FORMAT_R32G32B32A32_SFLOAT,
        .vkUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
        .vkCreateFlags = VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT,
    };
    const auto vkImage = reinterpret_cast<VkImage>(0xab34ef56);
    const auto vmaAllocation = reinterpret_cast<VmaAllocation>(0x542e8ce);

    EXPECT_CALL(*m_pMockAllocator, createImage(NotNull(), NotNull(), NotNull(), NotNull(), NotNull()))
        .WillOnce(Invoke([&](const VkImageCreateInfo* pVkCreateInfo, const VmaAllocationCreateInfo* pVmaCreateInfo,
                             VkImage* pVkImage, VmaAllocation* pVmaAllocation, VmaAllocationInfo*) {
            EXPECT_THAT(pVkCreateInfo->sType, Eq(VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO));
            EXPECT_THAT(pVkCreateInfo->flags, Eq(imageConfig.vkCreateFlags));
            EXPECT_THAT(pVkCreateInfo->imageType, Eq(VK_IMAGE_TYPE_2D));
            EXPECT_THAT(pVkCreateInfo->format, Eq(imageConfig.vkFormat));
            EXPECT_THAT(pVkCreateInfo->extent.width, Eq(imageConfig.vkExtent.width));
            EXPECT_THAT(pVkCreateInfo->extent.height, Eq(imageConfig.vkExtent.height));
            EXPECT_THAT(pVkCreateInfo->extent.depth, Eq(1U));
            EXPECT_THAT(pVkCreateInfo->mipLevels, Eq(1U));
            EXPECT_THAT(pVkCreateInfo->arrayLayers, Eq(1U));
            EXPECT_THAT(pVkCreateInfo->samples, Eq(VK_SAMPLE_COUNT_1_BIT));
            EXPECT_THAT(pVkCreateInfo->tiling, Eq(VK_IMAGE_TILING_OPTIMAL));
            EXPECT_THAT(pVkCreateInfo->usage, Eq(imageConfig.vkUsage));

            EXPECT_THAT(pVmaCreateInfo->flags, Eq(VMA_ALLOCATION_CREATE_USER_DATA_COPY_STRING_BIT));
            EXPECT_THAT(pVmaCreateInfo->usage, Eq(VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE));
            EXPECT_THAT(reinterpret_cast<const char*>(pVmaCreateInfo->pUserData), StrEq(imageConfig.name));

            *pVkImage = vkImage;
            *pVmaAllocation = vmaAllocation;
            return VK_SUCCESS;
        }));
    expectDebugNameSet(VK_OBJECT_TYPE_IMAGE, vkImage, "Im3eImage.testImage");

    auto pImage = pFactory->createImage(imageConfig);
    ASSERT_THAT(pImage, NotNull());
    EXPECT_THAT(pImage->getVkImage(), Eq(vkImage));
    EXPECT_THAT(pImage->getVkExtent(), Eq(imageConfig.vkExtent));
    EXPECT_THAT(pImage->getVkFormat(), Eq(imageConfig.vkFormat));

    auto vkSubresourceLayers = pImage->getVkSubresourceLayers();
    EXPECT_THAT(vkSubresourceLayers.aspectMask, Eq(VK_IMAGE_ASPECT_COLOR_BIT));
    EXPECT_THAT(vkSubresourceLayers.mipLevel, Eq(0U));
    EXPECT_THAT(vkSubresourceLayers.baseArrayLayer, Eq(0U));
    EXPECT_THAT(vkSubresourceLayers.layerCount, Eq(1U));

    EXPECT_CALL(*m_pMockAllocator, destroyImage(Eq(vkImage), Eq(vmaAllocation)));
}

TEST_F(ImageFactoryTest, createImage_depthBuffer)
{
    auto pFactory = createFactory();

    const ImageConfig imageConfig{
        .name = "depthBuffer",
        .vkExtent{.width = 800U, .height = 600U},
        .vkFormat = VK_FORMAT_D32_SFLOAT,
        .vkUsage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
    };
    const auto vkImage = reinterpret_cast<VkImage>(0x2345f);
    const auto vmaAllocation = reinterpret_cast<VmaAllocation>(0xafd3e4);

    EXPECT_CALL(*m_pMockAllocator, createImage(NotNull(), NotNull(), NotNull(), NotNull(), NotNull()))
        .WillOnce(Invoke([&](const VkImageCreateInfo* pVkCreateInfo, const VmaAllocationCreateInfo*, VkImage* pVkImage,
                             VmaAllocation* pVmaAllocation, VmaAllocationInfo*) {
            EXPECT_THAT(pVkCreateInfo->sType, Eq(VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO));
            EXPECT_THAT(pVkCreateInfo->format, Eq(imageConfig.vkFormat));
            EXPECT_THAT(pVkCreateInfo->extent.width, Eq(imageConfig.vkExtent.width));
            EXPECT_THAT(pVkCreateInfo->extent.height, Eq(imageConfig.vkExtent.height));
            EXPECT_THAT(pVkCreateInfo->extent.depth, Eq(1U));
            EXPECT_THAT(pVkCreateInfo->mipLevels, Eq(1U));
            EXPECT_THAT(pVkCreateInfo->arrayLayers, Eq(1U));
            EXPECT_THAT(pVkCreateInfo->samples, Eq(VK_SAMPLE_COUNT_1_BIT));
            EXPECT_THAT(pVkCreateInfo->tiling, Eq(VK_IMAGE_TILING_OPTIMAL));
            EXPECT_THAT(pVkCreateInfo->usage, Eq(imageConfig.vkUsage));

            *pVkImage = vkImage;
            *pVmaAllocation = vmaAllocation;
            return VK_SUCCESS;
        }));
    expectDebugNameSet(VK_OBJECT_TYPE_IMAGE, vkImage, "Im3eImage.depthBuffer");

    auto pImage = pFactory->createImage(imageConfig);
    ASSERT_THAT(pImage, NotNull());
    EXPECT_THAT(pImage->getVkImage(), Eq(vkImage));
    EXPECT_THAT(pImage->getVkExtent(), Eq(imageConfig.vkExtent));
    EXPECT_THAT(pImage->getVkFormat(), Eq(imageConfig.vkFormat));

    auto vkSubresourceLayers = pImage->getVkSubresourceLayers();
    EXPECT_THAT(vkSubresourceLayers.aspectMask, Eq(VK_IMAGE_ASPECT_DEPTH_BIT));
    EXPECT_THAT(vkSubresourceLayers.mipLevel, Eq(0U));
    EXPECT_THAT(vkSubresourceLayers.baseArrayLayer, Eq(0U));
    EXPECT_THAT(vkSubresourceLayers.layerCount, Eq(1U));

    EXPECT_CALL(*m_pMockAllocator, destroyImage(Eq(vkImage), Eq(vmaAllocation)));
}

TEST_F(ImageFactoryTest, createHostVisibleImage)
{
    auto pFactory = createFactory();

    const ImageConfig imageConfig{
        .name = "testImage",
        .vkExtent{.width = 3840U, .height = 2160U},
        .vkFormat = VK_FORMAT_R8G8B8_SNORM,
        .vkUsage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
        .vkCreateFlags = VK_IMAGE_CREATE_EXTENDED_USAGE_BIT,
    };
    const auto vkImage = reinterpret_cast<VkImage>(0x28e45cad);
    const auto vmaAllocation = reinterpret_cast<VmaAllocation>(0xd1a2e45f);
    const auto vkDeviceMemory = reinterpret_cast<VkDeviceMemory>(0x45efac3);
    const VkDeviceSize memOffset = 123U;
    const VkDeviceSize memSize = 234U;
    const VkDeviceSize rowPitch = 32U;

    EXPECT_CALL(*m_pMockAllocator, createImage(NotNull(), NotNull(), NotNull(), NotNull(), NotNull()))
        .WillOnce(Invoke([&](const VkImageCreateInfo* pVkCreateInfo, const VmaAllocationCreateInfo* pVmaCreateInfo,
                             VkImage* pVkImage, VmaAllocation* pVmaAllocation, VmaAllocationInfo* pVmaAllocationInfo) {
            EXPECT_THAT(pVkCreateInfo->sType, Eq(VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO));
            EXPECT_THAT(pVkCreateInfo->flags, Eq(imageConfig.vkCreateFlags));
            EXPECT_THAT(pVkCreateInfo->imageType, Eq(VK_IMAGE_TYPE_2D));
            EXPECT_THAT(pVkCreateInfo->format, Eq(imageConfig.vkFormat));
            EXPECT_THAT(pVkCreateInfo->extent.width, Eq(imageConfig.vkExtent.width));
            EXPECT_THAT(pVkCreateInfo->extent.height, Eq(imageConfig.vkExtent.height));
            EXPECT_THAT(pVkCreateInfo->extent.depth, Eq(1U));
            EXPECT_THAT(pVkCreateInfo->mipLevels, Eq(1U));
            EXPECT_THAT(pVkCreateInfo->arrayLayers, Eq(1U));
            EXPECT_THAT(pVkCreateInfo->samples, Eq(VK_SAMPLE_COUNT_1_BIT));
            EXPECT_THAT(pVkCreateInfo->tiling, Eq(VK_IMAGE_TILING_LINEAR));
            EXPECT_THAT(pVkCreateInfo->usage, Eq(imageConfig.vkUsage));

            EXPECT_THAT(pVmaCreateInfo->flags, Eq(VMA_ALLOCATION_CREATE_USER_DATA_COPY_STRING_BIT |
                                                  VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT));
            EXPECT_THAT(pVmaCreateInfo->usage, Eq(VMA_MEMORY_USAGE_AUTO_PREFER_HOST));
            EXPECT_THAT(reinterpret_cast<const char*>(pVmaCreateInfo->pUserData), StrEq(imageConfig.name));

            *pVkImage = vkImage;
            *pVmaAllocation = vmaAllocation;
            pVmaAllocationInfo->deviceMemory = vkDeviceMemory;
            pVmaAllocationInfo->offset = memOffset;
            pVmaAllocationInfo->size = memSize;
            return VK_SUCCESS;
        }));
    EXPECT_CALL(m_rMockFcts, vkGetImageSubresourceLayout(m_mockVkDevice, vkImage, NotNull(), NotNull()))
        .WillOnce(Invoke([&](Unused, Unused, const VkImageSubresource* pVkSubresource, VkSubresourceLayout* pVkLayout) {
            EXPECT_THAT(pVkSubresource->aspectMask, Eq(VK_IMAGE_ASPECT_COLOR_BIT));
            EXPECT_THAT(pVkSubresource->mipLevel, Eq(0U));
            EXPECT_THAT(pVkSubresource->arrayLayer, Eq(0U));
            pVkLayout->rowPitch = rowPitch;
        }));
    expectDebugNameSet(VK_OBJECT_TYPE_IMAGE, vkImage, "Im3eImage.testImage");

    auto pImage = pFactory->createHostVisibleImage(imageConfig);
    ASSERT_THAT(pImage, NotNull());
    EXPECT_THAT(pImage->getVkImage(), Eq(vkImage));
    EXPECT_THAT(pImage->getVkExtent(), Eq(imageConfig.vkExtent));
    EXPECT_THAT(pImage->getVkFormat(), Eq(imageConfig.vkFormat));

    auto* pData = reinterpret_cast<uint8_t*>(0xb43e2a67cf);
    EXPECT_CALL(*m_pMockAllocator, mapMemory(vmaAllocation, NotNull())).WillOnce(Invoke([&](Unused, void** ppData) {
        *ppData = pData;
        return VK_SUCCESS;
    }));
    auto pMapping = pImage->map();

    ASSERT_THAT(pMapping, NotNull());
    EXPECT_THAT(pMapping->getData(), Eq(pData));
    EXPECT_THAT(pMapping->getConstData(), Eq(pData));
    EXPECT_THAT(pMapping->getSizeInBytes(), Eq(memSize));
    EXPECT_THAT(pMapping->getRowPitch(), Eq(rowPitch));

    EXPECT_CALL(*m_pMockAllocator, unmapMemory(vmaAllocation));
    pMapping.reset();

    EXPECT_CALL(*m_pMockAllocator, destroyImage(Eq(vkImage), Eq(vmaAllocation)));
}

struct ImageViewTest : public ImageFactoryTest
{
    ImageViewTest()
    {
        EXPECT_CALL(m_rMockFcts, vkSetDebugUtilsObjectNameEXT(_, _)).Times(AnyNumber());
        EXPECT_CALL(*m_pMockAllocator, createImage(NotNull(), NotNull(), NotNull(), NotNull(), NotNull()))
            .WillOnce(Invoke([this](Unused, Unused, VkImage* vkImage, VmaAllocation* vmaAllocation, Unused) {
                *vkImage = m_vkImage;
                *vmaAllocation = m_vmaAllocation;
                return VK_SUCCESS;
            }));
        EXPECT_CALL(*m_pMockAllocator, destroyImage(Eq(m_vkImage), Eq(m_vmaAllocation)));

        m_image = createFactory()->createImage(ImageConfig{
            .name = "testImage",
            .vkExtent{.width = 64U, .height = 32U},
            .vkFormat = ImageFormat,
            .vkUsage = VK_IMAGE_USAGE_SAMPLED_BIT,
            .vkCreateFlags = VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT,
        });
    }

    void expectViewCreated(VkFormat vkExpectedFormat)
    {
        EXPECT_CALL(m_rMockFcts, vkCreateImageView(m_mockVkDevice, NotNull(), _, NotNull()))
            .WillOnce(Invoke(
                [this, vkExpectedFormat](Unused, const VkImageViewCreateInfo* createInfo, Unused, VkImageView* view) {
                    EXPECT_THAT(createInfo->sType, Eq(VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO));
                    EXPECT_THAT(createInfo->image, Eq(m_vkImage));
                    EXPECT_THAT(createInfo->viewType, Eq(VK_IMAGE_VIEW_TYPE_2D));
                    EXPECT_THAT(createInfo->format, Eq(vkExpectedFormat));
                    EXPECT_THAT(createInfo->subresourceRange.aspectMask, Eq(VK_IMAGE_ASPECT_COLOR_BIT));
                    *view = m_vkImageView;
                    return VK_SUCCESS;
                }));
        EXPECT_CALL(m_rMockFcts, vkDestroyImageView(m_mockVkDevice, m_vkImageView, _));
    }

    static constexpr VkFormat ImageFormat = VK_FORMAT_R8G8B8A8_SRGB;

    const VkImage m_vkImage = reinterpret_cast<VkImage>(0x3e8a51c2);
    const VmaAllocation m_vmaAllocation = reinterpret_cast<VmaAllocation>(0x7b24d9e0);
    const VkImageView m_vkImageView = reinterpret_cast<VkImageView>(0x5c19f3a7);
    std::unique_ptr<IImage> m_image;
};

TEST_F(ImageViewTest, createView)
{
    expectViewCreated(ImageFormat);

    auto view = m_image->createView();
    ASSERT_THAT(view, NotNull());
    EXPECT_THAT(view->getVkImageView(), Eq(m_vkImageView));
    EXPECT_THAT(view->getVkImage(), Eq(m_vkImage));
}

TEST_F(ImageViewTest, createView_withOtherFormat)
{
    constexpr VkFormat ViewFormat = VK_FORMAT_R8G8B8A8_UNORM;
    expectViewCreated(ViewFormat);

    auto view = m_image->createView(ViewFormat);
    ASSERT_THAT(view, NotNull());
    EXPECT_THAT(view->getVkImageView(), Eq(m_vkImageView));
    EXPECT_THAT(view->getVkImage(), Eq(m_vkImage));
}

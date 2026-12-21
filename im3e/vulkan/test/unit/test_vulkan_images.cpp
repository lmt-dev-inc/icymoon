#include "vulkan_images.h"

#include <im3e/test_utils/test_utils.h>
#include <im3e/test_utils/vk.h>
#include <im3e/vulkan/mock_device.h>
#include <im3e/vulkan/test/mock_vulkan_memory_allocator.h>

using namespace im3e;

struct ImageFactoryTest : public Test
{
    void expectDebugNameSet(VkObjectType vkExpectedType, void* vkExpectedObject, std::string expectedName)
    {
        using CreateInfoType = VkDebugUtilsObjectNameInfoEXT;
        const auto createInfoMatcher = Pointee(
            AllOf(Field(&CreateInfoType::sType, Eq(VK_STRUCTURE_TYPE_DEBUG_UTILS_OBJECT_NAME_INFO_EXT)),
                  Field(&CreateInfoType::objectType, Eq(vkExpectedType)),
                  Field(&CreateInfoType::objectHandle, Eq(reinterpret_cast<uint64_t>(vkExpectedObject))),
                  Field(&CreateInfoType::pObjectName, StrEq(expectedName))));
        EXPECT_CALL(m_rMockFcts, vkSetDebugUtilsObjectNameEXT(m_mockVkDevice, createInfoMatcher))
            .WillOnce(Return(VK_SUCCESS));
    }

    void expectViewCreated(VkImage vkExpectedImage, VkFormat vkExpectedFormat, VkImageAspectFlags vkExpectedAspectMask,
                           VkImageView vkImageView)
    {
        using CreateInfoType = VkImageViewCreateInfo;
        const auto createInfoMatcher = Pointee(
            AllOf(Field(&CreateInfoType::sType, Eq(VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO)),
                  Field(&CreateInfoType::image, Eq(vkExpectedImage)),
                  Field(&CreateInfoType::viewType, Eq(VK_IMAGE_VIEW_TYPE_2D)),
                  Field(&CreateInfoType::format, Eq(vkExpectedFormat)),
                  Field(&CreateInfoType::subresourceRange,
                        Field(&VkImageSubresourceRange::aspectMask, Eq(vkExpectedAspectMask)))));
        EXPECT_CALL(m_rMockFcts, vkCreateImageView(m_mockVkDevice, createInfoMatcher, _, NotNull()))
            .WillOnce(DoAll(SetArgPointee<3>(vkImageView), Return(VK_SUCCESS)));
        EXPECT_CALL(m_rMockFcts, vkDestroyImageView(m_mockVkDevice, vkImageView, _));
    }

    std::shared_ptr<MockDevice> m_mockDevice = std::make_shared<NiceMock<MockDevice>>();
    std::shared_ptr<MockVulkanMemoryAllocator> m_mockAllocator = std::make_shared<MockVulkanMemoryAllocator>();

    std::unique_ptr<IImageFactory> m_factory = createVulkanImageFactory(m_mockDevice, m_mockAllocator);

    VkDevice m_mockVkDevice = m_mockDevice->getMockVkDevice();
    MockVulkanDeviceFcts& m_rMockFcts = m_mockDevice->getMockDeviceFcts();

    const VkImage m_mockVkImage = reinterpret_cast<VkImage>(0x42d3e);
    const VmaAllocation m_mockVmaAllocation = reinterpret_cast<VmaAllocation>(0xbd23a1);
};

TEST_F(ImageFactoryTest, createVulkanImageFactoryThrowsIfAllocatorNull)
{
    EXPECT_THROW(auto factory = createVulkanImageFactory(m_mockDevice, nullptr), std::invalid_argument);
}

TEST_F(ImageFactoryTest, createVulkanImageFactory)
{
    auto factory = createVulkanImageFactory(m_mockDevice, m_mockAllocator);
    ASSERT_THAT(factory, NotNull());
}

TEST_F(ImageFactoryTest, createImage)
{
    const ImageConfig imageConfig{
        .name = "testImage",
        .vkExtent{.width = 1920U, .height = 1080U},
        .vkFormat = VK_FORMAT_R32G32B32A32_SFLOAT,
        .vkUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
        .vkCreateFlags = VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT,
    };
    const auto mockVkImage = reinterpret_cast<VkImage>(0xab34ef56);
    const auto mockVmaAllocation = reinterpret_cast<VmaAllocation>(0x542e8ce);
    const auto mockVkImageView = reinterpret_cast<VkImageView>(0x6d1f2a83);

    EXPECT_CALL(*m_mockAllocator, createImage(NotNull(), NotNull(), NotNull(), NotNull(), NotNull()))
        .WillOnce(Invoke([&](const VkImageCreateInfo* vkCreateInfo, const VmaAllocationCreateInfo* vmaCreateInfo,
                             VkImage* vkImage, VmaAllocation* vmaAllocation, VmaAllocationInfo*) {
            EXPECT_THAT(vkCreateInfo->sType, Eq(VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO));
            EXPECT_THAT(vkCreateInfo->flags, Eq(imageConfig.vkCreateFlags));
            EXPECT_THAT(vkCreateInfo->imageType, Eq(VK_IMAGE_TYPE_2D));
            EXPECT_THAT(vkCreateInfo->format, Eq(imageConfig.vkFormat));
            EXPECT_THAT(vkCreateInfo->extent.width, Eq(imageConfig.vkExtent.width));
            EXPECT_THAT(vkCreateInfo->extent.height, Eq(imageConfig.vkExtent.height));
            EXPECT_THAT(vkCreateInfo->extent.depth, Eq(1U));
            EXPECT_THAT(vkCreateInfo->mipLevels, Eq(1U));
            EXPECT_THAT(vkCreateInfo->arrayLayers, Eq(1U));
            EXPECT_THAT(vkCreateInfo->samples, Eq(VK_SAMPLE_COUNT_1_BIT));
            EXPECT_THAT(vkCreateInfo->tiling, Eq(VK_IMAGE_TILING_OPTIMAL));
            EXPECT_THAT(vkCreateInfo->usage, Eq(imageConfig.vkUsage));

            EXPECT_THAT(vmaCreateInfo->flags, Eq(VMA_ALLOCATION_CREATE_USER_DATA_COPY_STRING_BIT));
            EXPECT_THAT(vmaCreateInfo->usage, Eq(VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE));
            EXPECT_THAT(reinterpret_cast<const char*>(vmaCreateInfo->pUserData), StrEq(imageConfig.name));

            *vkImage = mockVkImage;
            *vmaAllocation = mockVmaAllocation;
            return VK_SUCCESS;
        }));
    expectDebugNameSet(VK_OBJECT_TYPE_IMAGE, mockVkImage, "Im3eImage.testImage");

    // A color attachment can have a view, created with the image:
    expectViewCreated(mockVkImage, imageConfig.vkFormat, VK_IMAGE_ASPECT_COLOR_BIT, mockVkImageView);
    expectDebugNameSet(VK_OBJECT_TYPE_IMAGE_VIEW, mockVkImageView, "Im3eImageView.testImage");

    auto image = m_factory->createImage(imageConfig);
    ASSERT_THAT(image, NotNull());
    EXPECT_THAT(image->getVkImage(), Eq(mockVkImage));
    EXPECT_THAT(image->getVkExtent(), Eq(imageConfig.vkExtent));
    EXPECT_THAT(image->getVkFormat(), Eq(imageConfig.vkFormat));

    auto view = image->getView();
    ASSERT_THAT(view, NotNull());
    EXPECT_THAT(view->getVkImageView(), Eq(mockVkImageView));
    EXPECT_THAT(view->getVkImage(), Eq(mockVkImage));

    auto vkSubresourceLayers = image->getVkSubresourceLayers();
    EXPECT_THAT(vkSubresourceLayers.aspectMask, Eq(VK_IMAGE_ASPECT_COLOR_BIT));
    EXPECT_THAT(vkSubresourceLayers.mipLevel, Eq(0U));
    EXPECT_THAT(vkSubresourceLayers.baseArrayLayer, Eq(0U));
    EXPECT_THAT(vkSubresourceLayers.layerCount, Eq(1U));

    EXPECT_CALL(*m_mockAllocator, destroyImage(Eq(mockVkImage), Eq(mockVmaAllocation)));
}

TEST_F(ImageFactoryTest, createImage_sampleCount)
{
    const ImageConfig imageConfig{
        .name = "testImage",
        .vkExtent{.width = 1920U, .height = 1080U},
        .vkFormat = VK_FORMAT_R32G32B32A32_SFLOAT,
        .vkUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
        .vkCreateFlags = VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT,
        .vkSampleCount = VK_SAMPLE_COUNT_16_BIT,
    };

    EXPECT_CALL(*m_mockAllocator, createImage(NotNull(), NotNull(), NotNull(), NotNull(), NotNull()))
        .WillOnce(Invoke(
            [&](const VkImageCreateInfo* vkCreateInfo, Unused, VkImage* vkImage, VmaAllocation* vmaAllocation, Unused) {
                EXPECT_THAT(vkCreateInfo->samples, Eq(imageConfig.vkSampleCount));
                *vkImage = m_mockVkImage;
                *vmaAllocation = m_mockVmaAllocation;
                return VK_SUCCESS;
            }));

    auto image = m_factory->createImage(imageConfig);
    ASSERT_THAT(image, NotNull());

    const auto& config = image->getConfig();
    EXPECT_THAT(config.name, StrEq(imageConfig.name));
    EXPECT_THAT(config.vkUsage, Eq(imageConfig.vkUsage));
    EXPECT_THAT(config.vkCreateFlags, Eq(imageConfig.vkCreateFlags));
    EXPECT_THAT(config.vkSampleCount, Eq(imageConfig.vkSampleCount));
}

TEST_F(ImageFactoryTest, createImage_depthBuffer)
{
    const ImageConfig imageConfig{
        .name = "depthBuffer",
        .vkExtent{.width = 800U, .height = 600U},
        .vkFormat = VK_FORMAT_D32_SFLOAT,
        .vkUsage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
    };
    const auto mockVkImage = reinterpret_cast<VkImage>(0x2345f);
    const auto mockVmaAllocation = reinterpret_cast<VmaAllocation>(0xafd3e4);
    const auto mockVkImageView = reinterpret_cast<VkImageView>(0x91c4b7e2);

    EXPECT_CALL(*m_mockAllocator, createImage(NotNull(), NotNull(), NotNull(), NotNull(), NotNull()))
        .WillOnce(Invoke([&](const VkImageCreateInfo* vkCreateInfo, const VmaAllocationCreateInfo*, VkImage* vkImage,
                             VmaAllocation* vmaAllocation, VmaAllocationInfo*) {
            EXPECT_THAT(vkCreateInfo->sType, Eq(VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO));
            EXPECT_THAT(vkCreateInfo->format, Eq(imageConfig.vkFormat));
            EXPECT_THAT(vkCreateInfo->extent.width, Eq(imageConfig.vkExtent.width));
            EXPECT_THAT(vkCreateInfo->extent.height, Eq(imageConfig.vkExtent.height));
            EXPECT_THAT(vkCreateInfo->extent.depth, Eq(1U));
            EXPECT_THAT(vkCreateInfo->mipLevels, Eq(1U));
            EXPECT_THAT(vkCreateInfo->arrayLayers, Eq(1U));
            EXPECT_THAT(vkCreateInfo->samples, Eq(VK_SAMPLE_COUNT_1_BIT));
            EXPECT_THAT(vkCreateInfo->tiling, Eq(VK_IMAGE_TILING_OPTIMAL));
            EXPECT_THAT(vkCreateInfo->usage, Eq(imageConfig.vkUsage));

            *vkImage = mockVkImage;
            *vmaAllocation = mockVmaAllocation;
            return VK_SUCCESS;
        }));
    expectDebugNameSet(VK_OBJECT_TYPE_IMAGE, mockVkImage, "Im3eImage.depthBuffer");

    // The view of a depth buffer covers its depth aspect:
    expectViewCreated(mockVkImage, imageConfig.vkFormat, VK_IMAGE_ASPECT_DEPTH_BIT, mockVkImageView);
    expectDebugNameSet(VK_OBJECT_TYPE_IMAGE_VIEW, mockVkImageView, "Im3eImageView.depthBuffer");

    auto image = m_factory->createImage(imageConfig);
    ASSERT_THAT(image, NotNull());
    EXPECT_THAT(image->getVkImage(), Eq(mockVkImage));
    EXPECT_THAT(image->getVkExtent(), Eq(imageConfig.vkExtent));
    EXPECT_THAT(image->getVkFormat(), Eq(imageConfig.vkFormat));

    auto view = image->getView();
    ASSERT_THAT(view, NotNull());
    EXPECT_THAT(view->getVkImageView(), Eq(mockVkImageView));

    auto vkSubresourceLayers = image->getVkSubresourceLayers();
    EXPECT_THAT(vkSubresourceLayers.aspectMask, Eq(VK_IMAGE_ASPECT_DEPTH_BIT));
    EXPECT_THAT(vkSubresourceLayers.mipLevel, Eq(0U));
    EXPECT_THAT(vkSubresourceLayers.baseArrayLayer, Eq(0U));
    EXPECT_THAT(vkSubresourceLayers.layerCount, Eq(1U));

    EXPECT_CALL(*m_mockAllocator, destroyImage(Eq(mockVkImage), Eq(mockVmaAllocation)));
}

TEST_F(ImageFactoryTest, createHostVisibleImage)
{
    const ImageConfig imageConfig{
        .name = "testImage",
        .vkExtent{.width = 3840U, .height = 2160U},
        .vkFormat = VK_FORMAT_R8G8B8_SNORM,
        .vkUsage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
        .vkCreateFlags = VK_IMAGE_CREATE_EXTENDED_USAGE_BIT,
    };
    const auto mockVkImage = reinterpret_cast<VkImage>(0x28e45cad);
    const auto mockVmaAllocation = reinterpret_cast<VmaAllocation>(0xd1a2e45f);
    const auto mockVkDeviceMemory = reinterpret_cast<VkDeviceMemory>(0x45efac3);
    const VkDeviceSize memOffset = 123U;
    const VkDeviceSize memSize = 234U;
    const VkDeviceSize rowPitch = 32U;

    EXPECT_CALL(*m_mockAllocator, createImage(NotNull(), NotNull(), NotNull(), NotNull(), NotNull()))
        .WillOnce(Invoke([&](const VkImageCreateInfo* vkCreateInfo, const VmaAllocationCreateInfo* vmaCreateInfo,
                             VkImage* vkImage, VmaAllocation* vmaAllocation, VmaAllocationInfo* vmaAllocationInfo) {
            EXPECT_THAT(vkCreateInfo->sType, Eq(VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO));
            EXPECT_THAT(vkCreateInfo->flags, Eq(imageConfig.vkCreateFlags));
            EXPECT_THAT(vkCreateInfo->imageType, Eq(VK_IMAGE_TYPE_2D));
            EXPECT_THAT(vkCreateInfo->format, Eq(imageConfig.vkFormat));
            EXPECT_THAT(vkCreateInfo->extent.width, Eq(imageConfig.vkExtent.width));
            EXPECT_THAT(vkCreateInfo->extent.height, Eq(imageConfig.vkExtent.height));
            EXPECT_THAT(vkCreateInfo->extent.depth, Eq(1U));
            EXPECT_THAT(vkCreateInfo->mipLevels, Eq(1U));
            EXPECT_THAT(vkCreateInfo->arrayLayers, Eq(1U));
            EXPECT_THAT(vkCreateInfo->samples, Eq(VK_SAMPLE_COUNT_1_BIT));
            EXPECT_THAT(vkCreateInfo->tiling, Eq(VK_IMAGE_TILING_LINEAR));
            EXPECT_THAT(vkCreateInfo->usage, Eq(imageConfig.vkUsage));

            EXPECT_THAT(vmaCreateInfo->flags, Eq(VMA_ALLOCATION_CREATE_USER_DATA_COPY_STRING_BIT |
                                                 VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT));
            EXPECT_THAT(vmaCreateInfo->usage, Eq(VMA_MEMORY_USAGE_AUTO_PREFER_HOST));
            EXPECT_THAT(reinterpret_cast<const char*>(vmaCreateInfo->pUserData), StrEq(imageConfig.name));

            *vkImage = mockVkImage;
            *vmaAllocation = mockVmaAllocation;
            vmaAllocationInfo->deviceMemory = mockVkDeviceMemory;
            vmaAllocationInfo->offset = memOffset;
            vmaAllocationInfo->size = memSize;
            return VK_SUCCESS;
        }));
    EXPECT_CALL(m_rMockFcts, vkGetImageSubresourceLayout(m_mockVkDevice, mockVkImage, NotNull(), NotNull()))
        .WillOnce(Invoke([&](Unused, Unused, const VkImageSubresource* vkSubresource, VkSubresourceLayout* vkLayout) {
            EXPECT_THAT(vkSubresource->aspectMask, Eq(VK_IMAGE_ASPECT_COLOR_BIT));
            EXPECT_THAT(vkSubresource->mipLevel, Eq(0U));
            EXPECT_THAT(vkSubresource->arrayLayer, Eq(0U));
            vkLayout->rowPitch = rowPitch;
        }));
    expectDebugNameSet(VK_OBJECT_TYPE_IMAGE, mockVkImage, "Im3eImage.testImage");

    // Vulkan allows no view of an image with transfer usages only:
    EXPECT_CALL(m_rMockFcts, vkCreateImageView(_, _, _, _)).Times(0);

    auto image = m_factory->createHostVisibleImage(imageConfig);
    ASSERT_THAT(image, NotNull());
    EXPECT_THAT(image->getVkImage(), Eq(mockVkImage));
    EXPECT_THAT(image->getVkExtent(), Eq(imageConfig.vkExtent));
    EXPECT_THAT(image->getVkFormat(), Eq(imageConfig.vkFormat));
    EXPECT_THAT(image->getView(), IsNull());

    auto* pData = reinterpret_cast<uint8_t*>(0xb43e2a67cf);
    EXPECT_CALL(*m_mockAllocator, mapMemory(mockVmaAllocation, NotNull())).WillOnce(Invoke([&](Unused, void** ppData) {
        *ppData = pData;
        return VK_SUCCESS;
    }));
    auto pMapping = image->map();

    ASSERT_THAT(pMapping, NotNull());
    EXPECT_THAT(pMapping->getData(), Eq(pData));
    EXPECT_THAT(pMapping->getConstData(), Eq(pData));
    EXPECT_THAT(pMapping->getSizeInBytes(), Eq(memSize));
    EXPECT_THAT(pMapping->getRowPitch(), Eq(rowPitch));

    EXPECT_CALL(*m_mockAllocator, unmapMemory(mockVmaAllocation));
    pMapping.reset();

    EXPECT_CALL(*m_mockAllocator, destroyImage(Eq(mockVkImage), Eq(mockVmaAllocation)));
}

struct ImageViewTest : public ImageFactoryTest
{
    ImageViewTest()
    {
        EXPECT_CALL(m_rMockFcts, vkSetDebugUtilsObjectNameEXT(_, _)).Times(AnyNumber());
        EXPECT_CALL(*m_mockAllocator, createImage(NotNull(), NotNull(), NotNull(), NotNull(), NotNull()))
            .WillOnce(Invoke([this](Unused, Unused, VkImage* vkImage, VmaAllocation* vmaAllocation, Unused) {
                *vkImage = m_vkImage;
                *vmaAllocation = m_vmaAllocation;
                return VK_SUCCESS;
            }));
        EXPECT_CALL(*m_mockAllocator, destroyImage(Eq(m_vkImage), Eq(m_vmaAllocation)));
        expectViewCreated(m_vkImage, ImageFormat, VK_IMAGE_ASPECT_COLOR_BIT, m_vkDefaultImageView);

        m_image = m_factory->createImage(ImageConfig{
            .name = "testImage",
            .vkExtent{.width = 64U, .height = 32U},
            .vkFormat = ImageFormat,
            .vkUsage = VK_IMAGE_USAGE_SAMPLED_BIT,
            .vkCreateFlags = VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT,
        });
    }

    static constexpr VkFormat ImageFormat = VK_FORMAT_R8G8B8A8_SRGB;

    const VkImage m_vkImage = reinterpret_cast<VkImage>(0x3e8a51c2);
    const VmaAllocation m_vmaAllocation = reinterpret_cast<VmaAllocation>(0x7b24d9e0);
    const VkImageView m_vkDefaultImageView = reinterpret_cast<VkImageView>(0x2f86c0d4);
    const VkImageView m_vkImageView = reinterpret_cast<VkImageView>(0x5c19f3a7);
    std::unique_ptr<IImage> m_image;
};

TEST_F(ImageViewTest, getView)
{
    auto view = m_image->getView();
    ASSERT_THAT(view, NotNull());
    EXPECT_THAT(view->getVkImageView(), Eq(m_vkDefaultImageView));
    EXPECT_THAT(view->getVkImage(), Eq(m_vkImage));

    // The view is created once, with the image:
    EXPECT_THAT(m_image->getView(), Eq(view));
}

TEST_F(ImageViewTest, createView_withOtherFormat)
{
    constexpr VkFormat ViewFormat = VK_FORMAT_R8G8B8A8_UNORM;
    expectViewCreated(m_vkImage, ViewFormat, VK_IMAGE_ASPECT_COLOR_BIT, m_vkImageView);

    auto view = m_image->createView(ViewFormat);
    ASSERT_THAT(view, NotNull());
    EXPECT_THAT(view->getVkImageView(), Eq(m_vkImageView));
    EXPECT_THAT(view->getVkImage(), Eq(m_vkImage));
}

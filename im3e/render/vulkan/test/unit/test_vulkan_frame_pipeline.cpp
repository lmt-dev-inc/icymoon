#include "vulkan_frame_pipeline.h"

#include <im3e/render/vulkan/test/mock_vulkan_render_context.h>
#include <im3e/scene/mock_camera.h>
#include <im3e/scene/mock_scene.h>
#include <im3e/test_utils/test_utils.h>
#include <im3e/vulkan/image.h>
#include <im3e/vulkan/mock_image.h>

#include <cstdint>
#include <memory>
#include <stdexcept>
#include <vector>

using namespace im3e;

namespace {

constexpr VkExtent2D OutputVkExtent{.width = 800U, .height = 600U};
constexpr uint32_t FrameInFlightCount = 2U;

struct VulkanFramePipelineTest : public Test
{
    VulkanFramePipelineTest()
    {
        auto& mockDevice = m_mockContext.getMockDevice();
        ON_CALL(mockDevice.getMockImageFactory(), createImage(_)).WillByDefault(Invoke([this](ImageConfig config) {
            m_imageFormats.push_back(config.vkFormat);
            m_imageSampleCounts.push_back(config.vkSampleCount);
            return m_mockImage.createMockProxy();
        }));
        ON_CALL(mockDevice.getMockDeviceFcts(), vkCreateGraphicsPipelines(_, _, _, _, _, _))
            .WillByDefault(Invoke([this](Unused, Unused, Unused, auto* vkCreateInfo, Unused, Unused) {
                const auto& vkRenderingCreateInfo = *reinterpret_cast<const VkPipelineRenderingCreateInfo*>(
                    vkCreateInfo->pNext);
                m_pipelineColorFormats.push_back(*vkRenderingCreateInfo.pColorAttachmentFormats);
                m_pipelineSampleCounts.push_back(vkCreateInfo->pMultisampleState->rasterizationSamples);
                return VK_SUCCESS;
            }));
    }

    auto createFramePipeline()
    {
        return createVulkanFramePipeline(m_mockContext.createMockProxy(), m_mockScene, m_mockCamera);
    }

    NiceMock<MockVulkanRenderContext> m_mockContext;
    std::shared_ptr<MockScene> m_mockScene = std::make_shared<NiceMock<MockScene>>();
    std::shared_ptr<MockCamera> m_mockCamera = std::make_shared<NiceMock<MockCamera>>();
    NiceMock<MockImage> m_mockImage;

    std::vector<VkFormat> m_imageFormats;
    std::vector<VkFormat> m_pipelineColorFormats;
    std::vector<VkSampleCountFlagBits> m_imageSampleCounts;
    std::vector<VkSampleCountFlagBits> m_pipelineSampleCounts;
};

}  // namespace

TEST_F(VulkanFramePipelineTest, constructor_withoutContext)
{
    EXPECT_THROW(createVulkanFramePipeline(nullptr, m_mockScene, m_mockCamera), std::invalid_argument);
}

TEST_F(VulkanFramePipelineTest, constructor_withoutScene)
{
    EXPECT_THROW(createVulkanFramePipeline(m_mockContext.createMockProxy(), nullptr, m_mockCamera),
                 std::invalid_argument);
}

TEST_F(VulkanFramePipelineTest, constructor_withoutCamera)
{
    EXPECT_THROW(createVulkanFramePipeline(m_mockContext.createMockProxy(), m_mockScene, nullptr),
                 std::invalid_argument);
}

TEST_F(VulkanFramePipelineTest, constructor)
{
    EXPECT_CALL(m_mockContext, getDevice());
    EXPECT_CALL(m_mockContext.getMockDevice(), createLogger(StrEq("VulkanFramePipeline")));

    auto framePipeline = createFramePipeline();
    ASSERT_THAT(framePipeline, NotNull());
    EXPECT_THAT(framePipeline->getDevice(), Eq(m_mockContext.getFakeDevice()));
}

TEST_F(VulkanFramePipelineTest, resize)
{
    auto framePipeline = createFramePipeline();
    framePipeline->resize(OutputVkExtent, VK_FORMAT_B8G8R8A8_SRGB, FrameInFlightCount);

    // The color image and the graphics pipeline have the format of the output image:
    EXPECT_THAT(m_imageFormats, ElementsAre(VK_FORMAT_B8G8R8A8_SRGB, VK_FORMAT_D32_SFLOAT));
    EXPECT_THAT(m_pipelineColorFormats, ElementsAre(VK_FORMAT_B8G8R8A8_SRGB));
}

TEST_F(VulkanFramePipelineTest, resize_sampleCountFromConfig)
{
    // Differs from the default of VulkanRenderConfig, so that the test fails if the config isn't used:
    m_mockContext.getMockConfig().vkSampleCount = VK_SAMPLE_COUNT_2_BIT;

    auto framePipeline = createFramePipeline();
    framePipeline->resize(OutputVkExtent, VK_FORMAT_B8G8R8A8_SRGB, FrameInFlightCount);

    // The color image, the depth buffer and the graphics pipeline have the sample count of the config:
    EXPECT_THAT(m_imageSampleCounts, ElementsAre(VK_SAMPLE_COUNT_2_BIT, VK_SAMPLE_COUNT_2_BIT));
    EXPECT_THAT(m_pipelineSampleCounts, ElementsAre(VK_SAMPLE_COUNT_2_BIT));
}

TEST_F(VulkanFramePipelineTest, resize_sameFormatKeepsGraphicsPipeline)
{
    auto framePipeline = createFramePipeline();
    framePipeline->resize(OutputVkExtent, VK_FORMAT_R8G8B8A8_SRGB, FrameInFlightCount);
    framePipeline->resize(VkExtent2D{.width = 1024U, .height = 768U}, VK_FORMAT_R8G8B8A8_SRGB, FrameInFlightCount);

    EXPECT_THAT(m_imageFormats, ElementsAre(VK_FORMAT_R8G8B8A8_SRGB, VK_FORMAT_D32_SFLOAT, VK_FORMAT_R8G8B8A8_SRGB,
                                            VK_FORMAT_D32_SFLOAT));
    EXPECT_THAT(m_pipelineColorFormats, ElementsAre(VK_FORMAT_R8G8B8A8_SRGB));
}

TEST_F(VulkanFramePipelineTest, resize_newFormatRecreatesGraphicsPipeline)
{
    auto framePipeline = createFramePipeline();
    framePipeline->resize(OutputVkExtent, VK_FORMAT_R8G8B8A8_SRGB, FrameInFlightCount);
    framePipeline->resize(OutputVkExtent, VK_FORMAT_R8G8B8A8_UNORM, FrameInFlightCount);

    EXPECT_THAT(m_imageFormats, ElementsAre(VK_FORMAT_R8G8B8A8_SRGB, VK_FORMAT_D32_SFLOAT, VK_FORMAT_R8G8B8A8_UNORM,
                                            VK_FORMAT_D32_SFLOAT));
    EXPECT_THAT(m_pipelineColorFormats, ElementsAre(VK_FORMAT_R8G8B8A8_SRGB, VK_FORMAT_R8G8B8A8_UNORM));
}

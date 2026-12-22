#include "pipeline_integration_test.h"

#include <im3e/test_utils/glm.h>
#include <im3e/utils/core/color_utils.h>
#include <im3e/vulkan/utils.h>

#include <fmt/format.h>
#include <fmt/ranges.h>
#include <fmt/std.h>

#include <filesystem>

using namespace im3e;

void PipelineIntegrationTest::TearDown()
{
    if (Test::HasFailure())
    {
        const auto outputFilePath = generateTestOutputFilePath(getSuiteName(), getName(), "png");
        if (m_hostVisibleOutputImage)
        {
            auto pImageMapping = m_hostVisibleOutputImage->mapReadOnly();
            pImageMapping->save(outputFilePath);
        }
        ADD_FAILURE() << fmt::format(R"(Saved pipeline output to : "{}")", outputFilePath);
    }

    DeviceIntegrationTest::TearDown();
}

auto PipelineIntegrationTest::mapOutputImage() const -> std::unique_ptr<const IHostVisibleImage::IMapping>
{
    return m_hostVisibleOutputImage->mapReadOnly();
}

void PipelineIntegrationTest::expectRgbaPixel(const IHostVisibleImage::IMapping& mapping,
                                              const std::array<uint32_t, 2U>& pos, const glm::u8vec4& expected,
                                              uint8_t tolerance)
{
    const auto& rgbaPixel = *reinterpret_cast<const glm::u8vec4*>(mapping.getPixel(pos[0], pos[1]));
    EXPECT_THAT(rgbaPixel, Near(expected, tolerance)) << fmt::format("Pixel at [{}; {}]", pos[0], pos[1]);
}

void PipelineIntegrationTest::expectRgbaPixel(const IHostVisibleImage::IMapping& mapping,
                                              const std::array<uint32_t, 2U>& pos, const Color& expected,
                                              uint8_t tolerance)
{
    const auto vec4Expected = isSrgb(m_config.vkOutputFormat) ? color::convertLinearToSrgb(expected)
                                                              : expected.toVec4();
    return expectRgbaPixel(mapping, pos, color::quantizeToU8(vec4Expected), tolerance);
}

void PipelineIntegrationTest::expectRgbaPixelRegion(const IHostVisibleImage::IMapping& mapping,
                                                    const std::array<uint32_t, 2U>& minPos,
                                                    const std::array<uint32_t, 2U>& maxPos, const glm::u8vec4& expected,
                                                    uint8_t tolerance)
{
    for (uint32_t y = minPos[1]; y < maxPos[1]; y++)
    {
        auto* itPixels = reinterpret_cast<const glm::u8vec4*>(mapping.getPixel(minPos[0], y));
        for (uint32_t x = minPos[0]; x < maxPos[0]; x++)
        {
            // This function can be used with large regions. If we were to use EXPECT_THAT here, a failing test
            // could take a very long time to run. Instead, we use ASSERT_THAT so that only the first failure is
            // reported:
            ASSERT_THAT(*itPixels, Near(expected, tolerance)) << fmt::format("Pixel at [{}; {}]", x, y);
            itPixels++;
        }
    }
}

void PipelineIntegrationTest::expectRgbaPixelRegion(const IHostVisibleImage::IMapping& mapping,
                                                    const std::array<uint32_t, 2U>& minPos,
                                                    const std::array<uint32_t, 2U>& maxPos, const Color& expected,
                                                    uint8_t tolerance)
{
    const auto vec4Expected = isSrgb(m_config.vkOutputFormat) ? color::convertLinearToSrgb(expected)
                                                              : expected.toVec4();
    return expectRgbaPixelRegion(mapping, minPos, maxPos, color::quantizeToU8(vec4Expected), tolerance);
}

void PipelineIntegrationTest::initialize(Config config, std::unique_ptr<IFramePipeline> framePipeline)
{
    throwIfArgNull(framePipeline.get(), "Cannot initialize pipeline integration test without a pipeline");

    std::shared_ptr<IFramePipeline> pSharedPipeline(std::move(framePipeline));
    pSharedPipeline->resize(config.vkOutputExtent, config.vkOutputFormat, config.frameInFlightCount);
    initialize(std::move(config),
               [pSharedPipeline, vkViewportSize = config.vkOutputExtent](auto& commandBuffer, auto image) {
                   pSharedPipeline->prepareExecution(commandBuffer, vkViewportSize, std::move(image));
               });
}

void PipelineIntegrationTest::initialize(Config config, PipelineFct pipelineFct)
{
    m_config = std::move(config);
    m_pipelineFct = throwIfArgNull(std::move(pipelineFct),
                                   "Cannot initialize pipeline integration test without a pipeline function");

    auto imageFactory = getDevice()->getImageFactory();
    m_outputImage = imageFactory->createImage(ImageConfig{
        .name = "PipelineTestOutputImage",
        .vkExtent = m_config.vkOutputExtent,
        .vkFormat = m_config.vkOutputFormat,
        .vkUsage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT |
                   VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
    });
    m_hostVisibleOutputImage = imageFactory->createHostVisibleImage(ImageConfig{
        .name = "PipelineTestOutputImage",
        .vkExtent = m_config.vkOutputExtent,
        .vkFormat = m_config.vkOutputFormat,
        .vkUsage = VK_IMAGE_USAGE_TRANSFER_DST_BIT,
    });
}

void PipelineIntegrationTest::runTest(uint32_t iterationCount)
{
    auto commandQueue = getDevice()->getCommandQueue();

    for (uint32_t iteration = 0U; iteration < iterationCount; iteration++)
    {
        auto commandBuffer = commandQueue->startScopedCommand(fmt::format("PipelineTestCommand{}", iteration),
                                                              CommandExecutionType::Async);
        m_pipelineFct(*commandBuffer, m_outputImage);
    }

    {
        auto commandBuffer = commandQueue->startScopedCommand("PipelineTestBlitToHostVisible",
                                                              CommandExecutionType::Sync);
        {
            auto barrierRecorder = commandBuffer->startScopedBarrier("prepareHostVisibleOutput");
            barrierRecorder->addImageBarrier(*m_outputImage, ImageBarrierConfig{
                                                                 .vkDstStageMask = VK_PIPELINE_STAGE_2_COPY_BIT,
                                                                 .vkDstAccessMask = VK_ACCESS_2_TRANSFER_READ_BIT,
                                                                 .vkLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                                                             });
            barrierRecorder->addImageBarrier(*m_hostVisibleOutputImage,
                                             ImageBarrierConfig{
                                                 .vkDstStageMask = VK_PIPELINE_STAGE_2_COPY_BIT,
                                                 .vkDstAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT,
                                                 .vkLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                                             });
        }
        VkImageCopy vkRegion{
            .srcSubresource = m_outputImage->getVkSubresourceLayers(),
            .dstSubresource = m_hostVisibleOutputImage->getVkSubresourceLayers(),
            .extent = toVkExtent3D(m_outputImage->getVkExtent()),
        };
        getDevice()->getFcts().vkCmdCopyImage(
            commandBuffer->getVkCommandBuffer(), m_outputImage->getVkImage(), VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
            m_hostVisibleOutputImage->getVkImage(), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1U, &vkRegion);
    }
}

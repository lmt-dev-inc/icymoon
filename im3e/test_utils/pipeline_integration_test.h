#pragma once

#include "device_integration_test.h"

#include <im3e/utils/core/color.h>
#include <im3e/utils/core/types.h>
#include <im3e/utils/loggers.h>
#include <im3e/vulkan/device.h>
#include <im3e/vulkan/frame_pipeline.h>
#include <im3e/vulkan/image.h>

#include <glm/glm.hpp>

#include <array>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace im3e {

class PipelineIntegrationTest : public DeviceIntegrationTest
{
public:
    /// @brief Default tolerance when comparing with a Color, per component: the GPU may round the conversion of a
    /// float to 8 bits differently from quantizeToU8.
    static constexpr uint8_t ColorTolerance{1U};

    using PipelineFct = std::function<void(ICommandBuffer& rCommandBuffer, std::shared_ptr<IImage> pOutputImage)>;

    void TearDown() override;

    auto mapOutputImage() const -> std::unique_ptr<const IHostVisibleImage::IMapping>;

    void expectRgbaPixel(const IHostVisibleImage::IMapping& mapping, const std::array<uint32_t, 2U>& pos,
                         const glm::u8vec4& expected, uint8_t tolerance = 0U);
    void expectRgbaPixel(const IHostVisibleImage::IMapping& mapping, const std::array<uint32_t, 2U>& pos,
                         const Color& expected, uint8_t tolerance = ColorTolerance);

    void expectRgbaPixelRegion(const IHostVisibleImage::IMapping& mapping, const std::array<uint32_t, 2U>& minPos,
                               const std::array<uint32_t, 2U>& maxPos, const glm::u8vec4& expected,
                               uint8_t tolerance = 0U);
    void expectRgbaPixelRegion(const IHostVisibleImage::IMapping& mapping, const std::array<uint32_t, 2U>& minPos,
                               const std::array<uint32_t, 2U>& maxPos, const Color& expected,
                               uint8_t tolerance = ColorTolerance);

protected:
    struct Config
    {
        VkExtent2D vkOutputExtent{};
        VkFormat vkOutputFormat{};
        uint32_t frameInFlightCount{};
    };
    void initialize(Config config, std::unique_ptr<IFramePipeline> framePipeline);
    void initialize(Config config, PipelineFct pipelineFct);

    /// @brief Run the integration test and save results into output image.
    ///
    /// @param iterationCount Number of times to execute the frame pipeline for this test.
    void runTest(uint32_t iterationCount = 1U);

private:
    Config m_config;
    PipelineFct m_pipelineFct;
    std::shared_ptr<IImage> m_outputImage;
    std::shared_ptr<IHostVisibleImage> m_hostVisibleOutputImage;
};

}  // namespace im3e

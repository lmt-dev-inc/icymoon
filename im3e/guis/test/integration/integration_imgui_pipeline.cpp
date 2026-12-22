#include "src/imgui_pipeline.h"

#include "src/imgui_workspace.h"

#include <im3e/test_utils/pipeline_integration_test.h>
#include <im3e/utils/imgui_utils.h>

#include <fmt/format.h>
#include <glm/glm.hpp>

using namespace im3e;

namespace {

class TestImguiPanel : public IGuiPanel
{
public:
    TestImguiPanel(std::string_view content)
      : m_content(content)
    {
    }

    void draw(const ICommandBuffer&) override { ImGui::Text("%s", m_content.c_str()); }

    auto getName() const -> std::string override { return m_content; }

private:
    std::string m_content;
};

class TestImguiPanelWithDemo : public IGuiPanel
{
public:
    void draw(const ICommandBuffer&) override { ImGui::ShowDemoWindow(); }

    auto getName() const -> std::string override { return "ImGui Demo"; }
};

struct ImguiPipelineIntegration : public PipelineIntegrationTest
{
    auto createImguiPipeline()
    {
        return std::make_unique<ImguiPipeline>(getDevice(), nullptr, m_pWorkspace,
                                               fmt::format("{}.{}.ini", getSuiteName(), getName()));
    }

    std::shared_ptr<ImguiWorkspace> m_pWorkspace = std::make_shared<ImguiWorkspace>("Test Workspace");
};

}  // namespace

TEST_F(ImguiPipelineIntegration, emptyWorkspace)
{
    initialize(
        PipelineIntegrationTest::Config{
            .vkOutputExtent = VkExtent2D{800U, 600U},
            .vkOutputFormat = VK_FORMAT_R8G8B8A8_SRGB,
            .frameInFlightCount = 2U,
        },
        createImguiPipeline());
    runTest(3U);

    auto pImageMapping = mapOutputImage();
    expectRgbaPixel(*pImageMapping, {137U, 158U}, glm::u8vec4{0U, 0U, 0U, 255U});
    expectRgbaPixel(*pImageMapping, {376U, 253U}, glm::u8vec4{0U, 0U, 0U, 255U});
    expectRgbaPixel(*pImageMapping, {766U, 19U}, glm::u8vec4{29U, 32U, 36U, 255U});
    expectRgbaPixel(*pImageMapping, {745U, 20U}, glm::u8vec4{29U, 32U, 36U, 255U});
    expectRgbaPixel(*pImageMapping, {589, 5U}, glm::u8vec4{29U, 32U, 36U, 255U});
}

TEST_F(ImguiPipelineIntegration, withTestPanels)
{
    m_pWorkspace->addPanel(IGuiWorkspace::Location::Left, std::make_shared<TestImguiPanel>("Left Panel"));
    m_pWorkspace->addPanel(IGuiWorkspace::Location::Top, std::make_shared<TestImguiPanel>("Top Panel"));
    m_pWorkspace->addPanel(IGuiWorkspace::Location::Bottom, std::make_shared<TestImguiPanel>("Bottom Panel"));
    m_pWorkspace->addPanel(IGuiWorkspace::Location::Right, std::make_shared<TestImguiPanel>("Right Panel"));
    m_pWorkspace->addPanel(IGuiWorkspace::Location::Center, std::make_shared<TestImguiPanel>("Center Panel"));

    initialize(
        PipelineIntegrationTest::Config{
            .vkOutputExtent = VkExtent2D{800U, 600U},
            .vkOutputFormat = VK_FORMAT_R8G8B8A8_SRGB,
            .frameInFlightCount = 2U,
        },
        createImguiPipeline());
    runTest(3U);

    auto pImageMapping = mapOutputImage();
    expectRgbaPixel(*pImageMapping, {768U, 160U}, glm::u8vec4{16U, 20U, 24U, 255U});
    expectRgbaPixel(*pImageMapping, {60U, 10U}, glm::u8vec4{29U, 32U, 36U, 255U});
    expectRgbaPixel(*pImageMapping, {379U, 19U}, glm::u8vec4{29U, 32U, 36U, 255U});
    expectRgbaPixel(*pImageMapping, {55U, 238U}, glm::u8vec4{16U, 20U, 24U, 255U});
    expectRgbaPixel(*pImageMapping, {199U, 288U}, glm::u8vec4{64U, 71U, 82U, 255U});
    expectRgbaPixel(*pImageMapping, {290U, 176U}, glm::u8vec4{81U, 87U, 95U, 255U});
    expectRgbaPixel(*pImageMapping, {550U, 167U}, glm::u8vec4{16U, 20U, 24U, 255U});
    expectRgbaPixel(*pImageMapping, {228U, 492U}, glm::u8vec4{16U, 20U, 24U, 255U});
    expectRgbaPixel(*pImageMapping, {272U, 595U}, glm::u8vec4{16U, 20U, 24U, 255U});
}

TEST_F(ImguiPipelineIntegration, withImguiDemo)
{
    m_pWorkspace->addPanel(IGuiWorkspace::Location::Center, std::make_shared<TestImguiPanelWithDemo>());

    initialize(
        PipelineIntegrationTest::Config{
            .vkOutputExtent = VkExtent2D{1280U, 800U},
            .vkOutputFormat = VK_FORMAT_R8G8B8A8_SRGB,
            .frameInFlightCount = 2U,
        },
        createImguiPipeline());
    runTest(3U);

    auto pImageMapping = mapOutputImage();
    expectRgbaPixel(*pImageMapping, {666U, 31U}, glm::u8vec4{222U, 227U, 233U, 255U});
    // ImGui rasterization/blending rounding of this pixel differs by one across drivers:
    constexpr uint8_t RasterTolerance = 1U;
    expectRgbaPixel(*pImageMapping, {804U, 29U}, glm::u8vec4{0U, 68U, 145U, 255U}, RasterTolerance);
    expectRgbaPixel(*pImageMapping, {650U, 341U}, glm::u8vec4{64U, 71U, 82U, 255U});
    expectRgbaPixel(*pImageMapping, {1193U, 695U}, glm::u8vec4{40U, 46U, 53U, 255U});
    expectRgbaPixel(*pImageMapping, {1182U, 235U}, glm::u8vec4{36U, 70U, 124U, 255U});
}

#include "src/imgui_pipeline.h"

#include "src/imgui_workspace.h"

#include <im3e/test_utils/pipeline_integration_test.h>
#include <im3e/utils/imgui_utils.h>

#include <fmt/format.h>

#include <array>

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
    expectRgbaPixel(*pImageMapping, {137U, 158U}, {0U, 0U, 0U, 0U});
    expectRgbaPixel(*pImageMapping, {376U, 253U}, {0U, 0U, 0U, 0U});
    expectRgbaPixel(*pImageMapping, {766U, 19U}, {36U, 36U, 36U, 255U});
    expectRgbaPixel(*pImageMapping, {745U, 20U}, {36U, 36U, 36U, 255U});
    expectRgbaPixel(*pImageMapping, {589, 5U}, {36U, 36U, 36U, 255U});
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
    expectRgbaPixel(*pImageMapping, {768U, 160U}, {15U, 15U, 15U, 254U});
    expectRgbaPixel(*pImageMapping, {60U, 10U}, {36U, 36U, 36U, 255U});
    expectRgbaPixel(*pImageMapping, {379U, 19U}, {36U, 36U, 36U, 255U});
    expectRgbaPixel(*pImageMapping, {55U, 238U}, {15U, 15U, 15U, 254U});
    expectRgbaPixel(*pImageMapping, {199U, 288U}, {63U, 63U, 72U, 255U});
    expectRgbaPixel(*pImageMapping, {290U, 176U}, {69U, 69U, 69U, 255U});
    expectRgbaPixel(*pImageMapping, {550U, 167U}, {15U, 15U, 15U, 254U});
    expectRgbaPixel(*pImageMapping, {228U, 492U}, {35U, 67U, 108U, 255U});
    expectRgbaPixel(*pImageMapping, {272U, 595U}, {15U, 15U, 15U, 254U});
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
    expectRgbaPixel(*pImageMapping, {666U, 31U}, {255U, 255U, 255U, 255U});
    // ImGui rasterization/blending rounding of this pixel differs by one across drivers:
    constexpr uint8_t RasterTolerance = 1U;
    expectRgbaPixel(*pImageMapping, {804U, 29U}, {41U, 74U, 122U, 255U}, RasterTolerance);
    expectRgbaPixel(*pImageMapping, {650U, 341U}, {63U, 63U, 72U, 255U});
    expectRgbaPixel(*pImageMapping, {1193U, 695U}, {25U, 42U, 62U, 255U});
    expectRgbaPixel(*pImageMapping, {1182U, 235U}, {51U, 64U, 84U, 255U});
}
#include <im3e/render/vulkan/vulkan_render_engine.h>

#include <im3e/scene/mock_camera.h>
#include <im3e/scene/mock_scene.h>
#include <im3e/test_utils/test_utils.h>
#include <im3e/vulkan/mock_device.h>

#include <memory>
#include <stdexcept>

using namespace im3e;

namespace {

struct VulkanRenderEngineTest : public Test
{
    auto createEngine() { return createVulkanRenderEngine(m_device, m_config); }

    NiceMock<MockDevice> m_mockDevice;
    std::shared_ptr<MockScene> m_mockScene = std::make_shared<NiceMock<MockScene>>();
    std::shared_ptr<MockCamera> m_mockCamera = std::make_shared<NiceMock<MockCamera>>();

    std::shared_ptr<IDevice> m_device{m_mockDevice.createMockProxy()};
    VulkanRenderConfig m_config;
};

}  // namespace

TEST_F(VulkanRenderEngineTest, constructor_withoutDevice)
{
    EXPECT_THROW(createVulkanRenderEngine(nullptr, m_config), std::invalid_argument);
}

TEST_F(VulkanRenderEngineTest, constructor)
{
    EXPECT_CALL(m_mockDevice, createLogger(_)).Times(AnyNumber());
    EXPECT_CALL(m_mockDevice, createLogger(StrEq("VulkanRenderEngine")));

    auto engine = createEngine();
    EXPECT_THAT(engine, NotNull());
}

TEST_F(VulkanRenderEngineTest, createFramePipeline)
{
    auto engine = createEngine();

    auto framePipeline = engine->createFramePipeline(m_mockScene, m_mockCamera);
    ASSERT_THAT(framePipeline, NotNull());
    EXPECT_THAT(framePipeline->getDevice(), Eq(m_device));
}

TEST_F(VulkanRenderEngineTest, createFramePipeline_withoutScene)
{
    auto engine = createEngine();
    EXPECT_THROW([[maybe_unused]] auto framePipeline = engine->createFramePipeline(nullptr, m_mockCamera),
                 std::invalid_argument);
}

TEST_F(VulkanRenderEngineTest, createFramePipeline_withoutCamera)
{
    auto engine = createEngine();
    EXPECT_THROW([[maybe_unused]] auto framePipeline = engine->createFramePipeline(m_mockScene, nullptr),
                 std::invalid_argument);
}

TEST_F(VulkanRenderEngineTest, framePipelinesShareDevice)
{
    auto engine = createEngine();

    auto framePipeline1 = engine->createFramePipeline(m_mockScene, m_mockCamera);
    auto framePipeline2 = engine->createFramePipeline(m_mockScene, m_mockCamera);
    ASSERT_THAT(framePipeline1, NotNull());
    ASSERT_THAT(framePipeline2, NotNull());
    EXPECT_THAT(framePipeline1.get(), Ne(framePipeline2.get()));
    EXPECT_THAT(framePipeline1->getDevice(), Eq(framePipeline2->getDevice()));
}

#include "vulkan_plane_renderer.h"

#include "vulkan_render_target_format.h"

#include <im3e/scene/mock_plane.h>
#include <im3e/test_utils/glm.h>
#include <im3e/test_utils/test_utils.h>
#include <im3e/test_utils/vk.h>
#include <im3e/vulkan/mock_command_buffer.h>
#include <im3e/vulkan/mock_device.h>

#include <glm/glm.hpp>

#include <memory>
#include <vector>

using namespace im3e;

namespace {

constexpr VulkanRenderTargetFormat RenderFormat{
    .vkColorFormat = VK_FORMAT_R8G8B8A8_SRGB,
    .vkDepthFormat = VK_FORMAT_D32_SFLOAT,
    .vkSampleCount = VK_SAMPLE_COUNT_4_BIT,
};

struct VulkanPlaneRendererTest : public Test
{
    std::shared_ptr<MockDevice> m_mockDevice = std::make_shared<NiceMock<MockDevice>>();
    const VkDevice m_mockVkDevice = m_mockDevice->getMockVkDevice();
    MockVulkanDeviceFcts& m_mockFcts = m_mockDevice->getMockDeviceFcts();
};

}  // namespace

TEST_F(VulkanPlaneRendererTest, constructor)
{
    {
        InSequence s;
        EXPECT_CALL(m_mockFcts, vkCreatePipelineLayout(m_mockVkDevice, NotNull(), IsNull(), NotNull()));
        EXPECT_CALL(m_mockFcts, vkCreateShaderModule(m_mockVkDevice, NotNull(), IsNull(), NotNull()));
        EXPECT_CALL(m_mockFcts,
                    vkCreateGraphicsPipelines(m_mockVkDevice, IsNull(), Eq(1U), NotNull(), IsNull(), NotNull()))
            .WillOnce(Invoke([](Unused, Unused, Unused, auto* vkCreateInfo, Unused, Unused) {
                const auto& vkInputAssemblyState = *vkCreateInfo->pInputAssemblyState;
                EXPECT_THAT(vkInputAssemblyState.topology, Eq(VK_PRIMITIVE_TOPOLOGY_TRIANGLE_FAN));

                const auto& vkMultisampleState = *vkCreateInfo->pMultisampleState;
                EXPECT_THAT(vkMultisampleState.rasterizationSamples, Eq(RenderFormat.vkSampleCount));

                const auto& vkRenderingInfo = *reinterpret_cast<const VkPipelineRenderingCreateInfo*>(
                    vkCreateInfo->pNext);
                EXPECT_THAT(vkRenderingInfo.colorAttachmentCount, Eq(1U));
                EXPECT_THAT(*vkRenderingInfo.pColorAttachmentFormats, Eq(RenderFormat.vkColorFormat));
                EXPECT_THAT(vkRenderingInfo.depthAttachmentFormat, Eq(RenderFormat.vkDepthFormat));
                return VK_SUCCESS;
            }));
    }

    auto renderer = createVulkanPlaneRenderer(m_mockDevice, RenderFormat);
    ASSERT_THAT(renderer, NotNull());
}

TEST_F(VulkanPlaneRendererTest, constructor_withNullDevice)
{
    EXPECT_THROW([[maybe_unused]] auto renderer = createVulkanPlaneRenderer(nullptr, RenderFormat),
                 std::invalid_argument);
}

TEST_F(VulkanPlaneRendererTest, prepareExecution)
{
    const auto vkPipelineLayout = reinterpret_cast<VkPipelineLayout>(0x4a7e3c1f);
    const auto vkPipeline = reinterpret_cast<VkPipeline>(0x9b2d5e8a);
    ON_CALL(m_mockFcts, vkCreatePipelineLayout(_, _, _, _))
        .WillByDefault(DoAll(SetArgPointee<3>(vkPipelineLayout), Return(VK_SUCCESS)));
    ON_CALL(m_mockFcts, vkCreateGraphicsPipelines(_, _, _, _, _, _))
        .WillByDefault(DoAll(SetArgPointee<5>(vkPipeline), Return(VK_SUCCESS)));

    auto renderer = createVulkanPlaneRenderer(m_mockDevice, RenderFormat);

    NiceMock<MockCommandBuffer> mockCommandBuffer;
    const auto vkCommandBuffer = mockCommandBuffer.getMockVkCommandBuffer();

    const IVulkanPlaneRenderer::Context context{.viewProjectionMatrix = glm::mat4(2.0F)};
    const std::vector<glm::mat4> transformMatrices{glm::mat4(3.0F), glm::mat4(4.0F)};
    const std::vector<Color> colors{Color{.r = 1.0F}, Color{.g = 1.0F}};

    std::vector<std::shared_ptr<IPlane>> planes;
    for (size_t i = 0U; i < transformMatrices.size(); i++)
    {
        auto mockPlane = std::make_shared<NiceMock<MockPlane>>();
        ON_CALL(*mockPlane, getTransformMatrix()).WillByDefault(Return(transformMatrices[i]));
        ON_CALL(*mockPlane, getColor()).WillByDefault(Return(colors[i]));
        planes.push_back(std::move(mockPlane));
    }

    {
        InSequence s;
        EXPECT_CALL(m_mockFcts, vkCmdBindPipeline(vkCommandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, vkPipeline));
        for (size_t i = 0U; i < transformMatrices.size(); i++)
        {
            EXPECT_CALL(m_mockFcts, vkCmdPushConstants(
                                        vkCommandBuffer, vkPipelineLayout,
                                        VkShaderStageFlags{VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT},
                                        0U, uint32_t{sizeof(glm::mat4) + sizeof(glm::vec4)}, NotNull()))
                .WillOnce(Invoke([i, &transformMatrices, &colors, &context](Unused, Unused, Unused, Unused, Unused,
                                                                            const void* pValues) {
                    const auto* mvpMatrix = static_cast<const glm::mat4*>(pValues);
                    const auto* color = reinterpret_cast<const glm::vec4*>(mvpMatrix + 1U);
                    EXPECT_THAT(*mvpMatrix, FloatEq(context.viewProjectionMatrix * transformMatrices[i]));
                    EXPECT_THAT(*color, FloatEq(colors[i].toVec4()));
                }));
            EXPECT_CALL(m_mockFcts, vkCmdDraw(vkCommandBuffer, 4U, 1U, 0U, 0U));
        }
    }

    renderer->prepareExecution(mockCommandBuffer, context, planes);
}

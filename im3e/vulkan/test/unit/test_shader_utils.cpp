#include <im3e/vulkan/shader_utils.h>

#include <im3e/test_utils/test_utils.h>
#include <im3e/vulkan/mock_device.h>

#include <array>
#include <cstdint>
#include <optional>
#include <stdexcept>

using namespace im3e;

namespace {

// Smallest code that CompiledShader accepts: a SPIR-V header (magic number, version 1.5, generator, bound, schema).
constexpr std::array<uint32_t, 5U> FakeSpirv{0x07230203U, 0x00010500U, 0U, 1U, 0U};

struct ShaderUtilsTest : public Test
{
    NiceMock<MockDevice> m_mockDevice;
    MockVulkanDeviceFcts& m_mockFcts = m_mockDevice.getMockDeviceFcts();
    const VkDevice m_mockVkDevice = m_mockDevice.getMockVkDevice();
    const VkPipelineLayout m_mockVkLayout = reinterpret_cast<VkPipelineLayout>(0xc2a8f);
    const CompiledShader m_shader{
        FakeSpirv,
        ShaderReflection{
            .entryPoints{
                ShaderEntryPoint{
                    .stage = ShaderStage::Compute,
                    .name = "computeMain",
                },
            },
        },
    };

    auto createGraphicsShader(bool withPushConstants = false)
    {
        return CompiledShader{
            FakeSpirv,
            ShaderReflection{
                .entryPoints{
                    ShaderEntryPoint{
                        .stage = ShaderStage::Vertex,
                        .name = "vertexShader",
                    },
                    ShaderEntryPoint{
                        .stage = ShaderStage::Fragment,
                        .name = "fragmentMain",
                    },
                },
                .pushConstants = withPushConstants ? std::make_optional(PushConstantRange{
                                                         .offset = 0U,
                                                         .size = 128U,
                                                         .shaderStages = ShaderStage::Vertex | ShaderStage::Fragment,
                                                     })
                                                   : std::nullopt,
            },
        };
    }
};

}  // namespace

TEST_F(ShaderUtilsTest, convertToVkShaderStageFlags)
{
    EXPECT_THAT(convertToVkShaderStageFlags(ShaderStage::Vertex), Eq(VK_SHADER_STAGE_VERTEX_BIT));
    EXPECT_THAT(convertToVkShaderStageFlags(ShaderStage::Fragment), Eq(VK_SHADER_STAGE_FRAGMENT_BIT));
    EXPECT_THAT(convertToVkShaderStageFlags(ShaderStage::Compute), Eq(VK_SHADER_STAGE_COMPUTE_BIT));
    EXPECT_THAT(convertToVkShaderStageFlags(ShaderStage::Fragment | ShaderStage::Vertex),
                Eq(VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT));
}

TEST_F(ShaderUtilsTest, createVkShaderModule)
{
    const auto mockVkShaderModule = reinterpret_cast<VkShaderModule>(0x3c8e1a);
    EXPECT_CALL(m_mockFcts, vkCreateShaderModule(m_mockVkDevice, NotNull(), IsNull(), NotNull()))
        .WillOnce(Invoke([&](Unused, auto* vkCreateInfo, Unused, auto* vkShaderModule) {
            EXPECT_THAT(vkCreateInfo->sType, Eq(VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO));
            EXPECT_THAT(vkCreateInfo->codeSize, Eq(FakeSpirv.size() * sizeof(uint32_t)));  // in bytes, not words
            EXPECT_THAT(vkCreateInfo->pCode, Eq(FakeSpirv.data()));
            *vkShaderModule = mockVkShaderModule;
            return VK_SUCCESS;
        }));

    auto vkShaderModule = createVkShaderModule(m_mockDevice, m_shader);
    EXPECT_THAT(vkShaderModule.get(), Eq(mockVkShaderModule));

    EXPECT_CALL(m_mockFcts, vkDestroyShaderModule(m_mockVkDevice, mockVkShaderModule, IsNull()));
    vkShaderModule.reset();
}

TEST_F(ShaderUtilsTest, createVkShaderModule_onFailure)
{
    ON_CALL(m_mockFcts, vkCreateShaderModule(_, _, _, _)).WillByDefault(Return(VK_ERROR_OUT_OF_HOST_MEMORY));
    EXPECT_THROW([[maybe_unused]] const auto vkModule = createVkShaderModule(m_mockDevice, m_shader),
                 std::runtime_error);
}

TEST_F(ShaderUtilsTest, createVkPipelineLayout)
{
    const auto shader = createGraphicsShader(true);
    const auto expectedVkLayout = reinterpret_cast<VkPipelineLayout>(0xb4de2a);

    EXPECT_CALL(m_mockFcts, vkCreatePipelineLayout(m_mockVkDevice, NotNull(), IsNull(), NotNull()))
        .WillOnce(Invoke([&expectedVkLayout](Unused, auto* vkCreateInfo, Unused, auto* vkLayout) {
            EXPECT_THAT(vkCreateInfo->sType, Eq(VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO));
            EXPECT_THAT(vkCreateInfo->pushConstantRangeCount, Eq(1U));

            auto* vkPushConstantRange = vkCreateInfo->pPushConstantRanges;
            EXPECT_THAT(vkPushConstantRange, NotNull());
            if (vkPushConstantRange != nullptr)
            {
                EXPECT_THAT(vkPushConstantRange->stageFlags,
                            Eq(VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT));
                EXPECT_THAT(vkPushConstantRange->offset, Eq(0U));
                EXPECT_THAT(vkPushConstantRange->size, Eq(128U));
            }

            *vkLayout = expectedVkLayout;
            return VK_SUCCESS;
        }));

    const auto result = createVkPipelineLayout(m_mockDevice, shader);
    EXPECT_THAT(result.get(), Eq(expectedVkLayout));

    EXPECT_CALL(m_mockFcts, vkDestroyPipelineLayout(m_mockVkDevice, expectedVkLayout, IsNull()));
}

TEST_F(ShaderUtilsTest, createVkPipelineLayout_withoutPushConstant)
{
    const auto shader = createGraphicsShader(false);
    const auto expectedVkLayout = reinterpret_cast<VkPipelineLayout>(0xb4de2a);

    EXPECT_CALL(m_mockFcts, vkCreatePipelineLayout(m_mockVkDevice, NotNull(), IsNull(), NotNull()))
        .WillOnce(Invoke([&expectedVkLayout](Unused, auto* vkCreateInfo, Unused, auto* vkLayout) {
            EXPECT_THAT(vkCreateInfo->sType, Eq(VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO));
            EXPECT_THAT(vkCreateInfo->pushConstantRangeCount, Eq(0U));
            *vkLayout = expectedVkLayout;
            return VK_SUCCESS;
        }));

    const auto vkLayout = createVkPipelineLayout(m_mockDevice, shader);
    EXPECT_THAT(vkLayout.get(), Eq(expectedVkLayout));
}

TEST_F(ShaderUtilsTest, createVkPipelineLayout_whenVulkanFails)
{
    const auto shader = createGraphicsShader(false);

    EXPECT_CALL(m_mockFcts, vkCreatePipelineLayout(m_mockVkDevice, NotNull(), IsNull(), NotNull()))
        .WillOnce(Return(VK_ERROR_OUT_OF_HOST_MEMORY));

    EXPECT_THROW([[maybe_unused]] const auto vkLayout = createVkPipelineLayout(m_mockDevice, shader),
                 std::runtime_error);
}

TEST_F(ShaderUtilsTest, createVkGraphicsPipeline)
{
    const auto config = GraphicsPipelineConfig{
        .vkColorFormat = VK_FORMAT_R8G8B8A8_SRGB,
        .vkDepthFormat = VK_FORMAT_D16_UNORM,
        .vkSampleCount = VK_SAMPLE_COUNT_16_BIT,
    };
    const auto shader = createGraphicsShader();
    const auto expectedVkPipeline = reinterpret_cast<VkPipeline>(0x4ff7de);
    const auto mockVkModule = reinterpret_cast<VkShaderModule>(0x1f3edac);

    EXPECT_CALL(m_mockFcts, vkCreateShaderModule(m_mockVkDevice, NotNull(), IsNull(), NotNull()))
        .WillOnce(DoAll(SetArgPointee<3>(mockVkModule), Return(VK_SUCCESS)));

    EXPECT_CALL(m_mockFcts, vkCreateGraphicsPipelines(m_mockVkDevice, IsNull(), 1U, NotNull(), IsNull(), NotNull()))
        .WillOnce(Invoke([&](Unused, Unused, Unused, const VkGraphicsPipelineCreateInfo* vkCreateInfo, Unused,
                             auto* vkPipeline) {
            EXPECT_THAT(vkCreateInfo->sType, Eq(VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO));
            EXPECT_THAT(vkCreateInfo->stageCount, Eq(2U));
            if (vkCreateInfo->stageCount >= 2U && vkCreateInfo->pStages != nullptr)
            {
                auto* vertexStage = vkCreateInfo->pStages;
                EXPECT_THAT(vertexStage->sType, Eq(VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO));
                EXPECT_THAT(vertexStage->stage, Eq(VK_SHADER_STAGE_VERTEX_BIT));
                EXPECT_THAT(vertexStage->module, Eq(mockVkModule));
                EXPECT_THAT(vertexStage->pName, StrEq("vertexShader"));

                auto* fragmentStage = vkCreateInfo->pStages + 1;
                EXPECT_THAT(fragmentStage->sType, Eq(VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO));
                EXPECT_THAT(fragmentStage->stage, Eq(VK_SHADER_STAGE_FRAGMENT_BIT));
                EXPECT_THAT(fragmentStage->module, Eq(mockVkModule));
                EXPECT_THAT(fragmentStage->pName, StrEq("fragmentMain"));
            }
            EXPECT_THAT(vkCreateInfo->layout, Eq(m_mockVkLayout));

            const auto* vkMultisampleState = vkCreateInfo->pMultisampleState;
            EXPECT_THAT(vkMultisampleState, NotNull());
            if (vkMultisampleState != nullptr)
            {
                EXPECT_THAT(vkMultisampleState->sType, Eq(VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO));
                EXPECT_THAT(vkMultisampleState->rasterizationSamples, Eq(config.vkSampleCount));
            }

            const auto* vkDepthStencilState = vkCreateInfo->pDepthStencilState;
            EXPECT_THAT(vkDepthStencilState, NotNull());
            EXPECT_THAT(vkDepthStencilState->sType, Eq(VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO));
            EXPECT_THAT(vkDepthStencilState->depthTestEnable, Eq(VK_TRUE));
            EXPECT_THAT(vkDepthStencilState->depthWriteEnable, Eq(VK_TRUE));
            EXPECT_THAT(vkDepthStencilState->depthCompareOp, Eq(VK_COMPARE_OP_GREATER_OR_EQUAL));
            EXPECT_THAT(vkDepthStencilState->depthBoundsTestEnable, Eq(VK_FALSE));
            EXPECT_THAT(vkDepthStencilState->stencilTestEnable, Eq(VK_FALSE));

            auto* vkRenderCreateInfo = reinterpret_cast<const VkPipelineRenderingCreateInfo*>(vkCreateInfo->pNext);
            EXPECT_THAT(vkRenderCreateInfo, NotNull());
            EXPECT_THAT(vkRenderCreateInfo->sType, Eq(VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO));
            EXPECT_THAT(vkRenderCreateInfo->colorAttachmentCount, Eq(1U));
            EXPECT_THAT(*vkRenderCreateInfo->pColorAttachmentFormats, Eq(config.vkColorFormat));
            EXPECT_THAT(vkRenderCreateInfo->depthAttachmentFormat, Eq(config.vkDepthFormat));

            *vkPipeline = expectedVkPipeline;
            return VK_SUCCESS;
        }));

    const auto vkPipeline = createVkGraphicsPipeline(m_mockDevice, m_mockVkLayout, shader, config);
    EXPECT_THAT(vkPipeline.get(), Eq(expectedVkPipeline));

    EXPECT_CALL(m_mockFcts, vkDestroyPipeline(m_mockVkDevice, expectedVkPipeline, IsNull()));
}

TEST_F(ShaderUtilsTest, createVkGraphicsPipeline_whenVulkanFails)
{
    const auto config = GraphicsPipelineConfig{
        .vkColorFormat = VK_FORMAT_R8G8B8A8_SRGB,
    };
    const auto shader = createGraphicsShader();

    EXPECT_CALL(m_mockFcts, vkCreateGraphicsPipelines(m_mockVkDevice, IsNull(), 1U, NotNull(), IsNull(), NotNull()))
        .WillOnce(Return(VK_ERROR_DEVICE_LOST));

    EXPECT_THROW(
        [[maybe_unused]] const auto vkPipeline = createVkGraphicsPipeline(m_mockDevice, m_mockVkLayout, shader, config),
        std::runtime_error);
}

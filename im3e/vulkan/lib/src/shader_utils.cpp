#include <im3e/vulkan/shader_utils.h>

#include <im3e/shader/shader_reflection.h>

#include <fmt/format.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <numeric>
#include <ranges>
#include <stdexcept>
#include <vector>

using namespace im3e;

namespace {

auto convertToVkShaderStage(ShaderStage stage) -> VkShaderStageFlagBits
{
    switch (stage)
    {
        case ShaderStage::Vertex: return VK_SHADER_STAGE_VERTEX_BIT;
        case ShaderStage::Fragment: return VK_SHADER_STAGE_FRAGMENT_BIT;
        case ShaderStage::Compute: return VK_SHADER_STAGE_COMPUTE_BIT;
    }
    throw std::runtime_error(
        fmt::format("Cannot convert shader stage to Vulkan flag: {} not supported", static_cast<uint32_t>(stage)));
}

auto convertToPipelineShaderStageCreateInfo(VkShaderModule vkShaderModule, const ShaderEntryPoint& entryPoint)
    -> VkPipelineShaderStageCreateInfo
{
    return VkPipelineShaderStageCreateInfo{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
        .stage = convertToVkShaderStage(entryPoint.stage),
        .module = vkShaderModule,
        .pName = entryPoint.name.c_str(),
    };
}

}  // namespace

auto im3e::convertToVkShaderStageFlags(const Flags<ShaderStage>& flags) -> VkShaderStageFlags
{
    VkShaderStageFlags vkFlags{};

    constexpr auto ShaderStagePairs = std::to_array({
        std::make_pair(ShaderStage::Vertex, VK_SHADER_STAGE_VERTEX_BIT),
        std::make_pair(ShaderStage::Fragment, VK_SHADER_STAGE_FRAGMENT_BIT),
        std::make_pair(ShaderStage::Compute, VK_SHADER_STAGE_COMPUTE_BIT),
    });

    for (auto shaderStagePair : ShaderStagePairs)
    {
        if (flags.has(shaderStagePair.first))
        {
            vkFlags |= shaderStagePair.second;
        }
    }

    return vkFlags;
}

auto im3e::createVkShaderModule(const IDevice& device, const CompiledShader& shader) -> VkUniquePtr<VkShaderModule>
{
    auto vkDevice = device.getVkDevice();
    auto& fcts = device.getFcts();

    const auto& spirv = shader.getSpirv();

    const VkShaderModuleCreateInfo vkCreateInfo{
        .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
        .codeSize = spirv.size_bytes(),
        .pCode = spirv.data(),
    };

    VkShaderModule vkShaderModule{};
    throwIfVkFailed(fcts.vkCreateShaderModule(vkDevice, &vkCreateInfo, nullptr, &vkShaderModule),
                    "Failed to create shader module");
    return makeVkUniquePtr(vkDevice, vkShaderModule, fcts.vkDestroyShaderModule);
}

auto im3e::createVkPipelineLayout(const IDevice& device, const CompiledShader& shader) -> VkUniquePtr<VkPipelineLayout>
{
    auto vkDevice = device.getVkDevice();
    auto& fcts = device.getFcts();
    const auto& reflection = shader.getReflection();

    VkPipelineLayoutCreateInfo vkCreateInfo{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
    };

    VkPushConstantRange vkPushConstantRange{};
    if (reflection.pushConstants.has_value())
    {
        const auto& pushConstants = reflection.pushConstants.value();
        vkPushConstantRange = VkPushConstantRange{
            .stageFlags = convertToVkShaderStageFlags(pushConstants.shaderStages),
            .offset = pushConstants.offset,
            .size = pushConstants.size,
        };
        vkCreateInfo.pushConstantRangeCount = 1U;
        vkCreateInfo.pPushConstantRanges = &vkPushConstantRange;
    }

    VkPipelineLayout vkLayout{};
    throwIfVkFailed(fcts.vkCreatePipelineLayout(vkDevice, &vkCreateInfo, nullptr, &vkLayout),
                    "Failed to create pipeline layout");
    return makeVkUniquePtr(vkDevice, vkLayout, fcts.vkDestroyPipelineLayout);
}

auto im3e::createVkGraphicsPipeline(const IDevice& device, VkPipelineLayout vkPipelineLayout,
                                    const CompiledShader& shader, const GraphicsPipelineConfig& config)
    -> VkUniquePtr<VkPipeline>
{
    auto vkDevice = device.getVkDevice();
    auto& fcts = device.getFcts();
    const auto& reflection = shader.getReflection();

    auto vkShaderModule = createVkShaderModule(device, shader);

    const VkPipelineRenderingCreateInfo vkPipelineRenderingCreateInfo{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO,
        .colorAttachmentCount = 1U,
        .pColorAttachmentFormats = &config.vkColorFormat,
        .depthAttachmentFormat = config.vkDepthFormat,
    };

    std::vector<VkPipelineShaderStageCreateInfo> vkStageCreateInfos;
    vkStageCreateInfos.reserve(reflection.entryPoints.size());
    std::ranges::transform(reflection.entryPoints, std::back_inserter(vkStageCreateInfos),
                           [&vkShaderModule](const auto& entryPoint) {
                               return convertToPipelineShaderStageCreateInfo(vkShaderModule.get(), entryPoint);
                           });

    const VkPipelineVertexInputStateCreateInfo vkVertexInputStateCreateInfo{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
    };

    const VkPipelineInputAssemblyStateCreateInfo vkInputAssemblyStateCreateInfo{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
        .topology = config.vkPrimitiveTopology,
    };

    const VkPipelineViewportStateCreateInfo vkViewportStateCreateInfo{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
        .viewportCount = 1U,
        .scissorCount = 1U,
    };

    const VkPipelineRasterizationStateCreateInfo vkRasterizationStateCreateInfo{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
        .polygonMode = VK_POLYGON_MODE_FILL,
        .cullMode = VK_CULL_MODE_NONE,
        .lineWidth = 1.0F,
    };

    const VkPipelineMultisampleStateCreateInfo vkMultisampleStateCreateInfo{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
        .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT,
    };

    const VkPipelineDepthStencilStateCreateInfo vkDepthStencilStateCreateInfo{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
        .depthTestEnable = VK_TRUE,
        .depthWriteEnable = VK_TRUE,
        .depthCompareOp = VK_COMPARE_OP_GREATER_OR_EQUAL,
        .depthBoundsTestEnable = VK_FALSE,
        .stencilTestEnable = VK_FALSE,
    };

    const VkPipelineColorBlendAttachmentState vkColorBlendAttachment{
        .blendEnable = VK_FALSE,
        .colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT |
                          VK_COLOR_COMPONENT_A_BIT,
    };
    const VkPipelineColorBlendStateCreateInfo vkColorBlendStateCreateInfo{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
        .logicOpEnable = VK_FALSE,
        .attachmentCount = 1U,
        .pAttachments = &vkColorBlendAttachment,
    };

    const auto vkDynamicStates = std::to_array({
        VK_DYNAMIC_STATE_VIEWPORT,
        VK_DYNAMIC_STATE_SCISSOR,
    });
    const VkPipelineDynamicStateCreateInfo vkDynamicStateCreateInfo{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
        .dynamicStateCount = static_cast<uint32_t>(vkDynamicStates.size()),
        .pDynamicStates = vkDynamicStates.data(),
    };

    const VkGraphicsPipelineCreateInfo vkCreateInfo{
        .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
        .pNext = &vkPipelineRenderingCreateInfo,
        .stageCount = static_cast<uint32_t>(vkStageCreateInfos.size()),
        .pStages = vkStageCreateInfos.data(),
        .pVertexInputState = &vkVertexInputStateCreateInfo,
        .pInputAssemblyState = &vkInputAssemblyStateCreateInfo,
        .pViewportState = &vkViewportStateCreateInfo,
        .pRasterizationState = &vkRasterizationStateCreateInfo,
        .pMultisampleState = &vkMultisampleStateCreateInfo,
        .pDepthStencilState = &vkDepthStencilStateCreateInfo,
        .pColorBlendState = &vkColorBlendStateCreateInfo,
        .pDynamicState = &vkDynamicStateCreateInfo,
        .layout = vkPipelineLayout,
    };

    VkPipeline vkPipeline{};
    throwIfVkFailed(fcts.vkCreateGraphicsPipelines(vkDevice, nullptr, 1U, &vkCreateInfo, nullptr, &vkPipeline),
                    "Failed to create graphics pipeline");
    return makeVkUniquePtr(vkDevice, vkPipeline, fcts.vkDestroyPipeline);
}

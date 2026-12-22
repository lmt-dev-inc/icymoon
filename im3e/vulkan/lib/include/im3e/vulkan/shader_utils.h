#pragma once

#include <im3e/shader/compiled_shader.h>
#include <im3e/vulkan/device.h>
#include <im3e/vulkan/utils.h>

namespace im3e {

/// @brief Convert ShaderStage flags to VkShaderStageFlags.
/// @param flags Input flags of type ShaderStage.
/// @return VkShaderStageFlags
[[nodiscard]] auto convertToVkShaderStageFlags(const Flags<ShaderStage>& flags) -> VkShaderStageFlags;

/// @brief Create a shader module from SPIR-V compiled at build time.
/// @details The module holds every entry point of the shader.
/// @throws std::runtime_error if Vulkan fails to create the module.
[[nodiscard]] auto createVkShaderModule(const IDevice& device, const CompiledShader& shader)
    -> VkUniquePtr<VkShaderModule>;

/// @brief Create a pipeline layout from the reflection of a shader.
/// @details The layout only has the push constant range of the shader, if any, visible to all its entry points. It has
/// no descriptor set layouts: shaders that bind resources are not supported yet.
/// @throws std::runtime_error if the shader has an entry point of an unsupported stage, or if Vulkan fails to create
/// the layout.
[[nodiscard]] auto createVkPipelineLayout(const IDevice& device, const CompiledShader& shader)
    -> VkUniquePtr<VkPipelineLayout>;

/// @brief What a graphics pipeline needs to know that its shader can't provide.
struct GraphicsPipelineConfig
{
    /// Format of the color attachment the pipeline renders to, with dynamic rendering. Must match the format of the
    /// image view given to vkCmdBeginRendering.
    VkFormat vkColorFormat{};

    /// Format of the depth buffer the pipeline renders with. Must match the format of the image view given to
    /// vkCmdBeginRendering.
    VkFormat vkDepthFormat = VK_FORMAT_D32_SFLOAT;

    /// Type of primitives sent to the pipeline:
    VkPrimitiveTopology vkPrimitiveTopology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

    /// Sample count when applying multi-sampling anti-aliasing (MSAA). Must match the sample count of color and depth
    /// attachment. Set to VK_SAMPLE_COUNT_1_BIT to disable MSAA.
    VkSampleCountFlagBits vkSampleCount = VK_SAMPLE_COUNT_1_BIT;
};

/// @brief Create a graphics pipeline for dynamic rendering, without render pass objects.
/// @details The pipeline draws the primitives of config.vkPrimitiveTopology without vertex input, with a dynamic
/// viewport and scissor, no culling, a single sample, and writes all the channels of one color attachment without
/// blending.
///
/// Depth testing is always enabled, for reversed depth (see docs/standards/math_conventions.md): fragments pass when
/// their depth is greater than or equal to the stored depth, and write their depth. The depth buffer must be cleared
/// to 0, the far plane.
/// @pre Rendering with the pipeline begins with a depth attachment of format config.vkDepthFormat, in addition to the
/// color attachment of format config.vkColorFormat.
/// @throws std::runtime_error if Vulkan fails to create the pipeline.
[[nodiscard]] auto createVkGraphicsPipeline(const IDevice& device, VkPipelineLayout vkPipelineLayout,
                                            const CompiledShader& shader, const GraphicsPipelineConfig& config)
    -> VkUniquePtr<VkPipeline>;

}  // namespace im3e

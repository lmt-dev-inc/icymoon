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
};

/// @brief Create a graphics pipeline for dynamic rendering, without render pass objects.
/// @details The pipeline draws triangle lists without vertex input, with a dynamic viewport and scissor, no culling,
/// a single sample, and writes all the channels of one color attachment without blending.
/// @throws std::runtime_error if Vulkan fails to create the pipeline.
[[nodiscard]] auto createVkGraphicsPipeline(const IDevice& device, VkPipelineLayout vkPipelineLayout,
                                            const CompiledShader& shader, const GraphicsPipelineConfig& config)
    -> VkUniquePtr<VkPipeline>;

}  // namespace im3e

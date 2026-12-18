#pragma once

#include <im3e/vulkan/command_buffer.h>
#include <im3e/vulkan/vulkan_functions.h>

#include <memory>
#include <string_view>

namespace im3e {

/// @brief Creates a recorder that collects barriers and records them to a command buffer, in one
/// vkCmdPipelineBarrier2 call, when it is destroyed.
/// @param name Name of the barrier, for debugging.
/// @param commandBuffer Command buffer the barriers are recorded to.
/// @param fcts Vulkan device functions used to record the barriers.
/// @throws std::invalid_argument if the command buffer is null.
[[nodiscard]] auto createVulkanCommandBarrierRecorder(std::string_view name,
                                                      std::shared_ptr<const ICommandBuffer> commandBuffer,
                                                      const VulkanDeviceFcts& fcts)
    -> std::unique_ptr<ICommandBarrierRecorder>;

}  // namespace im3e

#pragma once

#include <im3e/scene/plane.h>
#include <im3e/vulkan/command_buffer.h>
#include <im3e/vulkan/device.h>

#include <glm/glm.hpp>

#include <memory>
#include <vector>

namespace im3e {

class IVulkanPlaneRenderer
{
public:
    virtual ~IVulkanPlaneRenderer() = default;

    struct Context
    {
        glm::mat4 viewProjectionMatrix;
    };
    virtual void prepareExecution(const ICommandBuffer& commandBuffer, const Context& context,
                                  const std::vector<std::shared_ptr<IPlane>>& planes) = 0;
};

[[nodiscard]] auto createVulkanPlaneRenderer(std::shared_ptr<IDevice> device, VkFormat vkColorFormat,
                                             VkFormat vkDepthFormat) -> std::unique_ptr<IVulkanPlaneRenderer>;

}  // namespace im3e

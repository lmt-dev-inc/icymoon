#pragma once

#include <im3e/scene/plane.h>
#include <im3e/vulkan/command_buffer.h>

#include <memory>
#include <vector>

namespace im3e {

class IVulkanPlaneRenderer
{
public:
    virtual ~IVulkanPlaneRenderer() = default;

    virtual void render(const ICommandBuffer& commandBuffer, const std::vector<std::shared_ptr<IPlane>>& planes) = 0;
};

[[nodiscard]] auto createVulkanPlaneRenderer() -> std::unique_ptr<IVulkanPlaneRenderer>;

}  // namespace im3e

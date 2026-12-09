#include "vulkan_plane_renderer.h"

using namespace im3e;

namespace {

class VulkanPlaneRenderer : public IVulkanPlaneRenderer
{
public:
    VulkanPlaneRenderer() = default;

    void render(const ICommandBuffer&, const std::vector<std::shared_ptr<IPlane>>&) override {}
};

}  // namespace

auto im3e::createVulkanPlaneRenderer() -> std::unique_ptr<IVulkanPlaneRenderer>
{
    return std::make_unique<VulkanPlaneRenderer>();
}

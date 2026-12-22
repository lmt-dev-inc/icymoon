#include <im3e/render/vulkan/vulkan_render_engine.h>

#include "vulkan_frame_pipeline.h"
#include "vulkan_render_context.h"

#include <im3e/utils/core/throw_utils.h>

#include <utility>

using namespace im3e;

namespace {

class VulkanRenderEngine : public IVulkanRenderEngine
{
public:
    explicit VulkanRenderEngine(std::shared_ptr<IDevice> device, VulkanRenderConfig config)
      : m_device(throwIfArgNull(std::move(device), "Vulkan render engine requires a device"))
      , m_logger(m_device->createLogger("VulkanRenderEngine"))
      , m_context(createVulkanRenderContext(m_device, std::move(config)))
    {
    }

    auto createFramePipeline(std::shared_ptr<IScene> scene, std::shared_ptr<ICamera> camera)
        -> std::unique_ptr<IFramePipeline> override
    {
        return createVulkanFramePipeline(m_context, std::move(scene), std::move(camera));
    }

private:
    std::shared_ptr<IDevice> m_device;
    std::unique_ptr<ILogger> m_logger;
    std::shared_ptr<IVulkanRenderContext> m_context;
};

}  // namespace

auto im3e::createVulkanRenderEngine(std::shared_ptr<IDevice> device, VulkanRenderConfig config)
    -> std::unique_ptr<IVulkanRenderEngine>
{
    return std::make_unique<VulkanRenderEngine>(std::move(device), std::move(config));
}

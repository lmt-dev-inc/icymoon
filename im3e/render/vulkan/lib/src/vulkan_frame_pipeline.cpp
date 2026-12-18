#include "vulkan_frame_pipeline.h"

#include "vulkan_plane_renderer.h"
#include "vulkan_render_target.h"
#include "vulkan_render_target_format.h"

#include <im3e/utils/core/throw_utils.h>
#include <im3e/utils/loggers.h>
#include <im3e/vulkan/image.h>
#include <im3e/vulkan/shader_utils.h>
#include <im3e/vulkan/utils.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <cstdint>
#include <stdexcept>
#include <utility>

using namespace im3e;

namespace {

constexpr VulkanRenderTargetFormat RenderFormat{
    .vkColorFormat = VK_FORMAT_R8G8B8A8_UNORM,
    .vkDepthFormat = VK_FORMAT_D32_SFLOAT,
};

auto calculateViewProjectionMatrix(const VkExtent2D& vkViewportSize, const ICamera& camera)
{
    const auto aspectRatio = static_cast<float>(vkViewportSize.width) / static_cast<float>(vkViewportSize.height);
    const auto viewMatrix = camera.getViewMatrix();
    const auto perspectiveMatrix = calculatePerspectiveProjection(camera, aspectRatio);
    return perspectiveMatrix * viewMatrix;
}

class VulkanFramePipeline : public IFramePipeline
{
public:
    explicit VulkanFramePipeline(std::shared_ptr<IVulkanRenderContext> context, std::shared_ptr<IScene> scene,
                                 std::shared_ptr<ICamera> camera)
      : m_context(throwIfArgNull(std::move(context), "Vulkan frame pipeline requires a context"))
      , m_device(m_context->getDevice())
      , m_logger(m_device->createLogger("VulkanFramePipeline"))
      , m_scene(throwIfArgNull(std::move(scene), "Vulkan frame pipeline requires a scene"))
      , m_camera(throwIfArgNull(std::move(camera), "Vulkan frame pipeline requires a camera"))
      , m_planeRenderer(createVulkanPlaneRenderer(m_device, RenderFormat))
    {
    }

    void prepareExecution(const ICommandBuffer& commandBuffer, const VkExtent2D& vkViewportSize,
                          std::shared_ptr<IImage> outputImage) override
    {
        auto scopedRendering = m_renderTarget->startScopedRendering(commandBuffer, vkViewportSize, outputImage);

        const auto viewProjectionMatrix = calculateViewProjectionMatrix(vkViewportSize, *m_camera);
        m_planeRenderer->prepareExecution(commandBuffer,
                                          IVulkanPlaneRenderer::Context{
                                              .viewProjectionMatrix = viewProjectionMatrix,
                                          },
                                          m_scene->getPlanes());
    }

    void resize(const VkExtent2D& vkExtent, [[maybe_unused]] uint32_t frameInFlightCount) override
    {
        m_renderTarget = createVulkanRenderTarget(m_device, RenderFormat, vkExtent);
    }

    auto getDevice() const -> std::shared_ptr<const IDevice> override { return m_device; }

private:
    std::shared_ptr<IVulkanRenderContext> m_context;
    std::shared_ptr<IDevice> m_device;
    std::unique_ptr<ILogger> m_logger;
    std::shared_ptr<IScene> m_scene;
    std::shared_ptr<ICamera> m_camera;

    std::unique_ptr<IVulkanPlaneRenderer> m_planeRenderer;
    std::unique_ptr<IVulkanRenderTarget> m_renderTarget;
};

}  // namespace

auto im3e::createVulkanFramePipeline(std::shared_ptr<IVulkanRenderContext> context, std::shared_ptr<IScene> scene,
                                     std::shared_ptr<ICamera> camera) -> std::unique_ptr<IFramePipeline>
{
    return std::make_unique<VulkanFramePipeline>(std::move(context), std::move(scene), std::move(camera));
}

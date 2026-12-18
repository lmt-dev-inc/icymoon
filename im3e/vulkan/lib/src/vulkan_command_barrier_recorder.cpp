#include "vulkan_command_barrier_recorder.h"

#include <im3e/utils/core/throw_utils.h>
#include <im3e/vulkan/image.h>

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace im3e;

namespace {

class VulkanCommandBarrierRecorder : public ICommandBarrierRecorder
{
public:
    VulkanCommandBarrierRecorder(std::string_view name, std::shared_ptr<const ICommandBuffer> commandBuffer,
                                 const VulkanDeviceFcts& fcts)
      : m_name(name)
      , m_commandBuffer(throwIfArgNull(std::move(commandBuffer),
                                       "Cannot create Vulkan command barrier recorder without a command buffer"))
      , m_fcts(fcts)
    {
    }

    ~VulkanCommandBarrierRecorder() override
    {
        if (m_vkImageBarriers.empty())
        {
            return;
        }

        VkDependencyInfo vkInfo{
            .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
            .dependencyFlags = VK_DEPENDENCY_BY_REGION_BIT,
            .imageMemoryBarrierCount = static_cast<uint32_t>(m_vkImageBarriers.size()),
            .pImageMemoryBarriers = m_vkImageBarriers.data(),
        };
        m_fcts.vkCmdPipelineBarrier2(m_commandBuffer->getVkCommandBuffer(), &vkInfo);
    }

    void addImageBarrier(IImage& image, ImageBarrierConfig config) override
    {
        auto metadata = image.getMetadata();
        const auto vkSubresourceLayers = image.getVkSubresourceLayers();

        m_vkImageBarriers.emplace_back(VkImageMemoryBarrier2{
            .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
            .srcStageMask = metadata->getLastStageMask(),
            .srcAccessMask = metadata->getLastAccessMask(),
            .dstStageMask = config.vkDstStageMask,
            .dstAccessMask = config.vkDstAccessMask,
            .oldLayout = metadata->getLayout(),
            .newLayout = config.vkLayout.has_value() ? config.vkLayout.value() : metadata->getLayout(),
            .srcQueueFamilyIndex = metadata->getQueueFamilyIndex(),
            .dstQueueFamilyIndex = metadata->getQueueFamilyIndex(),
            .image = image.getVkImage(),
            .subresourceRange{
                .aspectMask = vkSubresourceLayers.aspectMask,
                .levelCount = 1U,
                .layerCount = vkSubresourceLayers.layerCount,
            },
        });

        if (config.vkLayout.has_value())
        {
            metadata->setLayout(config.vkLayout.value());
        }
        metadata->setLastStageMask(config.vkDstStageMask);
        metadata->setLastAccessMask(config.vkDstAccessMask);
    }

private:
    const std::string m_name;
    std::shared_ptr<const ICommandBuffer> m_commandBuffer;
    const VulkanDeviceFcts& m_fcts;
    std::vector<VkImageMemoryBarrier2> m_vkImageBarriers;
};

}  // namespace

auto im3e::createVulkanCommandBarrierRecorder(std::string_view name, std::shared_ptr<const ICommandBuffer> commandBuffer,
                                              const VulkanDeviceFcts& fcts) -> std::unique_ptr<ICommandBarrierRecorder>
{
    return std::make_unique<VulkanCommandBarrierRecorder>(name, std::move(commandBuffer), fcts);
}

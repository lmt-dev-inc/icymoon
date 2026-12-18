#include "vulkan_command_queue.h"

#include <im3e/test_utils/test_utils.h>
#include <im3e/vulkan/mock_device.h>

using namespace im3e;

struct VulkanCommandQueueTest : public Test
{
    auto createCommandQueue()
    {
        EXPECT_CALL(m_rMockFcts, vkCreateCommandPool(m_mockVkDevice, NotNull(), IsNull(), NotNull()))
            .WillOnce(Invoke([this](Unused, auto* pVkCreateInfo, Unused, auto* pVkPool) {
                EXPECT_THAT(pVkCreateInfo->sType, Eq(VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO));
                EXPECT_THAT(pVkCreateInfo->flags, Eq(VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT));
                EXPECT_THAT(pVkCreateInfo->queueFamilyIndex, Eq(m_queueFamilyIndex));
                *pVkPool = m_mockVkCommandPool;
                return VK_SUCCESS;
            }));

        return createVulkanCommandQueue(m_mockDevice,
                                        VulkanCommandQueueInfo{
                                            .vkQueue = m_mockVkQueue,
                                            .queueFamilyIndex = m_queueFamilyIndex,
                                        },
                                        "testQueue");
    }

    void expectCommandBufferAllocated(VkCommandBuffer vkCommandBuffer)
    {
        EXPECT_CALL(m_rMockFcts, vkAllocateCommandBuffers(m_mockVkDevice, NotNull(), NotNull()))
            .WillOnce(Invoke([this, vkCommandBuffer](Unused, auto* pVkAllocInfo, auto* pVkCommandBuffer) {
                EXPECT_THAT(pVkAllocInfo->sType, Eq(VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO));
                EXPECT_THAT(pVkAllocInfo->commandPool, Eq(m_mockVkCommandPool));
                EXPECT_THAT(pVkAllocInfo->level, Eq(VK_COMMAND_BUFFER_LEVEL_PRIMARY));
                EXPECT_THAT(pVkAllocInfo->commandBufferCount, Eq(1U));
                *pVkCommandBuffer = vkCommandBuffer;
                return VK_SUCCESS;
            }));
    }

    void expectBeginCommand(VkCommandBuffer vkCommandBuffer)
    {
        EXPECT_CALL(m_rMockFcts, vkBeginCommandBuffer(vkCommandBuffer, NotNull()))
            .WillOnce(Invoke([](Unused, auto* pVkBeginInfo) {
                EXPECT_THAT(pVkBeginInfo->sType, Eq(VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO));
                return VK_SUCCESS;
            }));
    }

    void expectQueueSubmit(VkCommandBuffer vkCommandBuffer, VkFence vkFence, VkSemaphore vkSignalSemaphore = nullptr)
    {
        InSequence s;
        EXPECT_CALL(m_rMockFcts, vkResetFences(m_mockVkDevice, 1U, Pointee(vkFence)));
        EXPECT_CALL(m_rMockFcts, vkQueueSubmit(m_mockVkQueue, 1U, NotNull(), vkFence))
            .WillOnce(Invoke([vkCommandBuffer, vkSignalSemaphore](Unused, Unused, auto* pVkSubmitInfo, Unused) {
                EXPECT_THAT(pVkSubmitInfo->sType, Eq(VK_STRUCTURE_TYPE_SUBMIT_INFO));
                EXPECT_THAT(pVkSubmitInfo->commandBufferCount, Eq(1U));
                EXPECT_THAT(*pVkSubmitInfo->pCommandBuffers, Eq(vkCommandBuffer));
                if (vkSignalSemaphore)
                {
                    EXPECT_THAT(pVkSubmitInfo->signalSemaphoreCount, Eq(1U));
                    EXPECT_THAT(*pVkSubmitInfo->pSignalSemaphores, Eq(vkSignalSemaphore));
                }
                return VK_SUCCESS;
            }));
    }

    void expectEndCommand(VkCommandBuffer vkCommandBuffer)
    {
        EXPECT_CALL(m_rMockFcts, vkEndCommandBuffer(vkCommandBuffer));
    }

    void expectFenceCreated(VkFence vkFence)
    {
        EXPECT_CALL(
            m_rMockFcts,
            vkCreateFence(m_mockVkDevice,
                          Pointee(Field(&VkFenceCreateInfo::flags, VkFenceCreateFlags{VK_FENCE_CREATE_SIGNALED_BIT})),
                          IsNull(), NotNull()))
            .WillOnce(DoAll(SetArgPointee<3>(vkFence), Return(VK_SUCCESS)));
    }

    void expectCommandReset(VkCommandBuffer vkCommandBuffer)
    {
        EXPECT_CALL(m_rMockFcts, vkResetCommandBuffer(vkCommandBuffer, 0U));
    }

    enum class WaitForFenceType
    {
        InfiniteWait,
        NoWait
    };
    void expectWaitForFence(VkFence vkFence, WaitForFenceType waitType, VkResult vkResult = VK_SUCCESS)
    {
        const auto waitTime = (waitType == WaitForFenceType::InfiniteWait) ? std::numeric_limits<uint64_t>::max() : 0U;
        EXPECT_CALL(m_rMockFcts, vkWaitForFences(m_mockVkDevice, 1U, Pointee(vkFence), VK_TRUE, waitTime))
            .WillOnce(Return(vkResult));
    }

    NiceMock<MockDevice> m_mockDevice;
    MockVulkanDeviceFcts& m_rMockFcts = m_mockDevice.getMockDeviceFcts();
    const VkDevice m_mockVkDevice = m_mockDevice.getMockVkDevice();
    const VkQueue m_mockVkQueue = reinterpret_cast<VkQueue>(0xaf31e5f);
    const uint32_t m_queueFamilyIndex = 42U;
    const VkCommandPool m_mockVkCommandPool = reinterpret_cast<VkCommandPool>(0x493ead23);
};

TEST_F(VulkanCommandQueueTest, createCommandQueue)
{
    auto pCommandQueue = createCommandQueue();
    ASSERT_THAT(pCommandQueue, NotNull());
    EXPECT_THAT(pCommandQueue->getQueueFamilyIndex(), Eq(m_queueFamilyIndex));
    EXPECT_THAT(pCommandQueue->getVkQueue(), Eq(m_mockVkQueue));

    EXPECT_CALL(m_rMockFcts, vkDestroyCommandPool(m_mockVkDevice, m_mockVkCommandPool, IsNull()));
    pCommandQueue.reset();
}

TEST_F(VulkanCommandQueueTest, startScopedCommandSync)
{
    const auto mockVkCommandBuffer = reinterpret_cast<VkCommandBuffer>(0xaf3e56);
    const auto mockVkFence = reinterpret_cast<VkFence>(0x418e4a);
    auto pCommandQueue = createCommandQueue();

    expectCommandBufferAllocated(mockVkCommandBuffer);
    expectFenceCreated(mockVkFence);
    expectBeginCommand(mockVkCommandBuffer);
    auto pCommandBuffer = pCommandQueue->startScopedCommand("testCommand", CommandExecutionType::Sync);
    EXPECT_THAT(pCommandBuffer->getVkCommandBuffer(), Eq(mockVkCommandBuffer));
    {
        InSequence s;
        expectEndCommand(mockVkCommandBuffer);
        expectQueueSubmit(mockVkCommandBuffer, mockVkFence);
        expectWaitForFence(mockVkFence, WaitForFenceType::InfiniteWait);
    }
    pCommandBuffer.reset();

    EXPECT_CALL(m_rMockFcts,
                vkFreeCommandBuffers(m_mockVkDevice, m_mockVkCommandPool, 1U, Pointee(mockVkCommandBuffer)));
    pCommandQueue.reset();
}

TEST_F(VulkanCommandQueueTest, startScopedCommandSyncReusesBuffers)
{
    const auto mockVkCommandBuffer = reinterpret_cast<VkCommandBuffer>(0xa3bec);
    const auto mockVkFence = reinterpret_cast<VkFence>(0x53e6);
    auto pCommandQueue = createCommandQueue();

    expectCommandBufferAllocated(mockVkCommandBuffer);
    expectFenceCreated(mockVkFence);
    {
        auto pCommandBuffer = pCommandQueue->startScopedCommand("command", CommandExecutionType::Sync);
        EXPECT_THAT(pCommandBuffer->getVkCommandBuffer(), Eq(mockVkCommandBuffer));

        EXPECT_CALL(m_rMockFcts, vkQueueSubmit(_, _, _, _))
            .WillOnce(Invoke([&](Unused, Unused, auto* pVkSubmitInfo, Unused) {
                EXPECT_THAT(*pVkSubmitInfo->pCommandBuffers, Eq(mockVkCommandBuffer));
                return VK_SUCCESS;
            }));
    }

    EXPECT_CALL(m_rMockFcts, vkAllocateCommandBuffers(_, _, _)).Times(0);
    expectCommandReset(mockVkCommandBuffer);
    {
        auto pCommandBuffer = pCommandQueue->startScopedCommand("command 2", CommandExecutionType::Sync);
        EXPECT_THAT(pCommandBuffer->getVkCommandBuffer(), Eq(mockVkCommandBuffer));

        EXPECT_CALL(m_rMockFcts, vkQueueSubmit(_, _, _, _))
            .WillOnce(Invoke([&](Unused, Unused, auto* pVkSubmitInfo, Unused) {
                EXPECT_THAT(*pVkSubmitInfo->pCommandBuffers, Eq(mockVkCommandBuffer));
                return VK_SUCCESS;
            }));
    }
}

TEST_F(VulkanCommandQueueTest, startScopedCommandAsync)
{
    const auto mockVkCommandBuffer = reinterpret_cast<VkCommandBuffer>(0xfe43a);
    const auto mockVkFence = reinterpret_cast<VkFence>(0xa32e1f);
    auto pCommandQueue = createCommandQueue();

    expectCommandBufferAllocated(mockVkCommandBuffer);
    expectFenceCreated(mockVkFence);
    expectBeginCommand(mockVkCommandBuffer);
    auto pCommandBuffer = pCommandQueue->startScopedCommand("asyncCommand", CommandExecutionType::Async);

    expectEndCommand(mockVkCommandBuffer);
    expectQueueSubmit(mockVkCommandBuffer, mockVkFence);
    EXPECT_CALL(m_rMockFcts, vkWaitForFences(_, _, _, _, _)).Times(0);
    pCommandBuffer.reset();

    // Our command is still executing, expect a wait for the completion before deletion of the queue:
    expectWaitForFence(mockVkFence, WaitForFenceType::InfiniteWait);
    pCommandQueue.reset();
}

TEST_F(VulkanCommandQueueTest, startScopedCommandRecyclesAsyncCommandIfComplete)
{
    const auto mockVkCommandBuffer = reinterpret_cast<VkCommandBuffer>(0x2a5e);
    const auto mockVkFence = reinterpret_cast<VkFence>(0x8f3a);
    auto pCommandQueue = createCommandQueue();

    expectCommandBufferAllocated(mockVkCommandBuffer);
    expectFenceCreated(mockVkFence);
    auto pCommandBuffer = pCommandQueue->startScopedCommand("command1", CommandExecutionType::Async);
    pCommandBuffer.reset();

    // The previous command is still running, the queue should then check if it is now complete and reuse if so:
    expectWaitForFence(mockVkFence, WaitForFenceType::NoWait, VK_SUCCESS);
    expectCommandReset(mockVkCommandBuffer);
    EXPECT_CALL(m_rMockFcts, vkAllocateCommandBuffers(_, _, _)).Times(0);
    pCommandBuffer = pCommandQueue->startScopedCommand("command2", CommandExecutionType::Sync);
    EXPECT_THAT(pCommandBuffer->getVkCommandBuffer(), Eq(mockVkCommandBuffer));

    expectWaitForFence(mockVkFence, WaitForFenceType::InfiniteWait);
    expectCommandReset(mockVkCommandBuffer);
    pCommandBuffer.reset();
}

TEST_F(VulkanCommandQueueTest, startScopedCommandCreatesNewCommandIfAllNotComplete)
{
    auto pCommandQueue = createCommandQueue();

    const auto mockVkCommandBuffer1 = reinterpret_cast<VkCommandBuffer>(0xdc34f);
    const auto mockVkFence1 = reinterpret_cast<VkFence>(0x9f3c);
    expectCommandBufferAllocated(mockVkCommandBuffer1);
    expectFenceCreated(mockVkFence1);
    auto pCommandBuffer = pCommandQueue->startScopedCommand("cmd1", CommandExecutionType::Async);
    expectQueueSubmit(mockVkCommandBuffer1, mockVkFence1);
    pCommandBuffer.reset();

    // When the queue checks our first command's state, we return timeout to let it know it is still in progress:
    expectWaitForFence(mockVkFence1, WaitForFenceType::NoWait, VK_TIMEOUT);

    // As a result, the command should be left alone:
    EXPECT_CALL(m_rMockFcts, vkResetCommandBuffer(_, _)).Times(0);

    // And a new command should be allocated instead:
    const auto mockVkCommandBuffer2 = reinterpret_cast<VkCommandBuffer>(0xc46e2a8);
    const auto mockVkFence2 = reinterpret_cast<VkFence>(0xac34bd);
    expectCommandBufferAllocated(mockVkCommandBuffer2);
    expectFenceCreated(mockVkFence2);
    pCommandBuffer = pCommandQueue->startScopedCommand("cmd2", CommandExecutionType::Async);
    EXPECT_THAT(pCommandBuffer->getVkCommandBuffer(), Eq(mockVkCommandBuffer2));
    expectQueueSubmit(mockVkCommandBuffer2, mockVkFence2);
    pCommandBuffer.reset();

    // The two commands are then waited for completion when the queue is deleted:
    expectWaitForFence(mockVkFence1, WaitForFenceType::InfiniteWait);
    expectWaitForFence(mockVkFence2, WaitForFenceType::InfiniteWait);

    // We expect the commands to be reset once complete on queue deletion:
    EXPECT_CALL(m_rMockFcts, vkResetCommandBuffer(_, _)).Times(2);
}


TEST_F(VulkanCommandQueueTest, waitIdle)
{
    auto pCommandQueue = createCommandQueue();

    EXPECT_CALL(m_rMockFcts, vkQueueWaitIdle(m_mockVkQueue));
    pCommandQueue->waitIdle();
}

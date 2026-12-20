#include <im3e/vulkan/mock_device.h>

#include <im3e/test_utils/test_utils.h>

#include <utility>

using namespace im3e;

namespace {

class MockProxyDevice : public IDevice
{
public:
    MockProxyDevice(MockDevice& mock)
      : m_mock(mock)
    {
    }

    auto createLogger(std::string_view name) const -> std::unique_ptr<ILogger> override
    {
        return m_mock.createLogger(name);
    }

    auto getStatsProvider() -> std::shared_ptr<IStatsProvider> override { return m_mock.getStatsProvider(); }

    auto getVkInstance() const -> VkInstance override { return m_mock.getVkInstance(); }
    auto getVkPhysicalDevice() const -> VkPhysicalDevice override { return m_mock.getVkPhysicalDevice(); }
    auto getVkPhysicalDeviceProperties() const -> const VkPhysicalDeviceProperties& override
    {
        return m_mock.getVkPhysicalDeviceProperties();
    }
    auto getVkDevice() const -> VkDevice override { return m_mock.getVkDevice(); }
    auto getFcts() const -> const VulkanDeviceFcts& override { return m_mock.getFcts(); }
    auto getInstanceFcts() const -> const VulkanInstanceFcts& override { return m_mock.getInstanceFcts(); }
    auto getImageFactory() const -> std::shared_ptr<const IImageFactory> override { return m_mock.getImageFactory(); }
    auto getCommandQueue() const -> std::shared_ptr<const ICommandQueue> override
    {
        return std::as_const(m_mock).getCommandQueue();
    }
    auto getCommandQueue() -> std::shared_ptr<ICommandQueue> override { return m_mock.getCommandQueue(); }

    auto isValidationEnabled() const -> bool override { return m_mock.isValidationEnabled(); }

private:
    MockDevice& m_mock;
};

}  // namespace

MockDevice::MockDevice()
{
    ON_CALL(*this, createLogger(_)).WillByDefault(InvokeWithoutArgs([this] { return m_mockLogger.createMockProxy(); }));

    ON_CALL(*this, getStatsProvider()).WillByDefault(Invoke([this] { return m_mockStatsProvider.createMockProxy(); }));

    ON_CALL(*this, getVkInstance()).WillByDefault(Return(m_vkInstance));
    ON_CALL(*this, getVkPhysicalDevice()).WillByDefault(Return(m_vkPhysicalDevice));
    ON_CALL(*this, getVkPhysicalDeviceProperties()).WillByDefault(ReturnRef(m_mockVkProperties));
    ON_CALL(*this, getVkDevice()).WillByDefault(Return(m_vkDevice));
    ON_CALL(*this, getFcts()).WillByDefault(ReturnRef(m_mockFcts.getDeviceFcts()));
    ON_CALL(*this, getImageFactory()).WillByDefault(Invoke([this] { return m_mockImageFactory.createMockProxy(); }));
    ON_CALL(*this, getCommandQueue()).WillByDefault(Invoke([this] { return m_mockCommandQueue.createMockProxy(); }));
    ON_CALL(Const(*this), getCommandQueue()).WillByDefault(Invoke([this] {
        return m_mockCommandQueue.createMockProxy();
    }));
}

MockDevice::~MockDevice() = default;

auto MockDevice::createMockProxy() -> std::unique_ptr<IDevice>
{
    return std::make_unique<MockProxyDevice>(*this);
}

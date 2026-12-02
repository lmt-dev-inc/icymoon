#pragma once

#include <im3e/scene/camera.h>

#include <gmock/gmock.h>

namespace im3e {

class MockCamera : public ICamera
{
public:
    MockCamera();
    ~MockCamera() override;

    MOCK_METHOD(void, setFovY, (float fovY), (override));
    MOCK_METHOD(void, setNear, (float nearDistance), (override));
    MOCK_METHOD(void, setFar, (float farDistance), (override));

    MOCK_METHOD(float, getFovY, (), (const, override));
    MOCK_METHOD(float, getNear, (), (const, override));
    MOCK_METHOD(float, getFar, (), (const, override));
    MOCK_METHOD(std::weak_ptr<IPropertyGroupAccessor>, getProperties, (), (override));
    MOCK_METHOD(std::weak_ptr<const IPropertyGroupAccessor>, getProperties, (), (const, override));
};

}  // namespace im3e

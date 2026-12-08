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
    MOCK_METHOD(void, setPosition, (const glm::vec3& position), (override));
    MOCK_METHOD(void, setDirection, (const glm::vec3& direction, const glm::vec3& up), (override));

    MOCK_METHOD(float, getFovY, (), (const, override));
    MOCK_METHOD(float, getNear, (), (const, override));
    MOCK_METHOD(float, getFar, (), (const, override));
    MOCK_METHOD(glm::vec3, getPosition, (), (const, override));
    MOCK_METHOD(glm::quat, getOrientation, (), (const, override));
    MOCK_METHOD(glm::mat4, getViewMatrix, (), (const, override));
    MOCK_METHOD(std::weak_ptr<IPropertyGroupAccessor>, getProperties, (), (override));
    MOCK_METHOD(std::weak_ptr<const IPropertyGroupAccessor>, getProperties, (), (const, override));
};

}  // namespace im3e

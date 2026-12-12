#pragma once

#include <im3e/scene/plane.h>

#include <gmock/gmock.h>

namespace im3e {

class MockPlane : public IPlane
{
public:
    MockPlane();
    ~MockPlane() override;

    MOCK_METHOD(void, setPosition, (const glm::vec3& position), (override));
    MOCK_METHOD(void, setSize, (const glm::vec2& scale), (override));
    MOCK_METHOD(void, setNormal, (const glm::vec3& normal, const glm::vec3& tangent), (override));
    MOCK_METHOD(void, setColor, (const Color&), (override));

    MOCK_METHOD(glm::vec3, getPosition, (), (const, override));
    MOCK_METHOD(glm::vec2, getSize, (), (const, override));
    MOCK_METHOD(glm::vec3, getNormal, (), (const, override));
    MOCK_METHOD(glm::vec3, getTangent, (), (const, override));
    MOCK_METHOD(glm::mat4, getTransformMatrix, (), (const, override));
    MOCK_METHOD(Color, getColor, (), (const, override));
    MOCK_METHOD(std::weak_ptr<IPropertyGroupAccessor>, getProperties, (), (override));
    MOCK_METHOD(std::weak_ptr<const IPropertyGroupAccessor>, getProperties, (), (const, override));
};

}  // namespace im3e

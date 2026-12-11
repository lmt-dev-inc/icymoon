#pragma once

#include <im3e/scene/scene.h>

#include <gmock/gmock.h>

namespace im3e {

class MockScene : public IScene
{
public:
    MockScene();
    ~MockScene() override;

    MOCK_METHOD((std::shared_ptr<IPlane>), createPlane, (std::string_view name), (override));

    MOCK_METHOD((std::vector<std::shared_ptr<IPlane>>), getPlanes, (), (const, override));
    MOCK_METHOD((std::weak_ptr<IPropertyGroupAccessor>), getProperties, (), (override));
    MOCK_METHOD((std::weak_ptr<const IPropertyGroupAccessor>), getProperties, (), (const, override));
};

}  // namespace im3e

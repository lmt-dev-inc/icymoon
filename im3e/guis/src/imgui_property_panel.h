#pragma once

#include "guis.h"
#include "imgui_property_control.h"

#include <map>
#include <memory>
#include <string>

namespace im3e {

class ImguiPropertyPanel : public IGuiPanel
{
public:
    using PropertyControlMap =
        std::map<std::weak_ptr<IPropertyNode>, std::unique_ptr<IImguiPropertyControl>, std::owner_less<>>;

    explicit ImguiPropertyPanel(std::weak_ptr<IPropertyGroupAccessor> group);

    void draw(const ICommandBuffer& commandBuffer) override;

    auto getName() const -> std::string override { return m_name; }
    auto hasPadding() const -> bool override { return false; }

private:
    std::weak_ptr<IPropertyGroupAccessor> m_group;
    const std::string m_name;
    PropertyControlMap m_controlMap;
};

}  // namespace im3e

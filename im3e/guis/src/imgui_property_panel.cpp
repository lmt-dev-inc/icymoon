#include "imgui_property_panel.h"

#include <im3e/utils/core/throw_utils.h>
#include <im3e/utils/imgui_utils.h>

#include <fmt/format.h>
#include <imgui.h>

#include <cstdint>
#include <stdexcept>
#include <string>

using namespace im3e;

namespace {

auto getPropertyControl(const std::shared_ptr<IPropertyAccessor>& pProperty,
                        ImguiPropertyPanel::PropertyControlMap& rPropertyControlMap) -> IImguiPropertyControl&
{
    auto itFind = rPropertyControlMap.find(pProperty);
    if (itFind == rPropertyControlMap.end())
    {
        itFind = rPropertyControlMap.emplace(pProperty, createImguiPropertyControl(pProperty)).first;
    }
    return *itFind->second;
}

/// @brief Shows the description of a property node as tooltip of the last item, preceded by the node's full name when
/// the name doesn't fit in its column.
void setNodeTooltip(const std::string& name, const std::string& description, bool isNameTruncated)
{
    if (isNameTruncated)
    {
        ImGui::SetItemTooltip("%s%s%s", name.c_str(), description.empty() ? "" : "\n\n", description.c_str());
    }
    else if (!description.empty())
    {
        ImGui::SetItemTooltip("%s", description.c_str());
    }
}

void drawProperty(const std::shared_ptr<IPropertyNode>& pNode, uint32_t depth,
                  ImguiPropertyPanel::PropertyControlMap& rPropertyControlMap)
{
    ImGui::PushID(static_cast<int>(reinterpret_cast<intptr_t>(pNode.get())));
    ImguiScope idScope(&ImGui::PopID);

    ImGui::TableNextRow();
    ImGui::TableSetColumnIndex(0);
    ImGui::AlignTextToFramePadding();

    if (auto pPropertyGroup = std::dynamic_pointer_cast<IPropertyGroupAccessor>(pNode))
    {
        // Groups are highlighted across the whole row, so that they are distinct from properties. Nested groups are
        // lighter than top-level ones, so that the depth stays visible:
        const auto headerAlpha = (depth == 0U) ? 1.0F : 0.5F;
        ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, ImGui::GetColorU32(ImGuiCol_Header, headerAlpha));

        const auto& name = pPropertyGroup->getName();
        const auto treeNodeId = fmt::format("{}##header", name);
        const auto treeNodeFlags = ImGuiTreeNodeFlags_SpanAllColumns | ImGuiTreeNodeFlags_DefaultOpen;
        ImguiScope treeNode(ImGui::TreeNodeEx(treeNodeId.c_str(), treeNodeFlags, "%s", name.c_str()),
                            &ImGui::TreePop);
        setNodeTooltip(name, pPropertyGroup->getDescription(), false);

        if (treeNode.isOpen())
        {
            for (const auto& rpChild : pPropertyGroup->getChildren())
            {
                if (auto pChild = rpChild.lock())
                {
                    drawProperty(pChild, depth + 1U, rPropertyControlMap);
                }
            }
        }
    }
    else if (auto pProperty = std::dynamic_pointer_cast<IPropertyAccessor>(pNode))
    {
        auto& rPropertyControl = getPropertyControl(pProperty, rPropertyControlMap);
        const auto name = rPropertyControl.getName();
        const auto isNameTruncated = ImGui::CalcTextSize(name.c_str()).x > ImGui::GetContentRegionAvail().x;
        ImGui::Text("%s", name.c_str());
        setNodeTooltip(name, pProperty->getDescription(), isNameTruncated);

        ImGui::TableSetColumnIndex(1);

        ImGui::SetNextItemWidth(-FLT_MIN);
        rPropertyControl.draw();
    }
    else
    {
        throw std::logic_error(
            fmt::format("Cannot draw property node \"{}\": unsupported node type", pNode->getName()));
    }
}

auto getGroupName(const std::weak_ptr<IPropertyGroupAccessor>& rpPropertyGroup) -> std::string
{
    auto pPropertyGroup = rpPropertyGroup.lock();
    throwIfArgNull(pPropertyGroup, "ImguiPropertyPanel requires a PropertyGroup");
    return pPropertyGroup->getName();
}

}  // namespace

ImguiPropertyPanel::ImguiPropertyPanel(std::weak_ptr<IPropertyGroupAccessor> pPropertyGroup)
  : m_pPropertyGroup(std::move(pPropertyGroup))
  , m_name(getGroupName(m_pPropertyGroup))
{
}

void ImguiPropertyPanel::draw(const ICommandBuffer&)
{
    // Controls of destroyed properties are no longer needed:
    std::erase_if(m_pPropertyControlMap, [](const auto& rEntry) { return rEntry.first.expired(); });

    auto pPropertyGroup = m_pPropertyGroup.lock();
    if (!pPropertyGroup)
    {
        return;
    }

    constexpr auto ColumnCount = 2;
    constexpr auto TableFlags =
        ImGuiTableFlags_Resizable | ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_NoBordersInBodyUntilResize;

    // Smaller indentation than the rest of the GUI, as property trees can be deep:
    ImGui::PushStyleVar(ImGuiStyleVar_IndentSpacing, ImGui::GetFontSize() * 0.6F);
    ImguiScope indentScope([] { ImGui::PopStyleVar(); });

    const auto tableId = fmt::format("{}##table", reinterpret_cast<intptr_t>(this));
    ImguiScope table(ImGui::BeginTable(tableId.c_str(), ColumnCount, TableFlags), &ImGui::EndTable);
    if (table.isOpen())
    {
        // The "Value" column is wider than the "Name" column, as values such as vectors have several fields:
        ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch, 1.0F);
        ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch, 1.3F);

        for (const auto& rpChild : pPropertyGroup->getChildren())
        {
            if (auto pChild = rpChild.lock())
            {
                drawProperty(pChild, 0U, m_pPropertyControlMap);
            }
        }
    }
}

auto im3e::createImguiPropertyPanel(std::weak_ptr<IPropertyGroupAccessor> pPropertyGroup) -> std::shared_ptr<IGuiPanel>
{
    return std::make_shared<ImguiPropertyPanel>(std::move(pPropertyGroup));
}

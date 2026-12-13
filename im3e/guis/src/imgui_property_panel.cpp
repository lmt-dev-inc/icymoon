#include "imgui_property_panel.h"

#include <im3e/utils/core/throw_utils.h>
#include <im3e/utils/imgui_utils.h>

#include <fmt/format.h>
#include <imgui.h>

#include <cmath>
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

/// @brief Half width of the arrow of an unframed tree node. ImGui::RenderArrow draws it with a radius of 0.4 font size
/// scaled by 0.7, and the open arrow, the widest, spans cos(30°) of the radius on each side of its center.
auto getArrowHalfWidth() -> float
{
    return ImGui::GetFontSize() * 0.4F * 0.7F * 0.866F;
}

/// @brief Space between the start of an unframed tree node and the left edge of its arrow. The arrow is centered in a
/// box one font size wide, drawn after FramePadding.x.
auto getArrowLeftMargin() -> float
{
    return ImGui::GetStyle().FramePadding.x + ImGui::GetFontSize() * 0.5F - getArrowHalfWidth();
}

/// @brief Color of the lines of the tree: group header underlines and tree guide lines.
auto getTreeLineColor() -> ImU32
{
    return ImGui::GetColorU32(ImGuiCol_Border, 0.6F);
}

/// @brief Draws a horizontal line at the bottom of a group's header, from the left edge of its arrow to the right edge
/// of the table. Nested headers start at their indentation, so that they don't cross the tree guide lines of their
/// parents.
/// @param[in] startX Horizontal position of the left edge of the header's arrow.
/// @param[in] rHeaderMax Bottom right corner of the header, spanning all columns.
void drawHeaderUnderline(float startX, const ImVec2& rHeaderMax)
{
    // The line crosses both columns, while the current column clips drawing to its own width. Replace the clip
    // rectangle by one spanning the line horizontally, and keep the vertical clipping of the window, for scrolling:
    auto* pDrawList = ImGui::GetWindowDrawList();
    pDrawList->PushClipRect(ImVec2(startX, pDrawList->GetClipRectMin().y),
                            ImVec2(rHeaderMax.x, pDrawList->GetClipRectMax().y), false);

    // On the last pixel row of the header, centered on the pixel so that the 1 pixel line is sharp:
    const auto pixelY = std::floor(rHeaderMax.y) - 0.5F;
    pDrawList->AddLine(ImVec2(startX, pixelY), ImVec2(rHeaderMax.x, pixelY), getTreeLineColor());
    pDrawList->PopClipRect();
}

/// @brief Draws a vertical line in the name column, from a group's header down to its last row, so that the depth of
/// rows stays readable with a small indentation.
void drawTreeGuideLine(float x, float topY, float bottomY)
{
    // Draw with the draw channel and clip rectangle of the name column, whichever column was drawn last:
    ImGui::TableSetColumnIndex(0);

    // Centered on a pixel, so that the 1 pixel line is sharp:
    const auto pixelX = std::floor(x) + 0.5F;
    ImGui::GetWindowDrawList()->AddLine(ImVec2(pixelX, topY), ImVec2(pixelX, bottomY), getTreeLineColor());
}

void drawProperty(const std::shared_ptr<IPropertyNode>& pNode,
                  ImguiPropertyPanel::PropertyControlMap& rPropertyControlMap)
{
    ImGui::PushID(static_cast<int>(reinterpret_cast<intptr_t>(pNode.get())));
    ImguiScope idScope(&ImGui::PopID);

    ImGui::TableNextRow();
    ImGui::TableSetColumnIndex(0);
    ImGui::AlignTextToFramePadding();

    if (auto pPropertyGroup = std::dynamic_pointer_cast<IPropertyGroupAccessor>(pNode))
    {
        // The header is moved left so that its arrow starts where the properties of the same depth start, rather than
        // after the margin of the tree node:
        const auto contentStart = ImGui::GetCursorScreenPos();
        const auto arrowCenterX = contentStart.x + getArrowHalfWidth();
        ImGui::SetCursorScreenPos(ImVec2(contentStart.x - getArrowLeftMargin(), contentStart.y));

        // Group headers are underlined rather than filled, for a lighter panel. Unframed tree nodes spanning all
        // columns are still filled while hovered, which shows they can be clicked:
        const auto& name = pPropertyGroup->getName();
        const auto treeNodeId = fmt::format("{}##header", name);
        const auto treeNodeFlags = ImGuiTreeNodeFlags_SpanAllColumns | ImGuiTreeNodeFlags_DefaultOpen;
        ImguiScope treeNode(ImGui::TreeNodeEx(treeNodeId.c_str(), treeNodeFlags, "%s", name.c_str()),
                            &ImGui::TreePop);
        setNodeTooltip(name, pPropertyGroup->getDescription(), false);
        const auto headerMax = ImGui::GetItemRectMax();
        drawHeaderUnderline(contentStart.x, headerMax);

        // The tree guide line starts a cell padding below the underline, so that the two lines don't touch:
        const auto guideLineTopY = headerMax.y + ImGui::GetStyle().CellPadding.y;

        if (treeNode.isOpen())
        {
            auto hasChildRows = false;
            for (const auto& rpChild : pPropertyGroup->getChildren())
            {
                if (auto pChild = rpChild.lock())
                {
                    drawProperty(pChild, rPropertyControlMap);
                    hasChildRows = true;
                }
            }

            // Every row ends with an item as high as the row, so the last item gives the bottom of the last row:
            if (hasChildRows)
            {
                drawTreeGuideLine(arrowCenterX, guideLineTopY, ImGui::GetItemRectMax().y);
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
    // PadOuterX adds the cell padding on the left and right edges of the panel, which has no window padding:
    constexpr auto TableFlags = ImGuiTableFlags_Resizable | ImGuiTableFlags_SizingStretchSame |
                                ImGuiTableFlags_NoBordersInBodyUntilResize | ImGuiTableFlags_PadOuterX;

    // Children start half a font size past the tree guide line of their group, which goes through the center of the
    // group's arrow. This is smaller than the default indentation, as property trees can be deep:
    ImGui::PushStyleVar(ImGuiStyleVar_IndentSpacing, getArrowHalfWidth() + ImGui::GetFontSize() * 0.5F);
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
                drawProperty(pChild, m_pPropertyControlMap);
            }
        }
    }
}

auto im3e::createImguiPropertyPanel(std::weak_ptr<IPropertyGroupAccessor> pPropertyGroup) -> std::shared_ptr<IGuiPanel>
{
    return std::make_shared<ImguiPropertyPanel>(std::move(pPropertyGroup));
}

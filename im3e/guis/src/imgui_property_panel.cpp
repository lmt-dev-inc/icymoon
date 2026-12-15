#include "imgui_property_panel.h"

#include <im3e/utils/core/throw_utils.h>
#include <im3e/utils/imgui_utils.h>

#include <fmt/format.h>
#include <imgui.h>

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

using namespace im3e;

namespace {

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

/// @brief Space between the edges of the boxes of root groups and their content.
auto getBoxPadding() -> float
{
    return ImGui::GetFontSize() * 0.5F;
}

/// @brief Background of the rows of root groups. Rows touch each other, so the rows of a root group form a box, which
/// separates it from the other root groups, as Blender's panels do.
auto getRootGroupBackgroundColor() -> ImU32
{
    return ImGui::GetColorU32(ImGuiCol_FrameBg, 0.4F);
}

/// @brief Soft highlight of the headers of root groups, drawn over the background of their box.
auto getRootGroupHeaderColor() -> ImU32
{
    return ImGui::GetColorU32(ImGuiCol_Header, 0.5F);
}

/// @brief Draws a horizontal line at the bottom of a group's header, from the given x position to the right edge of the
/// table.
/// @param[in] startX Horizontal position of the left edge of the underline.
void drawHeaderUnderline(float startX)
{
    const auto headerMax = ImGui::GetItemRectMax();

    // The line crosses both columns, while the current column clips drawing to its own width. Replace the clip
    // rectangle by one spanning the line horizontally, and keep the vertical clipping of the window, for scrolling:
    auto* drawList = ImGui::GetWindowDrawList();
    drawList->PushClipRect(ImVec2(startX, drawList->GetClipRectMin().y),
                           ImVec2(headerMax.x, drawList->GetClipRectMax().y), false);

    const auto underlineColor = ImGui::GetColorU32(ImGuiCol_Border, 0.6F);

    // On the last pixel row of the header, centered on the pixel so that the 1 pixel line is sharp:
    const auto pixelY = std::floor(headerMax.y) - 0.5F;
    drawList->AddLine(ImVec2(startX, pixelY), ImVec2(headerMax.x, pixelY), underlineColor);
    drawList->PopClipRect();
}

/// @brief Adds an empty row with the background of the boxes, at the top and bottom of their content.
void addBoxPadding()
{
    // With the cell padding of the next or previous row, the space is at least the box padding. An empty row is at
    // least as high as its own cell padding, above and below:
    ImGui::TableNextRow(ImGuiTableRowFlags_None, getBoxPadding() - ImGui::GetStyle().CellPadding.y);
    ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, getRootGroupBackgroundColor());
}

// Forward declaration needed by drawPropertyGroup() for recursive call to drawProperty() which itself calls
// drawPropertyGroup():
void drawProperty(const std::shared_ptr<IPropertyNode>& node, uint32_t depth,
                  ImguiPropertyPanel::PropertyControlMap& controlMap);

void drawPropertyGroup(IPropertyGroupAccessor& propertyGroup, uint32_t depth,
                       ImguiPropertyPanel::PropertyControlMap& controlMap)
{
    const auto isRootGroup = (depth == 0U);
    if (isRootGroup)
    {
        ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg1, getRootGroupHeaderColor());
    }

    ImGui::TableSetColumnIndex(0);
    ImGui::AlignTextToFramePadding();

    // All rows below the root level are in a root group:
    if (depth > 0U)
    {
        ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, getRootGroupBackgroundColor());
    }

    // Headers are taller than properties: root group headers are the title of their box, with the box padding
    // above and below, and nested group headers leave space between their text and their underline. With the
    // FramePadding flag, tree nodes take their height from FramePadding.y. Unframed tree nodes spanning all
    // columns are filled while hovered, over their full height, which shows they can be clicked:
    const auto& style = ImGui::GetStyle();
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,
                        ImVec2(style.FramePadding.x, style.FramePadding.y + style.CellPadding.y));

    const auto& name = propertyGroup.getName();
    const auto treeNodeId = fmt::format("{}##header", name);
    const auto treeNodeFlags = ImGuiTreeNodeFlags_SpanAllColumns | ImGuiTreeNodeFlags_DefaultOpen |
                               ImGuiTreeNodeFlags_FramePadding;
    const auto treeStartX = ImGui::GetCursorScreenPos().x;
    ImguiScope treeNode(ImGui::TreeNodeEx(treeNodeId.c_str(), treeNodeFlags, "%s", name.c_str()), &ImGui::TreePop);
    ImGui::PopStyleVar();

    setNodeTooltip(name, propertyGroup.getDescription(), false);

    // Draw underline:
    const auto underlineStart = isRootGroup ? ImGui::GetWindowPos().x : treeStartX + style.IndentSpacing;
    drawHeaderUnderline(underlineStart);

    if (treeNode.isOpen())
    {
        const auto children = propertyGroup.getChildren();
        const auto hasChildren = std::ranges::any_of(children, [](const auto& child) { return !child.expired(); });
        if (hasChildren)
        {
            addBoxPadding();
        }
        for (const auto& child : children)
        {
            if (auto childLocked = child.lock())
            {
                drawProperty(childLocked, depth + 1U, controlMap);
            }
        }
        if (hasChildren)
        {
            addBoxPadding();
        }
    }
}

auto getPropertyControl(const std::shared_ptr<IPropertyAccessor>& property,
                        ImguiPropertyPanel::PropertyControlMap& controlMap) -> IImguiPropertyControl&
{
    auto itFind = controlMap.find(property);
    if (itFind == controlMap.end())
    {
        itFind = controlMap.emplace(property, createImguiPropertyControl(property)).first;
    }
    return *itFind->second;
}

void drawPropertyRow(const std::shared_ptr<IPropertyAccessor>& property,
                     ImguiPropertyPanel::PropertyControlMap& controlMap)
{
    auto& propertyControl = getPropertyControl(property, controlMap);

    ImGui::TableSetColumnIndex(0);
    ImGui::AlignTextToFramePadding();
    ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, getRootGroupBackgroundColor());

    // Names are right-aligned, next to their controls, so that the eye doesn't travel across the name column. A name
    // that doesn't fit is left-aligned, so that its start stays visible:
    const auto name = propertyControl.getName();
    const auto nameWidth = ImGui::CalcTextSize(name.c_str()).x;
    const auto availableWidth = ImGui::GetContentRegionAvail().x;
    const auto isNameTruncated = nameWidth > availableWidth;
    if (!isNameTruncated)
    {
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + availableWidth - nameWidth);
    }
    ImGui::Text("%s", name.c_str());
    setNodeTooltip(name, property->getDescription(), isNameTruncated);

    ImGui::TableSetColumnIndex(1);

    ImGui::SetNextItemWidth(-FLT_MIN);
    propertyControl.draw();
}

/// @brief Draws the row of a property node, and the rows of its children for an open group.
/// @param[in] depth Depth of the node in the tree: 0 for the children of the panel's group.
void drawProperty(const std::shared_ptr<IPropertyNode>& node, uint32_t depth,
                  ImguiPropertyPanel::PropertyControlMap& controlMap)
{
    ImGui::PushID(node.get());
    ImguiScope idScope(&ImGui::PopID);

    auto propertyGroup = std::dynamic_pointer_cast<IPropertyGroupAccessor>(node);
    const auto isRootGroup = propertyGroup && depth == 0U;

    // Root group headers fill their row, without cell padding, so that they are highlighted over the full height of
    // their row while hovered. The padding is read by TableNextRow, which is the only call that needs it:
    if (isRootGroup)
    {
        ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(ImGui::GetStyle().CellPadding.x, 0.0F));
    }
    ImGui::TableNextRow();
    if (isRootGroup)
    {
        ImGui::PopStyleVar();
    }

    if (propertyGroup)
    {
        drawPropertyGroup(*propertyGroup, depth, controlMap);
    }
    else if (auto property = std::dynamic_pointer_cast<IPropertyAccessor>(node))
    {
        drawPropertyRow(property, controlMap);
    }
    else
    {
        throw std::logic_error(fmt::format("Cannot draw property node \"{}\": unsupported node type", node->getName()));
    }
}

auto getGroupName(const std::weak_ptr<IPropertyGroupAccessor>& group) -> std::string
{
    auto groupLocked = group.lock();
    throwIfArgNull(groupLocked, "ImguiPropertyPanel requires a PropertyGroup");
    return groupLocked->getName();
}

}  // namespace

ImguiPropertyPanel::ImguiPropertyPanel(std::weak_ptr<IPropertyGroupAccessor> group)
  : m_group(std::move(group))
  , m_name(getGroupName(m_group))
{
}

void ImguiPropertyPanel::draw(const ICommandBuffer&)
{
    // Controls of destroyed properties are no longer needed:
    std::erase_if(m_controlMap, [](const auto& entry) { return entry.first.expired(); });

    auto groupLocked = m_group.lock();
    if (!groupLocked)
    {
        return;
    }

    constexpr auto ColumnCount = 2;
    // PadOuterX adds the cell padding between the edges of the boxes and their content:
    constexpr auto TableFlags = ImGuiTableFlags_Resizable | ImGuiTableFlags_SizingStretchSame |
                                ImGuiTableFlags_NoBordersInBodyUntilResize | ImGuiTableFlags_PadOuterX;

    const auto tableId = fmt::format("{}##table", reinterpret_cast<intptr_t>(this));
    ImguiScope table(ImGui::BeginTable(tableId.c_str(), ColumnCount, TableFlags), &ImGui::EndTable);
    if (table.isOpen())
    {
        // The "Value" column is wider than the "Name" column, as values such as vectors have several fields:
        ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch, 1.0F);
        ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch, 1.5F);

        for (const auto& child : groupLocked->getChildren())
        {
            if (auto childLocked = child.lock())
            {
                drawProperty(childLocked, 0U, m_controlMap);
            }
        }
    }
}

auto im3e::createImguiPropertyPanel(std::weak_ptr<IPropertyGroupAccessor> group) -> std::shared_ptr<IGuiPanel>
{
    return std::make_shared<ImguiPropertyPanel>(std::move(group));
}
